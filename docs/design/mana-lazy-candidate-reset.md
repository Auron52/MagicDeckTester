# Defer clearing candidate summaries until they are built

## Motivation

The selected Gods1060480 control rebuilds the augment context about2.9M
times while compiling only about1.1k new candidate summaries. This physical
miss counter excludes candidate-cache hits; it does not prove that most calls
return early. AugBuild currently
assigns a fresh AugCand to every slot before checking board-hard/scaled
conditions. This is an optimization lead, not a measured cost saving.

## Prototype and invariant

DefaultOFF `MTG_AUGMENT_LAZY_CAND_RESET` resizes the candidate vector and
marks each slot state0. Its old payload is then unreadable. AugBuildCand copy
resets the entire object before setting state2 and computing any summary,
including paths that return early. The copy reset retains the same string
capacity behavior as the old vector assignment.

All payload consumers are in ResourceAugmentWalkExtra,
ResourceAugmentMayPay and AugProbeWith. Each ensures state0 is built before
reading a payload. The full-walk summary initializes all slots before its
second loop. Unsafe-board returns read no candidate payload. The vector's
size, not a payload, still establishes the scope's candidate count. Landed
AugPre copies retain the same invariant.

No model field, key, bound, verdict, certificate, menu, order, price or raw
work counter changes. The flag is captured per AugPre, so initialization and
first-use reset use the same mode. A functional test reuses a slot for Ritual
and a four-black-pip creature, grows/shrinks the vector, repeats cached
candidates and taps a source; earlier Ritual supply must not carry over.

## Validation and cost

Build643 explicitly rebuilds all three targets. Full645 passes4,848cases /
3,858,055assertions with zero skips, board checks and all three prototype
flags enabled. A test review then adds distinct physical boards and asserts
fresh candidate builds: warm complete summaries would otherwise hide a
missing payload reset. Only that test changes; explicit test rebuild646 and
its focused replay pass1case/29assertions. The production source remains
identical to the full645/gate644 engine.

Gate644 completes1,556games: all972 price638 baseline outcomes/work remain
exact, and584 lazyON copies match their lazyOFF win turns, digests, final
fingerprints, work and price counters. Both price modes and every explicit
unlimited witness are included. Board/enabler mismatches are zero. The five
known flagOFF1060075 fidelity observations remain.

CPU647 fixes priceON and varies only lazy reset on14 selected cases, four
copies/arm, in one32-worker matched-Release pool, balanced order and same-seed
concurrency. All112replays match644 outcomes/work. Balanced threadCPU is
0.994overall and0.981on Gods1060480. This is a small selected result; no PGO/
all-deck saving or solution to the whole553 overhead is established. Model/
candidate build counts need not fall: preparation per build changes.

The experiment remains defaultOFF. Evidence:
`logs/mana-proto-a/lazy644/validated.json` and adjacent data.
