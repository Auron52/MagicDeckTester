# Native main windows in offer probes: deferred work (2026-12-28)

The Triple Triad crash fix `7befce484` ends only dredge and Keranos offer probes that open a native main window under a live apply with no search horizon. Their answer is already fixed at that window. The fix was byte-identical on every sampled game the base could complete; see `logs/tt-native-crash/report.md` on `wip/tt-native-crash-20261228` for the trace and evidence.

The following work remains separate from that fix:

1. **Other probes can reach a window without a horizon.** The Well, damage-reflection, end-of-turn hold, loam, harvest, ring-bearer and slot-prefix probes can run inside live-apply continuation enumeration. Their answer can depend on the continuation, so ending them at the window is not known to preserve it. Decide whether live-apply enumeration gets a real horizon and budget, or whether a particular probe can stop early by a proved rule; then add a focused repro for each affected probe.
2. **Continuation lists are cached by board alone.** A list derived inside search can include a main-preparation stub or an end-state probe answer that depends on horizon and budget. Serving that list to a live apply could reach `PrepPlyMerge` without a search context. This has not been observed. Audit the cache key and the origin of every stored list before changing it.
3. **Triple Triad's dredge axis may be unnecessary.** Its deck-wide dredge marker comes from the opponent pool, while the stolen casts go to the opponent's graveyard. Verify whether any owner-controlled dredge offer can arise before disabling this axis for Triad.
4. **Probe work is not fully charged to the search budget.** The broader first crash-fix prototype (`832b0e236`) ended probes inside search too. On Triad gi18 it kept the T4 win and digest but raised CPU 3.5–3.8 times despite fewer work units, with live search applies rising from 254K to 9.5M. A sound early stop would need probe charging and a new play A/B.
5. **Two base Triad games remain extremely slow.** Seeds 7350006 gi5 and 7350014 gi13 each ran for roughly an hour on the base binary and were excluded from the crash-fix sample. Diagnose their cost independently; the crash fix does not address it.

Do not widen the narrow crash fix based on its passing sample. Each item above needs its own soundness argument and measured play/cost verdict.
