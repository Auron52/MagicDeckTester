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

Independent review of behavior1c287fb9d completed 2026-12-11 20:30 UTC:
CHANGES REQUIRED. Main1 return bypasses full-depth/hybrid root; horizon M2 land
is applied after solve while live d0 applies before; classifier kill-switch
leaves held-land fold on. Full report archived on coin-admit. Root correcting
source before admitted build. Current prototype remains UNBUILT/UNRUN/default OFF.

Root source correction (UNBUILT/UNRUN): searched main1 now keeps the original
FullSearchLineHybrid planning host and consumes its idle pre phase before any
land/cast execution; d0 passes early and both restore staged zones. Horizon
main2 plays the moved greedy land before solving only at turn_depth<=0. Held-land
fold derives from ProviderMain2Only so kill switch/no-second-main stand down.
New meaningful fixtures check finite+unlimited searched committed M2 execution,
horizon-vs-live lethal funding (held, used, tapped and absent land), and effective
gate equality. Review/build/runtime verification remains required.

Re-review identified that the idle lookahead report(-1,0) could be read as a
verified past win by non-convergence telemetry. Corrected to ordinary max_turns+1
no-proof sentinel and adjusted focused assertion. Still UNBUILT/UNRUN.

Build/check preparation at 2026-12-11 20:41 UTC: immutable source e0fc66fe4 /
7815e15ed448fc35d4cda265affdf03d3c328d5e; independent follow-up review
followup-5c5f8d9a9.md clears three prior source findings, with final sentinel
correction inspected by root. Preparing one-compiler/one-slot4GiB Release
DEVELOPMENT check (not a long acceptance study):
`bash build/scratch/codex-coin/hinata-main2-release-e0fc66fe4/run.sh`.
Output is the same named directory. It must wait current fullunits0 AND strict
references0, then fresh nproc/memory admission: reserve successor9GiB + observed
old-tail HWM + compiler4GiB + host3GiB under physical RAM. Source/test/runtime/
scripts/inputs frozen before launch; exact binaries and actual engine argv/env
captured, routine and kill-switch fixtures followed by ten exact arm-OFF controls
and four canonical/heldout phase-ON cases. No cap change or policy adoption. Root
owner/standby/timers and completion waiter cover this queue. At this checkpoint
no compiler/new engine has started; current fullunits~350/406 and references
still waiting. Next is actual runtime evidence, then separate early-tap design.

Pre-build fixture correction at20:45: live AIEngine.TakeTurn needs the real stack
resolver callback to apply damage/permanents; focused fixtures now use GameEngine
through existing MtgTestSeam::GeResolveStack. Test-only change, SRC7815 unchanged.
Root stopped ONLY zero-admission waiting queue2640407, actual tool2153 exit143,
no build/engine markers. Original scripts/proofs retained unchanged. Its EXIT
trap incorrectly wrote marker0 on TERM while waiting; actual143 is authoritative,
not a successful runtime. Explicit proof in zero-admission-actual-tool-result.json.
Prepare fresh r2 directory with explicit TERM143 trap and new test input hashes.

Actual r2 development check completed 2026-12-11 21:32 UTC: build52/52 PASS,
routine323cases/321passed/2failed (sixassertions),18,297 plan-signaturechecks0
mismatch. No controls/phase probes ran. Failure was two new fixture boards
providing only four mana for Crackle X=1 ({X}{X}{X}{R}{R}=five without Hinata).
Correct test-only setup adds one Mountain to both the searched board and horizon
board; horizon still needs its held untapped land for the fifth mana. Engine src
unchanged7815e15e. Original r2 logs/scripts retained; exit marker1 and bothqueue/
body PIDs ended. Completion2170 harvested with no terminalpayload; session40195
alreadyreaped, so do not invent an independently captured actual toolreturn code.
Fresh corrected validation directory must rebuild testtarget through ./build.sh,
rerun routine/kill-switch then ten exactOFF controls +four phaseprobes with same
proof/admission/detectors. Current correction unbuilt; source remains defaultOFF.
