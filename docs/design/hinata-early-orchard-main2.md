# Hinata early Orchard taps in main 2

Owner: Codex root; same active Coin landing → Triple Triad goal. Read-only standby:
continuity_backup_v3. Root's verified25-minute and separate two-hour active-session
timers cover this work. No crash/closed-host wakeup guarantee is available.

User requirements (2026-12-11): no Hinata cap increase or additional cost allowance;
tap Orchard early in main2 and keep the chosen colored mana until spent or the
phase ends. Do not tap early until actual Hinata is on the battlefield. Before
then keep white available for a newly drawn Hinata. Preserve blue/red funding
beyond the next breakpoint; do not choose a new color after a reveal.

Stage: UNBUILT prototype of the shared main2-only phase policy, behind existing
default-OFF MTG_HINATA_ALL_MAIN2 arm. Executor, searched enumeration and lookahead,
and horizon/d0 first-main solve return the same empty, land-declined plan. The
initial held land remains eligible in main2. The d0 executor and rollout land
fallback follow the moved phase. Three focused tests cover first-main pass and
searched/horizon menus, initial main2 land eligibility, no-second-main safety,
and actual d0 executor land/cast behavior. No runtime result is claimed.

Next action: independent source review, admitted one-compiler Release build and
focused tests, then small source-matched phase-only quality/cost controls. Only
after those checks add the actual early-tap representation as a separate change.
No PGO/long new-source study is launched. Existing c934 final827 engine2618339,
full-unit build and references queue remain frozen and unaffected in another tree.

The reviewed Orchard design is archived in the coin-admit handoff evidence and
at build/scratch/codex-coin/orchard-early-tap-fold-review/review.{md,json}. It proposes
canonical physical-source order, a concrete joint-payer color witness, literal
residual float and deferral of color-critical taps whose suffix funding cannot be
proved. The old replay-only wildcard hold is not an autonomous implementation.
Newly resolved Hinata, new Orchard entries, and real main2 untaps require real
continuation/collection points. The tap fold itself is NOT IMPLEMENTED yet.

Other-owner files: PRIMARY test/ref_bench.json and untracked Triple Triad files
belong to the user. No source other than this prototype branch may be edited
while its jobs are frozen. No GT/default/cap/artifact adoption, no viewer startup.
