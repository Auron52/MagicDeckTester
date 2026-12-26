# Empty-stack preparation Pass: copy-only optimization

PRIVATE commit `4cda2341fbc74d1858db32dd77ae469cfef3c86c`, source
`0d6f1ca852c74e97bffcdbdfc79a9a2795a8b913`, tests
`d992a72bb558c0d16eaedaf54440738c031d9afc`.

The completed current1111 cost check was **5.1622054× Hinata**, above the3×
admission limit. Three bounded current-policy CPU samples put main preparation
at46.41–50.93% inclusive cycles; state copies took8.18–18.32% self cycles.
These overlap and do not predict this change's savings.

Previously, every preparation child copied the whole game state, including a
drawn empty-stack Pass whose application immediately returns Complete without
changing that state. That one endpoint now borrows the current node. All other
children remain owned. Constructors, actual application, keys and read witnesses,
budget charges, menus, traversal order, census, dominance and endpoint emission
remain in place. A runtime guard forbids a borrowed result from remaining open
and entering the pending frontier. No provider rule or candidate was added or cut.

A root-only shortcut was rejected: native Cantrips has no demonstrated admission
for an empty-root main preparation window. The selected change also covers the
terminal empty-stack Pass after real spell/trigger resolution.

The appended test compares the original copy path with the borrowing path across
24 configurations: both main phases, paid Opt, an additional Bolt response,
lethal cast trigger, failed draw, and unlimited/finite budgets. It compares ordered
complete plans and owned script values, exact replayed states, work counters,
priced units, budget use/binds and tutor/combat read witnesses. Test-only overrides
restore the production setting through RAII.

Independent review is **STATICPASS_RUNTIME_PENDING** with no required fixes;
the accompanying report records remaining specialized coverage limits.
Compilation, functional qualification, PGO, performance and quality are separate
requirements. No measured saving or adoption is claimed here.

`run-development-build.py` runs official `./build.sh release` for five targets,
then the pinned `qualify-functional.py` recipe (installed under its recorded
scratch filename). ROOT supplies fresh admission, verified actual completion
supervision and monitored GO before execution. `watch-development-build.py`
provides the separate recurring two-hour status timer. The canonical handoff
records actual stage paths, identities, process IDs and next actions.
