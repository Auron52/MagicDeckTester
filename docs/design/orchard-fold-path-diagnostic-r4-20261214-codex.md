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

## Additional isolation review — 2026-12-14 20:03 UTC

A future pointer-only suspension needs more scrutiny than the seven frame
pointers. `IdHintScope::~IdHintScope` moves its owned map into
`idhgame::t_prev`; `IdHintFind` consults that previous-decision map on a current
map miss. Nulling `g_idh_map` can permit a nested scope to own a new map. Thus a
future isolated trial that enters such a scope could change the caller's later
hint lookup even after restoring the original pointer. The current proof does
not do this: it rejects the installed frame before apply. This is a conditional
hazard for a proposed repair, not evidence of a live mutation or a proven
reachable nested scope in an accepted plain plan.

The existing seven-input unit seam tests early rejection and preservation with
empty objects; it does not prove an isolation scheme preserves populated caller
objects or the previous-decision map. Any forward isolation implementation needs
sentinel contents in current and previous hint maps, caller-owned frame objects,
and repeated sibling trials. It must preserve those contents on accepted,
static-rejected, runtime-breakpoint-rejected and lethal trials, while retaining
actual work charges. Unhandled foreign frames must continue to decline. Normal
search keeps ID hints enabled; a diagnostic run with them disabled cannot prove
the repair's quality or cost. These future tests and implementation remain UNRUN;
the immediate next runtime step remains the prepared R4 attribution census.

Source inspected without modification: IdHintFind130536, IdHintScope130555,
its destructor130562, SearchFrameForTest139845, unit fixture4342. Original
TurnSolver SHA and R4 patch above remain unchanged; no build or engine ran.
