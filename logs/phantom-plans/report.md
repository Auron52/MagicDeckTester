# PHANTOM plans: mechanism census and candidate folds (2026-12-28)

Status: **WIP.** The guarded Release binary is
`build/scratch/phantom/mtg.ph4`. Its paired oracle census and focused tests
passed; the fresh held-out A/B completed. The full smoke/regression gate below
predates the last soundness guards. Cantrips smoke gi29's depth-8 replay is
running, and the PHANTOM branch is outside the push queue pending validation.
The measurements and outstanding checks are described below.

## Rebased landing sweep (2026-12-29)

After rebasing onto the landed Odometer and Orchard commits, the Release build
passed. `regression.sh --both` completed 334 smoke and 548 regression jobs. The
pre-accept GT comparison found 11 changed smoke configurations and 20 changed
regression configurations; this expected drift produced exit 1. Scenario and
viewer checks passed. The strict reference protocol checked 1,163 references
with zero play drift and zero enum gaps, and both required beats passed.
`check_gt_logs.py` found all 1,948 GT cases consistent before acceptance.

The per-game audit found searched smoke: 2 slower, 3 faster, 57 same-score play
changes; searched regression: 4 slower, 6 faster, 172 same-score play changes.
At d0, smoke had 10 slower and 205 faster, regression 15 slower and 209 faster.
The d0 movement is concentrated in Beasts; its smoke average improved
5.5260→5.3270 and regression 5.5620→5.3630. Search changes are confined to
Beasts, Cyclone, Worldfire and one same-score Needle Drop game; d0 also has one
Cantrips T6→T7 reversal. The searched changed-game groups by deck are:

| tier | Beasts | Beasts 2HG | Cyclone | Cyclone 2HG | Worldfire | Worldfire 2HG | 1-drop Burn |
|---|---:|---:|---:|---:|---:|---:|---:|
| smoke | 18 | 4 | 17 | 3 | 16 | 4 | 0 |
| regression | 63 | 21 | 35 | 3 | 50 | 9 | 1 |

The six searched slower games are Cyclone smoke gi65, Worldfire smoke gi25,
Beasts regression gi27, Cyclone 2HG regression gi45, and Cyclone regression gi8
and gi15. Correct-seed paired d8/b0 flag-off/on replay (`landing-replay2.json`)
completed all 12 arms: every on arm recovers its old win turn. Four pairs have
identical off/on digest; Beasts gi27 and Cyclone smoke gi65 retain the turn with
different play digests. Original-setting flag-off single-game checks
(`landing-offplay2.json`) reproduce all six old win turns. A first replay
attempt used the pooled job's starting seed without advancing it to the selected
game index; it tested different physical games and is excluded from this verdict
(`landing-replay-wrongseed.out`).

The d0 Cantrips gi34 GT entry is T6, while this pool returned T7. This is a
preexisting batch-history defect, reproduced on both the landed Odometer binary
and this branch: the same 35-game job returns T7 when gi34 follows gi33 on one
worker, whereas gi34 alone returns T6. A 32-worker run can return either. A
temporary trace showed that the T7 line still has Lightning Bolt #29 in hand
when Brainstorm ranks its put backs, while the T6 line cast it first. The cause
is `AIEngine` construction setting the thread-local `g_searched_play` without
restoring its previous value. A temporary depth-1 response engine in a depth-0
game leaves the worker in searched-play mode; the cached depth-0 engine is reused
for the next game of that job. Forcing `MTG_CANTRIP_FIRST=1` makes isolated gi34
T7 with the batch digest; `MTG_NO_CANTRIP_FIRST=1` makes the 35-game job T6
with the committed GT digest. `MTG_MANA_CACHE=0` does not fix the variation.
The candidate now restores the prior searched-play value when a temporary
engine is destroyed and adds a focused nesting test. The full landing sweep
above predates this correction and must be rerun before GT acceptance. The
focused regression unit passed (7/7 assertions). With the fix, isolated gi34,
the one-thread 35-game job, and eight independent 32-worker repeats all return
T6 with digest `3487461d7da48509`, matching committed GT.

## Corrected-source held-out comparison (2026-12-29)

The Release binary after restoring nested searched-play scope is byte-identical
to `build/scratch/phantom/mtg.ph2`. The fresh comparison in
`build/scratch/phantom/ab/report2.txt` paired 12 decks × 200 games, seed
9810001, with all three PHANTOM folds off versus on. Ten deck averages were
unchanged; Cyclone improved 4.625→4.615 (-2 total turns) and Worldfire
4.245→4.220 (-5). Beasts had one faster and one slower game, leaving its
average 5.005. Total net was -7 turns across 2,400 games. On/off work units
were 0.9968, and wall milliseconds 0.9672 on the loaded host. Five games were
slower: Beasts gi139 and Worldfire gi49, gi57, gi141 and gi166. The corrected
source's oracle census and full landing sweep follow this comparison.

## Corrected-source oracle census (2026-12-29)

The fresh light pair on `mtg.ph2` used the same five decks, 40 games each and
seed 7310001. The off arm is `ph2-light-off`; the on arm is `ph3-light-on`.
`build/scratch/phantom/cmp3-light.txt` compares their flags. PHANTOM fell
5,425→4,166 (−1,259, 23.2%); ENUM-GAP stayed 45; ORACLE-GAP rose 42→49;
APPLY-DROP-ORDER rose 10→16. Decisions changed 2,024→2,008, with no new
flag class. The seven additional oracle gaps are Beasts gi33 T5; the extra
drop-order reports are Cyclone gi22/30 T4, partly offset by removals. In all
three cases the off/on board and hand differ before the reported plan. The
signature set is the same as the preceding census, and these are changed
decisions rather than identical-board regressions.

The heavy comparison was narrowed to Shadowborn Apostle, Dragonstorm and
Shades, 20 games each at the same seed (`ph3-heavy-{off,on}` and
`cmp3-heavy.txt`). Every class and the 496 decisions are identical: PHANTOM
218→218, ENUM-GAP 4→4 and APPLY-DROP-ORDER 18→18. Hinata was excluded for
runtime, not because it lacks a fold trigger: its list contains Irencrag Feat
and Gamble. The held-out Hinata off/on play digests are identical, but that is
not an oracle census. A full four-deck heavy off arm (`ph2-heavy-off`) was
stopped after four Hinata oracle games had each run for over half an hour; its
partial logs are retained. Hinata still needs a paired oracle check before a
complete heavy-corpus verdict.

The first corrected-source `regression.sh --both` attempt stopped before the
game batch: its `mtg-regression-test` gate found five observed-continuation
test failures and then crashed after a failed assertion. Those fixtures had
implicitly inherited `g_searched_play=true` from a temporary depth-1 engine
used during setup. Scoped restoration makes their subsequent scoring run with
the prior mode, while their real replay engine explicitly uses depth 1. The
affected fixtures now set searched-play mode for the entire scoring/replay
scope. The first focused rebuild cleared those five failures and exposed two
later cases that the crash had skipped; they received the same scope. The
second rebuild passed all 992 regression unit cases and 3,405,066 assertions
(`observed-fix2-build.log`, `observed-fix2-unit.log`). A new full sweep is
still required; no GT was accepted from the stopped attempt. The branch left
the push queue while the failed gate was fixed.

After the fix, the six searched slower games from the earlier sweep were
replayed again as 12 paired flag-off/on depth-8, budget-0 jobs using the
corrected `mtg.ph2` binary (`landing-replay3.out`). Every on arm recovered the
old win turn: Cyclone smoke gi65 T5, Worldfire smoke gi25 T4, Beasts regression
gi27 T4, Cyclone 2HG regression gi45 T3, and Cyclone regression gi8/gi15 T4.
Four paired digests match; Beasts gi27 and Cyclone smoke gi65 recover the turn
with different digests, as before. The fresh full sweep began at 04:31 UTC.

The five held-out slower games were also rerun at depth 8, budget 0 on the
corrected binary (`ab/replay3.out`): Beasts gi139 T5, Worldfire gi49 T4, gi57
T5 and gi141 T5 all recover their off-arm turns. Worldfire gi166 remains T4
against its off-arm T3. A fresh paired `MTG_NC_SEARCH=1` check for gi166 on
the corrected binary (`ab/gi166-nc3.out`) returned T5 in both arms, with the
same per-arm digest and work units as the earlier check: off 226,461, on
646,277. Thus the ordinary off-arm T3 advantage relies on revealed future
information. The paired run took much longer under the simultaneous full
regression load; the work units did not increase.

## Corrected-source full gate and changed-game audit (2026-12-29)

The second `bash test/regression.sh --both` finished all 334 smoke and 548
regression jobs (`build/scratch/phantom/landing3-both.log`). The expected GT
drift produced exit 1: 15 smoke and 24 regression configurations changed.
The 992-case regression unit target passed before the batch. All 860 scenarios
passed; the strict viewer check covered 1,163 references with zero play drift
and zero enum gaps; both required beats passed. `check_gt_logs.py` found all
1,948 committed GT cases consistent. No GT has been accepted yet.

The searched per-game audit has smoke 3 slower, 5 faster and 67 same-score
play changes; regression 4 slower, 10 faster and 204 same-score play changes.
Six slower games are the already replayed Beasts/Cyclone/Worldfire cases above.
The seventh is Cantrips smoke gi29 T5→T6. With all three PHANTOM folds off at
its original depth-5, 20 ms setting, the corrected binary still wins T6, so
that change comes from restoring searched-play scope. At depth 5, 80 ms and
320 ms it wins T5 (`can29-budget.out`), confirming budget churn. Its required
depth-8, budget-0 replay is running (`can29-d8.*`).

At depth 0 the audit has smoke 53 slower, 212 faster and 517 same-score play
changes; regression 54 slower, 219 faster and 480 same-score play changes.
Beasts improves 5.526→5.327 in smoke and 5.562→5.363 in regression. Cantrips
worsens 6.113→6.155 and 6.078→6.112; this is the removed cross-game
searched-play leak, not a PHANTOM-fold effect. Fold-off spot checks show
Beasts smoke gi49 T5 off/T6 on, gi29 T7 off/T5 on, and Cantrips gi27 T6 off
as in the corrected default. The searched same-score changes are confined to
the fold-affected Beasts, Cyclone, Worldfire and 1-drop Burn groups, plus
Cantrips from the scope fix; no unrelated deck changed. Their per-deck counts
and a few representative lines were inspected in the run audit.

The PHANTOM branch released its push-queue head at 05:58 UTC while the
Cantrips depth-8 replay continues. The waiting `phase-1-2-deck-analyzer`
session is now the queue head. Before PHANTOM lands, rejoin the queue, rebase
onto any intervening shared-branch landing, rebuild, and repeat the required
validation and per-game audit. The current GT remains unaccepted.

Post-census soundness review found that the ritual fold's start-board pool is not an upper bound when an untapper can
reuse a high-yield land, a scaled mana creature can grow after another cast, or a land's output scales with
creatures/devotion. The WIP source now declines the fold on those boards, including Wirewood Lodge, Voyaging Satyr,
Marwyn and Nykthos. Outside Desperate Rituals also decline it: their splice mana can exceed the ordinary cast net.
The follow-up review also found Bloom Tender/Faeburrow Elder's colour-domain output and Deathrite Shaman's
graveyard-land mana can grow after an earlier action; the fold now declines those board sources. `test_phantom_plans.cpp`
checks tapped Lotus Field + Voyaging Satyr and a Bloom Tender whose output grows after an inert cast. The incremental
builds passed (`build/scratch/phantom/test-build2.log`, `test-build3.log`, `engine-build2.log`, `domain-build.log`,
`domain2-build.log`), the focused cases passed (latest `domain2-unit.log`), and the changed storage-lands case passed
(90 assertions). A direct Deathrite-plus-cycle menu test was removed because the search records DigDraw in the
continuation, not in top-level plan actions; it did not exercise this fold. The census and play A/B above are for the
preceding source commit and must be rechecked if the guards change their decisions.

One further soundness pass removed Gamble's random-discard parameter from the
mana-inert whitelist. A Gamble can discard a graveyard shuffler, then a later
draw can reach a ritual that was not in the start library/hand scan. The fold
also declines when a graveyard shuffler is already on the battlefield or when
the subset or a possible drawn ritual sacrifices a creature (Culling the Weak
can sacrifice a shuffler cast earlier in the same plan). A surge-cost ritual
also declines because its printed cost is not a safe reachability threshold.
These guards are newer than the earlier measurements above; Hinata still needs
paired oracle coverage.
An untapped filter or ramp-filter source also declines the entire fold: its
conversion can turn one floating ritual mana into two units, so the flat
start-board pool is not an upper bound even for the amount test. The earlier
guard had skipped only the fold's colour test. A focused Cascade Bluffs case
checks this conservative decline.

The guarded `mtg.ph4` build passed ten focused PHANTOM cases (271 assertions)
and the storage-lands interaction case (90 assertions). The fresh paired oracle
light census (`ph4-light-{off,on}`, five decks × 40 games, seed 7310001) has
PHANTOM 5,425→4,393 (−1,032, 19.0%), ENUM-GAP 45→45 and ORACLE-GAP 42→49.
APPLY-DROP-ORDER is 10→17; no new class appeared. The seven extra oracle gaps
are all Beasts gi33, whose on-arm board and hand are absent from the off-arm
flags. The extra drop-order reports are Cyclone gi22 and gi30 on similarly
changed boards. The fold-off counts and decision totals exactly match the
previous corrected-source baseline. The three-deck heavy pair is unchanged in
both arms: 496 decisions, PHANTOM 218, ENUM-GAP 4 and APPLY-DROP-ORDER 18.
The paired reports are `cmp4-light.txt` and `cmp4-heavy.txt`.

The guarded held-out A/B (`ab/report4.txt`, 12 decks × 200 games, seed
9810001) has the same net seven-turn gain and work ratio 0.9968 as the prior
corrected source. The five slower games are unchanged: Beasts gi139 and
Worldfire gi49/57/141/166. The first four already recovered at depth 8,
budget 0; the fifth is the paired non-clairvoyant Worldfire exception above.
Only Cyclone's on-arm aggregate digest and work units differ from the prior
binary (11,529,369→11,530,981 units); its average stays 4.615 and it has no
slower game. The pooled wall ratio is 0.9783 with simultaneous host load and
is not a stable CPU estimate. A targeted paired Hinata oracle game (old-census
Irencrag Feat flag, seed 7310011 gi10) completed after this A/B. Both arms
have the same 10 decisions and classes: PHANTOM 12, CAPPED 6, UNMODELED 4,
MISS 0 and ORACLE-GAP 0 (`cmp4-hinata10.txt`). All 31 Irencrag-plan PHANTOM
flags in the old heavy corpus have Hinata already on the battlefield; her
cost reducer makes this ritual fold decline on those observed boards. This
targeted pair does not replace a full 20-game Hinata census.

## Baseline mechanism census

`python3 build/scratch/phantom/ana/mech.py` over `census1227/{light,heavy}-new-flags.jsonl` grouped the first dropped action in 7,107 PHANTOM flags. This is a first-drop classification, so a plan can also contain another mechanism.

| first-drop mechanism | flags | main examples |
|---|---:|---|
| ritual itself dropped | 1,869 | Seething Song on too few sources; Worldfire 842, Cyclone 771 |
| other action with ritual in plan | 1,196 | Brainstorm, Ponder or Curator after Song; Cyclone 881 |
| companion fee plus cast | 405 | Beasts: Kaheera |
| damaged-target requirement | 360 | 1-drop Burn: Needle Drop |
| land or permanent activation | 1,208 | Myriad Landscape 518, Scrying Sheets 357, Contested Cliffs 190 |
| continuation cast | 468 | Cyclone 365, Worldfire 51 |
| other cast or X spell | 1,569 | Curator 445; Genesis Wave 139; many unrelated mechanisms |
| graveyard activation pip | 32 | Grim Lavamancer |

The first four rows are the candidate's targeted set. The other rows require separate work after this branch's verdict; this change does not claim to remove all PHANTOM flags.

The corrected-source on-arm light census plus the narrowed heavy pair still
contain 668 first-drop land/permanent activations: Myriad Landscape 351
(Cyclone 326, Shades 25) and Contested Cliffs 317 (Beasts). Cyclone has 26
Myriad drops where the proposed plan also plays Myriad Landscape, but 300
occur with a different or no land drop. These are the next activation cluster
to diagnose at its admission site; the same-land observation alone does not
explain the larger group. The narrowed heavy pair excludes Snow, so this
count says nothing about the earlier Scrying Sheets flags.

In the corrected light on-arm flags, 319 Myriad rows and 317 Contested Cliffs
rows each come from ten distinct board-and-hand states. Three of the ten Cliffs
states have Cavern of Souls on the board, whose creature-only coloured mana
cannot pay the fight activation. This may explain those rows; the other
decisions still need an admission-site trace before a fold.

## Admission sites and candidate

- `SubsetRitualPhantom` in `TurnSolver.cpp`, called at both the greedy solve and plan enumeration subset gates, declines only when a ritual cannot be funded from an optimistic supply bound, or its fixed-colour float cannot pay the plan's other coloured pips. It includes possible library/hand funders after a draw; unfamiliar effects decline the fold through `ritual_fold_inert` in `CardDatabase.cpp`. Flag: `MTG_RITUAL_PHANTOM_FOLD`, default on in the candidate.
- `SubsetDamageGatePhantom` at those same two gates rejects an all-Needle-Drop subset when no target has taken damage and neither the board nor a cast in the subset can deal it first. Flag: `MTG_DAMAGE_GATE_PHANTOM_FOLD`, default on in the candidate.
- `CollectActions` admits Kaheera's compound fee and cast. Its previous lower bound counted the fee and generic cast cost but omitted printed coloured pips. `MTG_COMPANION_PIP_BOUND` adds them only when no exceptional way to pay or reduce them is present.

All three are subset admission changes; they do not add payer branches or cast orders. The `MTG_UNPRUNED` audit arm and human play retain the full menu.

## Verification status

The guarded-source focused units, paired oracle census, held-out A/B and
targeted Hinata pair completed. Its regression unit target also passed all 992
cases and 3,405,066 assertions (`guarded-regunit-run.log`). The earlier
corrected source passed its full game gate and all but one required depth-8
replay; Cantrips smoke gi29 is still running. The guarded-source queue-head
gate and audit are now complete below. GT acceptance and the primary
reference check remain before landing.

### Guarded-source queue-head gate (2026-12-29, 08:03–09:24 UTC)

`build/scratch/phantom/landing4-both.log` ran the guarded-source `mtg.ph4`
(`1d37e0e50`) through the full combined smoke and regression gate: all
334 smoke and 548 regression jobs completed. The regression unit target,
860 scenarios, 1,163 strict viewer references (zero play drift or enum
gap), and both required-beat games passed. Expected GT drift made the
command exit 1: 15 smoke and 24 regression configurations changed;
`landing4-gtcheck.log` reports all 1,948 committed GT cases consistent.
No source or GT was changed during this gate.

The guarded-source audit found the same **seven** slower searched games
as the corrected-source run: smoke 3 slower / 5 faster / 65 same-score
play changes, regression 4 slower / 10 faster / 202 same-score play
changes. Depth-0 has smoke 53 slower / 212 faster and regression 54
slower / 219 faster. The seven slower game keys are Cantrips smoke gi29,
Cyclone smoke gi65, Worldfire smoke gi25, Beasts regression gi27,
and Cyclone regression 2HG gi45 plus standard gi8 and gi15.

The other six were rerun as 12 exact-seed paired jobs on **this guarded
binary** at depth 8, budget 0 (`landing-replay4.out`, manifest
`landing-replay2.json`). Every on-arm reaches the off-arm win turn:
Beasts 4/4; Cyclone smoke 5/5, 2HG 3/3, standard 4/4 and 4/4;
Worldfire 4/4. Cantrips smoke gi29's independent exact depth-8 replay
remains in flight. Accepting GT and landing still wait on that result,
the final audit decision, and the primary reference check.

## Candidate census result (2026-12-28, 21:59 UTC)

`build/scratch/phantom/census.sh` completed all four arms and wrote `cmp-light.txt` / `cmp-heavy.txt`. The oracle
reports return rc 1 when they find misses; all four produced complete reports and the comparison succeeded.

| class | light off | light on | heavy off | heavy on |
|---|---:|---:|---:|---:|
| PHANTOM | 5,409 | 4,138 | 284 | 284 |
| ORACLE-GAP | 42 | 49 | 0 | 0 |
| ENUM-GAP | 56 | 56 | 4 | 4 |
| APPLY-DROP-ORDER | 10 | 16 | 18 | 18 |

Light PHANTOM falls by 1,271 (23.5%): Worldfire 1,110→506, Cyclone 3,025→2,430, 1-drop Burn 392→343, and
Beasts 643→620. The heavy tier's PHANTOM count does not move. Light decisions move 2,024→2,008, and the play
digests for Beasts and Cyclone change, so the raw oracle-gap increase cannot be read as seven new defects on
identical decision states. The seven additional Beasts reports are one T5 plan in gi33 (Packleader, Wild Growth,
Kaheera); its engine outcome casts the first two and drops Kaheera. The paired off-arm gi33 board already has
Kaheera on the battlefield, while the on-arm board has Herald of Ilharg instead, so these are not the same
decision. Cyclone contributes eight additional
APPLY-DROP-ORDER reports (gi22 and gi30 newly appear, gi12 disappears), offset by two fewer Beasts reports. In
both gi22 and gi30, the off/on T4 boards and hands differ before the reported plan. These are changed census
decisions, not an identical-board regression claim. The pooled A/B (`ab/run_ab.sh`, 12 decks ×
200 games × two arms)
acquired the big-run lock at 21:59 UTC.

## Held-out play A/B (2026-12-28, 22:15 UTC)

`build/scratch/phantom/ab/report.txt` pairs 2,400 games, seed 9810001, at each deck's play settings. All 12 decks
meet the net <= 0 turn bar: Cyclone -2 turns, Worldfire -5, Beasts 0, all other decks 0. Total net -7 turns;
work units on/off 0.9969 and wall-milliseconds ratio 1.0100 (loaded host, not a speed verdict). Five games are
slower: Beasts gi139 and Worldfire gi49, gi57, gi141, gi166.

At depth 8 with budget 0, the first four recover their off-arm turns exactly (Beasts 5, Worldfire 4/5/5).
Worldfire gi166 is **not recovered**: off T3, on T4, and on at d8/b0 still T4. The off arm at d8/b0 remains T3.
Paired `MTG_NC_SEARCH=1` checks completed at d8/b0. The off arm loses its apparent T3 win and reaches T5
(`digest=9de2464660d2f7ea`); the on arm also reaches T5 (`digest=739baca9adf77e3b`). Thus the off-arm T3
advantage depends on revealed future information, and the changed admission does not worsen the turn when future
information is hidden. The play lines differ, so this is a turn-level clairvoyance exception rather than
byte-identical play. The other four slower games recover their off-arm turns at d8/b0. Source evidence:
`build/scratch/phantom/ab/gi166-{off,on}-nc.{out,err}` and the paired replay report.
