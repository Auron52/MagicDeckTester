# Native main windows opened by enumeration probes

The Triple Triad crash fix in batch 11 ends a dredge or Keranos offer probe at a native main window **only when the live apply has no search horizon**. The probe's requested offer is already known at that point, so this fixes the observed `native main continuation has no current search horizon` exception without changing completed search paths. Evidence and repros are in `logs/tt-native-crash/report.md` on `wip/tt-native-crash-20261228`.

## Remaining cases

The Well probe, damage-reflection probes, end-of-turn hold probe, loam/harvest/ring-bearer probes and slot-prefix probe can also test-apply a plan while a live breakpoint continuation list is being enumerated. Their answers may depend on the continuation after a native main window. Ending those probes at the window would change the question they answer. The engine needs an explicit policy for giving such live-apply probes a horizon and budget, or for declining them at the window. No observed crash in this group has been fixed.

`BpEnumEntryFor` caches continuation lists by board. A list derived inside a search can contain a preparation stub whose meaning depends on that search's horizon. If the live apply later reuses that list, `PrepPlyMerge` could throw `main preparation stub has no current search context`. This is a structural risk, not an observed failure. An audit should compare the cached list with a fresh live-context derivation before changing the key or memo policy.

Triple Triad's opponent pool sets its dredge flag, but stolen casts go to the opponent's graveyard. Check whether its own dredge offer axis ever changes a choice. If it is inert, removing that axis for this deck would avoid one scratch apply per enumerated plan. Measure that separately from the crash fix.

The broader probe-stop change `832b0e236` completed the crash game but made a sampled Triple Triad game 3.5–3.8× slower in user CPU time despite fewer work units. Its nested continuation search had been charging the budget while the probe apply itself was not. Any broader collapse therefore needs an explicit probe charge and a separate play A/B.
