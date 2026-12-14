# Orchard: source trace and diagnostic R4

Source407fe5c3 is unchanged. CMC's ALONE generation is untouched. This report
records source inspection and an unapplied diagnostic preparation, with no
compiler, simulator, new quality run, relaxed guard or adoption claim.

There is a structural reason for nonactivation in standard search: IdOrderHintOn
is default-on; IdHintScope installs or inherits a per-decision hint map; both the
full-line and hybrid roots hold that scope across their search. A nonnull
`g_idh_map` makes SearchFramesInstalled true, ForeignContext true and Context
return nullopt. An otherwise eligible completed-list route/same-state consumer
therefore declines before comparing plans in that context. Exact original-source
locations and SHA256 are in the companion JSON. This conditional call-chain proof
does not count which paths the completed census actually reached, distinguish
prior lazy/nonplain rejection, or establish that all zero counts have this cause.

The original guard protects live caller frames from trial side effects. Disabling
ID hints to make a fold activate would change the algorithm and confound the
experiment; removing its proof guard is not a sound repair. A useful future
strategy must isolate/restore the relevant caller state or prove equivalence
without borrowing it, and still meet quality, per-slower-game recovery and actual
branching gates. No such strategy is implemented or verified here.

R4 retains R3's33path counters and adds14consumer-local, nonexclusive details:
route and same-state decline counts for line-cache handoff, deferred two-pass
state, two-pass walk, probe values, oracle values, hint map and profiling frame.
They run only under the two existing census flags. The shared aggregate remains
nonexclusive and must not be attributed to a consumer without its local counts.
No guard, candidate, work charge or old census format changes. R1/R2/R3 immutable
preparations remain preserved. R4 original-file SHA9a35e6aa5dae303610416c43d993ffac022ce0474d54937cb294a196e14bd1dd;
patch SHA3cfdc1d288d5ba69d15d25baaf16458d78976ac88c5d36f498943d5ffbd1afd4.
Static review and actual git-apply-check pass; unapplied/uncompiled. Before runtime
use, apply on a private forward branch, official guarded build.sh, compare OFF/ON
physical-game turns/digests/units, then inspect consumer-local counters. Keep all
current native artifact inputs frozen until their dependent phases finish.
