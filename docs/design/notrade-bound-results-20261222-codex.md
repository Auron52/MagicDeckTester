# No-trade payment bound: validation results, 2026-12-22

The original condition is **not exact**. Its held-out sample saves3.4% thread
wall time with unchanged win turns. Resource-cost and strictly-positive-source
guards repair all demonstrated payment consequences. Their completed held-out
study has5,120 identical outcome/turn/digest pairs and balanced wall/CPU ratio
0.995 (about0.5% saved). The independent life-guard isolation is now COMPLETE:
5,120 shared-seed triplets have identical win turns, with balanced wall ratios
0.987 strict /0.988 relaxed. Relaxing life has no clear measured advantage here.
Its DIAG found63,115 exact life-only improvements and45 initially classified
as other. Follow-up classified all45 as life plus definition-cache differences,
with no additional game-state resource difference. USER has approved guarded ON for goldfishing with life guard ON at the next
natural integration point, explicitly without interrupting current runs. The
PRIMARY source integration is committed as `9ebc48cb8` (source `0d8ddb39`);
the reader and life guard now default ON. The frozen PRIVATE Cantrips source
and copied runtime remain unchanged until their separate integration boundary.
Local current-source validation is pending after the timed cohort. Hosted
Windows build passed, but one historical already-won DROP-COVERED fixture failed;
its original negative is retained and an isolated original-fixture diagnostic is
running. No passing final validation is claimed. Interacting 1v1 callers must
explicitly disable the global reader until separately validated; control-mode
has not been modified. Exact ownership and current checks are in
[`notrade-cantrips-codex-continuation-20261222.md`](notrade-cantrips-codex-continuation-20261222.md).

## Remaining diagnostic differences classified (22:09 UTC)

All45 originally reported other improvements reproduce in eight EDF/Selesnya
games. A fresh official full-core diagnostic build matches the original win
turn, play digest, work units and DIAG counts in each game, both with tracing
OFF and ON. Complete GameState equality holds for every one of the45 after
normalizing only active-player life and battlefield/player-zone Card.m_def
definition-cache pointers. No energy, floating mana, source state, ledger,
stack or other game-state difference remains. The earlier battlefield-only
cache test was insufficient; player-zone cache differences explain the rest.

The diagnostic build passed987 regression cases /3,404,963 assertions and90
Cantrips cases /111,454 assertions with tracing OFF and ON. Its isolated source
is `d2a36af97186cbc3e222d5abe2dc92c37c31ff9c`, test tree
`cb98d633e2bed1ef48b3ae7f353aab123c46a110`, engine SHA256
`476781dfb6911efeea314f90ad9634cf43560775b40eb85ad66370918347ef53`.
This is matched diagnostic evidence, not a general exactness or interacting1v1
proof. The broader individual-process attribution stopped on a Wellwisher
work-count mismatch despite identical turn/digest; its partial negative receipt
is retained rather than presented as a complete census.

Frozen witnesses and exact qualification:
`build/runs/notrade-other-witnesses-v3-20261222-codex`.
Recommendation: retain the resource and life guards if enabling the bound;
dropping the life guard offered no clear additional saving in the matched study.

## Final life-policy isolation (21:36 UTC)

The normal pooled run completed1,024 jobs /18,944 outcomes, including3,584
DIAG games. Strict report returned0 after checking all46 runtime pins, frozen
source/binary, manifest, complete game identities, work sums and successful
completion. Source `a7bb2d71d8e3bc656f051d3d6f5a8d51eeb078d1`, PGO binary
`f698298b3e10da22eb763392550183acc0cbc68971388d2ebcff60bc4f4296e4`.

All5,120 physical seeds have identical outcomes and win turns in OFF, strict ON
and life-relaxed ON:5,095 wins per arm, penalized mean4.6279296875 (cap8,
unwon scored9). Each ON arm changes one actual-play digest, the previously
replayed Hinata2HGseed96810100/gi99; both still winT4, and their traces are
identical to one another. That replay finishes one life lower even with the
strict guard because the search chooses a different line. A local payment guard
does not guarantee whole-game life equality.

| Arm | Balanced thread wall ratio | Balanced CPU ratio | Work change |
| --- | ---: | ---: | ---: |
| Strict ON /OFF |0.987|0.987|−0.004436%|
| Life-relaxed ON /OFF |0.988|0.988|+0.005911%|

These ratios cover320 paired16-game chunks, representing5,120 physical pairs
for each ON comparison. They do not show a material additional saving from
dropping the life guard. Absolute timings are not comparable with the earlier
independent samples or compiler training.

Strict DIAG actually ran924,815 eligible refinements and found0 improvements.
Life-relaxed DIAG ran1,608,058 and found63,160:63,115 boards equal after
normalizing only active-player life, plus45 boards failing that strict test.
The latter initially required inspection; the follow-up above establishes life
plus definition-cache differences in all45 matched calls.
Aggregate eligibility12,939,897 also includes skipped ON calls. Resource
vetoes3,798,458; zero-net vetoes0 (the constructed converter unit covers that
case). No interacting1v1 validation or general exactness proof is claimed.

Frozen evidence: `build/runs/notrade-life-study-20261222-codex`; published
outputs, strict report, totals, timing and hash receipt:
`logs/notrade-life-study-20261222-codex`. Original study inputs remain unchanged;
the45 diagnostic improvements were inspected in an isolated build. The USER retains the final
default choice; Cantrips work continues independently.

## Proof and executable counterexamples

At equality (`suffix_max[0] == E`), the same tapped sources can produce the same
amount of mana while avoiding a non-mana cost. Brushland + Wild Growth paying
`{1}{G}` can choose Brushland’s painless colorless face; Aether Hub + Wild
Growth can similarly avoid spending energy. The bound’s “no face gains life or
energy” check does not exclude these improvements. Both direct tests pass OFF
and fail ON. DIAG reports two eligible calls and two better payments.

A third passing test explains one source of `suffix_max[0] < E`: the engine’s
legacy Arbor Elf projection can re-use Forest + Wild Growth, while the manual
face table excludes the untap action. General board-dependent face monotonicity
is also unproven; see `notrade-bound-face-audit-20261222-codex.md`. The Arbor
fixture does not itself demonstrate a payment improvement skipped by the bound: full
refinement also finds none there. It identifies a proof obligation, not a third
observed gameplay failure.

## Constructed life-only win consequence (executed06:41UTC)

Life is not the goldfish optimization objective, but sometimes buys a useful
action. A legal constructed payment now has an executed continuation: postcombat,
our life3/opponent2, Brushland enchanted by Wild Growth pays for Wall of Blossoms.
The painful green face leaves2life; the painless colorless face leaves3. Wall's
actual cast and ETB draw reveal a previously inaccessible Gitaxian Probe. Only
the3life position admits its surviving2life cast, and the actual Guttersnipe
trigger resolves above Probe for an immediate win. With2life the engine refuses
the losing cast. Paying exactly2 is legal Magic, but loses to state-based actions
before the waiting trigger can save us.

OFF, strict-life ON and both DIAG policies preserve the win; life-relaxed ON
skips the refinement. Seven guard/diagnostic modes run without clearing the memo
between them. DIAG correctly reports life_only=1/other0 for the supplied payment.
The counter+life fixtures pass2cases/247assertions; repaired focused Cantrips
suite passes37cases/1,818assertions. Test-only commit490639d26 follows separate
census-array repair19b41c4bc, sourcec008b1b0a25fc622d722c2a2b202e2c7bb400096.
Preserved executable: build/scratch/cantrips-analysis-20261222/perf-audit/repaired-only/mtg-cantrips-test,
SHA2563abd9d16e73a9e92520300b482865394b3bb72eb285e5866fbf0763a35cb556a.
Run `--test-case='Cantrips: constructed life-only*'` from the private worktree
named in its adjacent source-receipt.json. Logs: repaired-only-new-fixtures.log
and repaired-only-tests.log in the parent perf-audit directory.

This is an outcome after a supplied legal payment, not an observed default-payer
or shipped-Cantrips game regression. The normal PAINLESS_AURA_PIP payer already
avoids this exact painful payment. The fixture mixes implemented cards to test
the global claim. Full source/rules/reachability limits are in
cantrips-life-resource-audit-20261222.md. Keeping the existing life-spent veto
addresses this constructed consequence, including future1v1 use; opponent
validation remains unrun and control-mode is untouched.

## Constructed energy consequence and repair assessment (03:32 UTC)

The USER clarifies that life is not a goldfish objective, could matter in1v1,
and that the measured savings merit a serious drawbacks/repair assessment before
rejecting the shortcut. The developing `control-mode` branches are independent;
no interactive-opponent validation is claimed here.

New executable test `pay refine: skipped energy preservation prevents the next
blue payment` runs both original arms using thread-local overrides. Starting with
one energy, Aether Hub enchanted by Wild Growth pays `{1}{G}` using its green
face plus the Aura. OFF refines to the Hub's free colorless face plus the Aura,
preserving one energy; ON skips and leaves zero. Both have identical taps and
zero float. After the next turn's untap, the actual shared payer
`TapForCostDirect(..., {U}, false)` succeeds only OFF. Thus this lost energy can
prevent a subsequent colored play, even in goldfishing. This is a constructed
payment sequence, not an observed win-turn regression or a full searched game.
The new test passes **1 case /24 assertions**, both original arms checked.

Reproduce the original condition with the preserved executable
`build/scratch/notrade-cantrips-20261222/mtg-regression-test.original-bound`
(SHA256 `9e7e795e42c3dc065402d67c5cf84d8b4cd9ca1cc287bea852c5c2105936ee26`)
and `--test-case='pay refine: skipped energy preservation prevents the next blue payment'`.
Build/test logs: `energy-consequence-build.log`, `energy-consequence-test.log` in
the same scratch directory. Build was through `./build.sh release -- --target
mtg-regression-test`, two small-lane slots; test one slot.

Implemented a conservative resource-cost guard in the experimental condition:
if the original payment reduced life or energy, run the full refinement. Both
resource tests now pass ON, and the two-arm continuation test retains the energy
and pays the next `{U}` in both arms. Focused guarded-ON checks:4cases/65assertions
PASS; all current regression units:985cases/3,404,780assertions PASS. The guard
also preserves these resources for1v1; opponent-policy validation remains unrun.
It does not prove the independent source-ceiling assumptions.

A quick Release development census (128 games across the eight eligible suite
decks, shipping play settings) completedrc0. Of163,583 calls that the original
condition would skip, the guard allows67,633 and vetoes95,950 (41.34% remain).
Full diagnostic refinement found **zero** improvements among the67,633 retained
calls. This measures call eligibility, not runtime retention or exactness. Pins,
manifest, report and outputs: `build/scratch/notrade-resource-guard-20261222/quick.*`.

## Constructed same-phase converter consequence (03:57 UTC)

Board: Forest #1 enchanted by Wild Growth, Arcum's Astrolabe #2, Forest #3,
no life or energy spent.
A legal `{1}` payment taps #1 for green, feeds Astrolabe's `{1}` activation,
then spends its blue output, leaving one green floating. Astrolabe adds zero net
mana. The two newly tapped sources and new surplus satisfy the current automatic
refinement trigger; this is within that caller's domain. OFF refines this to
Forest #1 alone, leaving Astrolabe untapped. The life/energy-guarded ON condition
skips at ceiling equality and leaves Astrolabe tapped. A second actual
`TapForCostDirect(..., {U}, false)` payment that same phase succeeds only OFF:
The retained green or Forest #3 feeds the released Astrolabe. This is a constructed legal payment
sequence, not a measured searched-game win-turn regression.

Three modes OFF/ON/DIAG pass **1 case / 58 assertions** against intermediate
source `014c3e52826911ec57e9702236d524034e858e15`; DIAG reports eligible=2,
found=1, resource-veto=0. Evidence: `zero-net-surplus-test.log` under
`build/scratch/notrade-resource-guard-20261222`. Preserved executable
`mtg-regression-test.zero-net-surplus` (hash recorded alongside the binary);
test case `pay refine: zero-net conversion must stay untapped for the next colored payment`.

The equality proof needs every source to contribute strictly positive net mana.
Implemented the narrow repair in private commit `eabb428d4`: retain full refinement
if any source class has `max_net <= 0`. The original resource guard remains. The
default is still OFF. Source tree: `9d600040cc823f16cd0f322371720ac708cbf470`.

Private Release validation completed at04:29UTC through `./build.sh`:

- Focused global-ON payment checks: **6 cases /225 assertions PASS**. The
  converter test now requires OFF/ON/DIAG all to release Astrolabe and pay the
  subsequent blue cost. The zero-net veto activates in the focused tests.
- All global-ON regression units: **986 cases /3,404,841 assertions PASS**.
- Combined-guard quick128-game DIAG: **67,633 eligible /0 better**,95,950
  resource vetoes,0 zero-net vetoes. All eight job digests, outcomes and work
  exactly match the earlier resource-only DIAG sample. This sample does not
  exercise the constructed converter defect; the unit does.41.34% of the
  original eligible calls remain, which is not a runtime-saving measurement.
- Actual Selesnya witness (seed96400024,gi23): OFF/ON now both winT5, have26
  final life,1,347 work units, and per-game digest`bef7c3acc8cc7659`. Both entire
  turn/action/board arrays equal the original frozen OFF trace. The original
  ON trace ended at25 life and used1,359 units.

Evidence under `build/scratch/notrade-resource-guard-20261222`:
`positive-focused-tests.log`, `positive-all-on-units.log`,
`positive.quick.{manifest,pins,report}.json`, the quick stdout/stderr, and
`positive.witness.*`/`positive-witness-traces/`.
Private mtg SHA256:`c3d1865a301b3907bf9f57816f263827cb9d4c217a721e5701866dce26551afa`;
regression executable:`6a0a11df9be3dd19163cb0ae0c91489a044b7c7ed5d23a12785527185dae982b`.

## Combined-guard held-out measurement COMPLETE (05:22 UTC)

The tested repair is integrated as6e80b767d, source9d600. Final named-deck PGO
completed05:08UTC, binarySHA256
c3409e2b8bc6f21bea1808ae95e7accba9c54193293e4ba20ca249c8b1954fcf;
training8jobs/384games. OUT2/final-pgo preserves training inputs/logs/hashes.
Frozen stage build/runs/notrade-resource-guard-20261222-codex and published
logs/notrade-resource-guard-20261222-codex preserve the complete672-job,
12,032-game run at32workers/RSS17GiB. Strict report PASS; normal BATCHdone/rc0,
source/binary/runtime pins, exact game identities, means and work sums checked.

Independent seeds96600001/96610001: **all5,120 physical pairs have identical
outcomes, win turns AND per-game play digests**. Both penalized means4.652734375.
DIAG:4,262,773 eligible calls,0 better payments,3,767,585 resource vetoes and
0zero-net vetoes (constructed unit covers that defect). Eligibility includes
ON-arm calls; it is not4.26million distinct game states or physical games.

Balanced wall ratio≈0.995, CPU≈0.995 (about0.5%saved); naivewall0.995699,
threadwall/game1960.255664OFF /1951.824805ON. Work20,890.111523OFF /
20,891.997266ON per game, **0.009027%more** ON. Search-budget traversal can
spend additional units even while skipping payment verification; no played
line differs in this sample. Balanced report counts320 paired16-game chunks,
160ofeachdispatchorder, representing5,120physicalpairs.

This repairs all demonstrated resource/converter consequences, but retains much
less of the original3.4%saving. Absolute original/repaired timings are not
comparable: independent seeds and different frozen compiler training. Their
ratios each compareON/OFF within one binary. No general exactness or1v1-match
certificate is claimed. Next isolate the life guard per USER's goldfish
objective, retaining energy and strictly-positive-source guards. DefaultOFF
remains while that experiment proceeds; do not equate ignoring life with an
exact bound. Preserve both completed measurements.

## Frozen pooled measurement

- Source tree: `310f48bb749193b860eba2465b433daa92ef74a0`.
- PGO+LTO binary SHA256: `06ddfb31efe0fd5b467037e7288256c3d4eb58c17593cfae8d417e894aeaa428`.
- One pooled run: 672 jobs / 12,032 games, 32 workers, RSS cap 17 GiB.
- Census: 1,792 games spanning d0, d3, shipping play and 2HG; all eight
  regression-suite decks whose main/sideboard scan enables same-phase untappers.
- Held-out A/B: 5,120 physical pairs, 512 standard + 128 2HG games per deck,
  equal seed AND game_index, interleaved 16-game chunks, balanced first-arm order.
- Strict report verifies source/binary/runtime-input hashes, manifest, exact game
  identities, absence of duplicate games, per-game wins/digests/work, per-job
  means/work sums, completion and successful exit.

DIAG found 29,268 better-payment results among eligible calls. This counts
refine calls, not distinct games; only the first 20 witnesses are printed.
The 7,821,311 eligibility total also includes ON-arm calls.

Every held-out pair has an identical outcome/turn. Each arm wins **5,099/5,120**
(99.58984375%); the same 21 games do not win by the turn-8 cap. The suite’s
penalized mean assigns these games turn 9: **4.639453125** OFF and ON. Thread wall per game: **1598.5125 ms OFF / 1544.1168 ms ON**;
balanced chunk wall ratio **0.966**, CPU ratio **0.965**. Work per game:
**20739.9131 OFF / 20733.0855 ON**, a **0.033%** reduction.
`ab_wall.py` reports 320 pairs of 16-game chunks, not 320 individual games.

| Deck | Standard mean OFF = ON (n=512) | 2HG mean OFF = ON (n=128) |
| --- | ---: | ---: |
| Hinata | 5.37890625 | 5.39062500 |
| Jumbo Cactuar | 4.10937500 | 4.10156250 |
| Selesnya Lifegain | 4.59765625 | 4.89843750 |
| EDF | 3.97265625 | 4.09375000 |
| Accomplished Alchemist | 4.85937500 | 4.89843750 |
| Elves | 4.20703125 | 4.58593750 |
| Wellwisher Elves | 4.48437500 | 5.00781250 |
| Green Stompy | 5.12890625 | 5.64843750 |

## Exact replay and state caveat

Selesnya seed **96400024**, game_index **23**, reproduces original pool work
(1347 OFF / 1359 ON), win turn 5, and digest `bef7c3acc8cc7659` on both arms.
On turn 3 both play Brushland and cast Ageless Entity using the same five
sources; OFF retains 20 life, ON falls to 19. The life difference persists
through the turn-5 win (26 vs 25). The action logs otherwise match. This is
an actual played-state loss, not only a hypothetical search branch. Matching
game digests therefore cannot establish full state identity.

Hinata seed **96400232**, game_index **231**, is the only changed held-out
digest: `c221e9e576751ca0` OFF / `dfe57143a2b59170` ON, turn 8 both,
494002 / 474418 work units. Exact trace replay completes with identical work
and per-game digests to the original pool. First actual action difference is
turn-6 MAIN_2: OFF casts Hinata, ON casts Crackle X=1; on turn 7 OFF casts
Crackle X=2 and attacks with Hinata, while ON casts Preordain, finds Reflecting
Pool and then casts Hinata in MAIN_2. Both finish turn 8 (OFF Crackle X=2,
ON X=3). Source code establishes that refine verification counts kPay work
against the priced budget, so avoiding refines can change searched lines even
without a different payment. The separate OFF+DIAG replay now reproduces OFF exactly (turn 8,
494002 units, digest `c221e9e576751ca0`) and reports **9736 eligible / 0 found**.
Thus the OFF trajectory has no better-payment result that ON would skip. The
first line difference is attributable to the changed priced search work rather
than an improved payment on this trajectory: `PayOptionOn` calls
`TapForCostShared`, whose core increments `workctr::kPay`, and the shortcut
omits those verification calls. Different unit-budget traversal can change the
chosen line even when refines return the same answer. This does not prove the
bound safe on other states; the Selesnya and equality disproofs remain. The
follow-up's source/binary/runtime inputs match the original frozen run.

## Checks and reproduction

Current-source regression unit executable: **984 cases / 3,404,753 assertions PASS**.
Focused OFF: 4 cases / 137 assertions PASS; DIAG: 2 cases / 21 assertions PASS;
ON: both equality counterexample tests fail as expected. Combined default-unset
validation finished: smoke **314/314 PASS**; regression **511 PASS and two stale
Modern Auras mismatches**. An independent build of the untouched pulled source
`da5dd90a0` reproduced both mismatches exactly: all 1,060 per-game outcomes/digests
and 5,229,653 searched work units match pulled base, current Release and frozen
PGO. These changes predate this work. No searched game became slower; the sole
changed searched line still wins turn 5. The depth-0 average improves from 5.6640
to 5.6030 (47 faster games, one slower after different fetch/shuffle draws).

After reviewing that line and depth-0 examples, the harness promoted only Modern
Auras via `--regression --deck=modernauras --accept`. Ground-truth check: **1,831
consistent, zero stale or missing**. Evidence, input pins and trace diffs are in
`build/scratch/notrade-cantrips-20261222/auras-compare/`. All 1,132 viewer
references reproduced without play/board/enumeration/shuffle/mulligan/contract
failure; both suboptimal references were strictly beaten. Windows CI remains
asynchronous and running; see continuation for its watcher.

Prepare and strict report: `docs/design/notrade-bound-validation-20261222.py`.
Frozen run: `build/runs/notrade-bound-20261222-codex/`. Published evidence:
`logs/notrade-bound-20261222-codex/` (batch output, staged receipt, input pins,
manifest, report, balanced wall summary, build and unit logs). Local scratch:
`build/scratch/notrade-cantrips-20261222/`, including witness manifest and traces.

The USER asks whether there were slower turns or other problems, and whether the
resource cost could be addressed for1v1. No paired win turn/outcome is slower,
including all4,096 standard one-opponent pairs; the1,024 2HG pairs also match.
An energy-saving payment is also skipped in a direct unit counterexample.
These are passive-opponent goldfish measurements, not interacting1v1 matches.
Keeping refinement when alternative faces can trade life or energy would address
these specific resource costs; that stronger eligibility rule would need its own
validation. No explicit default-ON ruling has been received; current default OFF.
Cantrips follows this handoff; no exhaustive mulligan or value-leaf generation
is authorized merely by analyzing that deck.

## Negative dynamic-yield candidate checked (11:52UTC)

A painland/Ancient Tomb plus Tamanoa can gain gross life without raising net
life, potentially increasing Accomplished Alchemist's mana yield during a
payment. MeasureFace's `gains` records only net life/energy, so inspecting that
field alone does not dismiss the idea. However this is not an actual caller-
eligible failure: GoldFishRunner.cpp's deck stamping arms damage events when a
mainboard/sideboard card has noncreature_damage_lifegain (Tamanoa), and
ManaPayment.cpp's `can_snap` explicitly requires `!state.dmg_events_armed` before
invoking payment refinement. These correctly stamped decks bypass this entire
refinement/experimental bound. No fixture, engine change, or successful direct
OFF/ON counterexample is claimed. Preserve the broader unproved ceiling scope;
do not present this particular interaction as a runtime drawback of the flag.

## Interim life-policy study inspection (2026-12-22 13:16UTC; incomplete)

A read-only inspection reverified all46 runtime input pins and found5,119
complete physical-seed triplets (18,941/18,944 total outcomes, including DIAG
games). Neither guardedON nor life-relaxedON has changed a completed win turn.
One Hinata2HGseed96810100/gi99 has different actual-play digests under both ON
arms, stillT4: OFFa35d82de8e776c90/207405units versus ON6085cd468e33987c/181657units.
The exact frozen-source replay is queued under
`build/runs/notrade-life-study-hinata96810100-replay-20261222-codex` to inspect
that line and resources. The last physical seed96810005/gi4 is still running in
all3arms. This interim check does not replace the strict full report or support
a final timing/default decision. No-trade remains OFF pending the USER's call.

### Changed Hinata line replay settled (13:21UTC)

Frozen original a7bb/f698 replay of96810100/gi99 reproduced all three original
per-game digests and pricedwork exactly, normal0,3/3games. Original PLAY setting
resolves tod5/b30 from value_play (not d5/b20). Trace record12/T4MAIN1 first
differs: OFF passes; both ON arms cast Preordain (bottom another Preordain, draw
Reality Spasm), then SpasmX4 untaps the sources. Later both lines cast Soulfire
Eruption and winT4; OFF finishes29life/opponent-7, bothON28life/opponent-5.
StrictON and life-relaxedON turn records are identical.

This is a changed chosen line/continuation, not an isolated inferior payment
repro. Disabling the life guard is not responsible for this particular
trajectory difference; the guard is local and cannot promise whole-game life
equality when bounded search selects another plan. No unbounded attribution run
has been performed and no slower win turn is present. Receipt/traces are in
`build/runs/notrade-life-study-hinata96810100-replay-20261222-codex`. Immediate
observer401 completed0; separate2hstatus402 retires. Full study remains active.
