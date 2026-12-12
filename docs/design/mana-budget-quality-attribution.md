# Mana quality losses and charged enumeration

## Evidence

Report99 records the complete18,000-game comparison. Full-A forecasting
recovers two selected examples but creates other losses, including Cyclone
1187092T8→unwon in both fresh formats. A generic forecast-policy change is
therefore not an established repair.

Print-only diagnostic632 keeps all51 selected outcomes, final states and
work exact. Its197 P17 decision records are job-tagged. Each P16/P17 pair is
printed in one fwrite, so its pass costs can be attributed together. The
ordinary unlabelled search stream from620 cannot be attributed this way.

The ledger gives specific evidence of charged enumeration affecting pass
completion: Jumbo1060337 T1 P5 loses itsT5 proof, while first-decision
enumeration charges rise12,383→17,309. Landfall1060397's first decision also
changes with enumeration charges4,466→12,613. All later games remain explicit;
these examples do not classify every loss.

## Raw visits and charged units are different

`EnumChargeScope` always records raw `workctr::kOdoVisit`. Ordinary
`MTG_ENUM_CHARGE` defaultsOFF, but canon/compound waves bill visits through
`CanonWaveBillScope` when there is a finite budget. `enum_void_poll` is a
discarded-game backstop, not a price per position.

The97 diagnostic observes positions above the pre-AugmentWalkExtra
`base_mana_bound`. That already includes A's haste bailout and omits
index-disable differences below the base. Its1,879,430 refusals emitted no
native plan in the sample. That is useful evidence, not an engine-level
impossibility theorem.

## Finite-budget price prototype

`MTG_AUGMENT_NO_PLAN_PRICE` is implemented defaultOFF. It observes actual
plan pushes before stream compaction, including every variant. For a selection
above the pre-augmentation base, it gives a separate price credit only if its
actual callback emits no plan. The raw visit counter, cap polls, callback
execution, ordering, menus and payment answers remain unchanged. The observer
arms only when the existing enumeration price has a finite budget. A's
negative verdict is not used as a legal-payment proof.

Build637 explicitly rebuilds engines and the unit target. Full639 passes all
4,847 cases /3,858,030 assertions, with both performance prototypes enabled.
Control638 runs972games: all680 default results/work remain exact; all24
explicit unlimited jobs retain exact outcomes, final states and work, with
zero price counters. Board/enabler checks are clean. Across292 paired A
games,12 finish earlier and none later; eight of the13 selected normal losses
are restored to the original turn. The other five remain open. Full per-deck
means are not measured by these selected controls.

Freed budget can increase CPU by admitting more search. The separate balanced
Release screen640 measures14 selected cases, four copies/arm, in one32-worker
pool with same-seed concurrency and balanced order. All112 replays match638
exactly. Balanced thread CPU is1.008 overall; this selected screen does not
measure whole-deck cost. Jumbo1060337 costs0.654 while Landfall1060114 costs
1.534 as their finite search changes. Keep those costs visible alongside the
earlier wins. This is budget pricing, not a strategic exclusion or a completed
adoption. Evidence: `logs/mana-proto-a/price638/`.

## Cache context remains a separate issue

`NativeManaTailActive` and `kNativeManaTailTag` separate root and forecast
cache contexts. Their presence can change reuse, charged work and finite
quality even when no A payment is admitted. This is an inference from source
structure, not a runtime attribution of each failure. Policies that differ
must not share answers without an equivalence argument.

Zero paid admits does not prove identical menus: A may widen a walk, disable
the index, or use a haste bailout. The separate nonbinding-capacity shortcut
preserves exact play/work and does not change prices.

## Native-policy key placement: selected trial rejected

The common BuildSimKeyBase discriminator uses NativeManaTailActive: A's
root has the old untagged key and native forecasting gets the tag.
PlanCacheCtxBits also records NativeManaTailActive for diagnostic comparison;
it is not a second independent production key and should keep reporting the
actual native context. A possible
experiment is to discriminate AugmentGenerationOn instead: original/native
policy remains untagged, A's changed generation policy gets the tag. Within
an A job this reverses the common key's two domains while preserving their separation;
original jobs remain untagged. No cached answers from different policies
may be merged.

This would change physical hash placement and possibly bounded-cache reuse,
not add a strategy or payment branch. Native forecasting would retain the
original policy's key values. It is not an established fix: cache collisions,
replacement and root entries can still change finite work. Full-tail policy
would also rename its keys. Any trial needs its own finite quality checks,
unlimited recovery and whole-deck means, with a same-pool CPU measurement.
The later832–833 trial implements only this placement and adds no flag.
All38selected finite/actual8 outcomes, play digests, work and finalFP remain
exact; no useful improvement is observed. The trial is reverted, not adopted.
This is not a population CPU measurement. Between-decision
isolation650 alone has already failed to restore the Gods/Cyclone targets.


## Same-source work-control differences in the current full comparison

Whole651 changes three original Beasts work counts against whole553 while
retaining their win turns and digests. Source/control673 repeats those changes
on its new binary, so they initially looked like part of the fee-reporting fix.
Selected679 separates source, compiler and board verification: the unchanged
old Release/PGO binaries also produce21,689/15,577/14,629 units for original
1060087/0209/0647, versus651's21,823/15,527/14,347. Board-checkOFF/ON agrees.
Trial1060350's17,788→16,689 also occurs on unchanged source; trial1060008's
20,947→21,051 follows the fee-reporting correction instead.

Exact five ten-game-chunk replay681 with unchangedi91PGO and2workers retains
all50 outcomes/digests but repeats the first four work differences. This rules
out chunk size alone, not worker/cross-job cache accounting. No source cause
or CPU delta is inferred. Preserve these differences in the final651 historical
control split; an outcome-identical original arm is not a work-identical arm.
Evidence: `logs/mana-proto-a/{followup673-679,chunks681}/`, report111.


Forced-pool control682 then tests the same five singleton cases under a1KB
shared pool and an unbounded pool, both using unchangedi91PGO. All ten win
turns/digests and all five paired work counts agree; engines/driver exit0.
This does not reproduce the historical differences and provides no basis for
a plan-pool fix. The source's residency-independence mechanism survives this
selected test. No cache, budget or payment policy changes follow. Evidence:
`logs/mana-proto-a/pool682/`. Other cross-job causes remain unassigned.


## Current zero-admission Gods observation (819–820)

Untraced native805 exactly reproduces current i106's Gods1060172 oldT6/A7
wins/digests/work against the live whole798 pair. A reports1872gate asks,
all prefilter refusals,0successful gate admissions and0certificate payments.
That is not evidence for an added playable branch. It is also not a proof
of identical menus: walk/index context can differ as discussed above.

FD_TRACE819 preserves exact win turns and digests. Old work remains95897;
A becomes146427 versus untraced146481. The original checker exits1 on that
54unit difference; engine own0. Analysis820 records the difference without
replaying or claiming observer-neutral work. AtT2, both traces initially
estimateT6 through Loot; the returned shallow forecast/committed first plan
then differs (old holds, A casts Loot). Both are unverified forecasts, not
new actual8 misses. Native actual8 old/A already bothT5 in804.

The trace does not establish a cache root cause. The later native-policy key
trial832–833 preserves every selected result/work count and is reverted for
no demonstrated benefit. It supplies no quality fix or population cost result.
Separately, common-state836 confirms a useful original8 provider timing miss
(T2state6 versus legal5); see the Magus continuation review.

## Completed current-source population798

Frozeni106 source1b05, exact651manifest,177000games/87reusedgroups now complete.
Fixed cycling policy main69:7better/59tie/3worse,42earlier/7later; balancedCPU
+10.1% versus units+0.1%. EDF4.019→4.020,Gods5.541→5.542 andCyclone4.737→4.738
still fail the per-deck finite criterion. Every later context recovers actual8/b0
(38games/19contexts,825), which does not waive the means. Reports138–139 and
whole798-complete preserve full raw results and exact frozen attribution.

All17forecast contexts reproduce with source-exact work/play in838. ThreeA-only
standard cases keep exactwork/play under FD_TRACE839; breakpoint-node-OFF842
restores their wins, whereas prefix-cache-OFF840 does not. Resumed-versus-complete
apply needs investigation. These are diagnostic controls, not attribution of
all quality costs or authorization to remove searched continuation choices.
