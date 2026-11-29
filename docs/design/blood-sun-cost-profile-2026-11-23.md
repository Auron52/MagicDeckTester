# Blood Sun: search cost and first-turn reference audit (2026-11-23)

## Reproduction and measurement

Checkout `bloodsun-analysis` at `38c911b75`, optimized Release binary, default heuristic flags.
The single-game cost samples used `decks/Blood Sun/Blood Sun.cod`, its profile, depth 5,
budget 20 ms, one thread, and the seeds/indices below. **Correction (2026-11-23): these four
samples used the default 20-life single-head setup.** The command passed `--starting-life 30
--opponent-heads 2`, but this CLI ignored both switches (warnings in `err.txt`; the census
boards show `opp=20`). The directory's `2hg` name is therefore misleading. Reproduce a
two-head game with `MTG_START_LIFE=30 MTG_OPPONENT_HEADS=2` in the environment.
Diagnostics: `MTG_TURN_CENSUS`, `MTG_BF_CENSUS=1`, `MTG_NODE_KIND_ATTRIB=1`,
`MTG_LA_HIST=1`, and `MTG_PAY_REFINE_STATS=1`. The one-thread setting isolates a single
game's counters and is not the intended batch setting. Raw `census.tsv`, `err.txt`, and
`out.txt` are in `build/scratch/bloodsun/cost_profile/ship_2hg_gi{0,7,16,26}/`.

**Use deterministic work counts to compare variants.** An identical seed 2009/index 7
replay while a 12-job build contended for CPUs took 106.9 s instead of 55.7 s, but its
4,138,905 units, 936,071 scored candidates, 239,189 constructed plans, and 1,924,543
candidate-list entries were identical. The instrumented per-node times below locate
hot paths within a run; they are not a stable speed ratio between runs.

| Seed / index | Outcome | Work units | Scored candidates | Constructed plans | Revelation packages emitted | Candidate-list entries | List calls / widest | After-win entries skipped |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 2002 / 0 | T3 | 276,483 | 57,508 | 86,566 | 200,797 | 116,676 | 5,941 / 1,598 | 15,042 |
| 2009 / 7 | T5 | 4,138,905 | 936,071 | 239,189 | 63,766 | 1,924,543 | 73,715 / 316 | 1,546 |
| 2018 / 16 | T5 | 1,263,287 | 375,351 | 476,834 | 1,281,599 | 22,406,569 | 11,591 / 35,103 | 21,869,276 |
| 2028 / 26 | T5 | 3,818,584 | 1,065,351 | 797,520 | 1,276,066 | 1,640,630 | 63,281 / 443 | 37,365 |

These are four different games, not paired A/B arms. `candidate-list entries` counts
every candidate in nested lists, including ones never scored. `after-win entries
skipped` counts entries a later stop declined after a same-round win; the lists had
already been built. Candidate shapes overlap: one plan can carry both a cast and a
breakpoint variant.

## Two distinct heavy regimes

The current 30-game two-head baseline is strongly skewed: five game indices
(7, 26, 16, 4, and 2) consume 77.7% of its 19.94 million deterministic work
units. Across the 100-game tuning and held-out sets, the five heaviest games
consume 30.5% and 37.2% respectively. This makes exact savings on the heavy
tails more valuable than a small uniform per-node improvement. Source:
`build/scratch/bloodsun/prune_counterexamples/glog_root_sun_full/*.units`.

A separate five-game, single-thread Release probe at seed 1001 used the shipped
searched settings (Blood Sun d5/b20, Hinata profile d5/b30). Process user CPU
was 382.67 s for Blood Sun and 13.73 s for Hinata, or 27.9× on this small seed
set. The Blood Sun average score was 5.8 turns; Hinata's was 5.6. This is a
directional sample, **not** the suite's worst-searched-case cost gate, and is
especially sensitive to Blood Sun's heavy-tail seeds. CPU time excludes time
the processes were descheduled by the concurrent Release build. Commands and
output: `build/scratch/bloodsun/cost_gate_probe/`.

After the guarded bottoming policy, the same five seed-1001 Blood Sun games
used 238.01 user CPU seconds while the same-run Hinata control used 13.80,
or 17.2×. Blood Sun's average win score moved from 5.8 to 6.0. This sample
is still directional, not the official suite gate, and the score movement
requires per-game attribution before it can count as a quality-safe cost
gain. Paired full-bottoming, budget-15, and guarded per-game replays were
recorded under `build/scratch/bloodsun/cost_gate_probe_guard/`.
The moved game is index 3/seed 1004: budget 15 wins T6, the guard wins T7.
Correctly seeded blind full, budget-15, and guard singleton replays are all
unwon by T8; the budget-15 and guard arms also have the **same play digest**.
The normal T6→T7 move is a seeded-information artifact under this protocol.
Direct game traces show the same five-card keep on mulligan attempt 2. Both
bottom Lotus Field first; budget 15 then bottoms Diabolic Revelation and keeps
Overgrown Tomb, while the guard bottoms Overgrown Tomb and keeps Revelation.
On the actual seeded draw order, the extra early land enables the T6 win;
without that foreknowledge the paired blind arms take the same line and do
not win by T8. The five-game result is a cost direction only, and the
17.2× ratio remains far above the suite's 3× threshold.

Seed 2009/index 7 spends its work scoring and simulating: 936,071 candidates, 1.94
million payment calls, and 4.14 million units. Its list width is moderate (mean 26.1,
maximum 316). Seed 2028/index 26 is similar: 1.07 million scored candidates and 3.82
million units. Faster package generation alone will not remove their scoring cost.

Seed 2018/index 16 spends heavily *building* lists: 22.4 million entries, 98.46% in
lists wider than 512, but only 375,351 scored candidates. About 21.9 million entries
were already irrelevant after a same-round win. A win witness before the full list is
materialized is the main opportunity in this regime. Seed 2002/index 0 has just 16
lists wider than 512, yet those lists hold 14.64% of its candidate mass.

The list census finds literal repetition, not just two different copies of a card:

| Index | Raw entries | Distinct exact plans | Exact repeats | Repeats excluding breakpoint variants |
| --- | ---: | ---: | ---: | ---: |
| 0 | 116,676 | 94,287 | 19.2% | 3.0% |
| 7 | 1,924,543 | 1,407,092 | 26.9% | 4.4% |
| 16 | 22,406,569 | 14,761,318 | 34.1% | 34.0% |
| 26 | 1,640,630 | 1,279,016 | 22.0% | 1.5% |

The raw equality diagnostic does not establish a safe dedup. The engine's
existing `MTG_CAND_DEDUP` notes that even a widened plan signature had a 32%
false-duplicate rate: plans with the same apparent actions can reach different
states. Any pre-materialization fold needs a stronger proof of state equivalence.

The most expensive *single* decision in each sampled game was also in a bottoming
trial, which makes the trial multiplier concrete:

| Index | Decision | Work units | Scored candidates | Constructed plans |
| --- | --- | ---: | ---: | ---: |
| 0 | Trial T3, main decision | 34,798 | 12,765 | 17,575 |
| 7 | Trial T2, breakpoint resolve | 384,901 | 243,409 | 39,977 |
| 16 | Trial T2, main decision | 269,588 | 124,476 | 153,638 |
| 26 | Trial T3, main decision | 335,490 | 75,140 | 38,652 |

## Per-node cost

`MTG_NODE_KIND_ATTRIB` partitions scored nodes and deterministic work units by the
choice that made each node distinct. It splits the real game from the trial games
used to choose mulligan bottoms. In these samples, the trials account for 89.2%,
95.8%, 94.9%, and 98.1% of work units (indices 0, 7, 16, 26 respectively). That
amplifies any play-search cost inside bottom selection; it is not all spent on the
actual kept game's turns.

| Node kind, bottoming trials | Index 7 nodes | Index 7 units/node | Index 16 nodes | Index 16 units/node |
| --- | ---: | ---: | ---: | ---: |
| Ordinary casts, lands, pass | 604,375 | 3.1 | 303,303 | 1.5 |
| Breakpoint continuation variant | 335,948 | 3.6 | 74,778 | 2.9 |
| Revelation package cast | 3,966 | 2.0 | 118,370 | 2.1 |
| Extra-turn cast without package | 56,810 | 14.5 | 2,842 | 34.2 |
| Named tutor cast without package | 1,440 | 2.8 | 3,626 | 9.6 |

An extra-turn node is 4–23 times the ordinary node's *charged* work in these
samples. Index 16's Revelation package nodes occupy 20.8% of charged units but
52.4% of instrumented thread time in the trials, consistent with substantial
unpriced list-generation work. In index 7 the main unit shares are ordinary nodes
47.9%, breakpoint variants 30.6%, and extra-turn casts 20.8%.

The cards appearing in candidate entries also differ by regime. Index 7 has
Exploration in 439,695 entries, Time Warp in 161,120, and Burgeoning in 138,490.
Index 16 has Ulamog in 21.8 million entries, Emrakul in 15.8 million, Revelation
in 7.12 million, and Time Warp in 6.82 million. These counts overlap across plans;
they identify the combinations that make the lists wide, not each card's isolated
cost.

## Every saved reference at the first main phase of its winning turn

All 12 saved Blood Sun references replay to the recorded win turn. The exact human
choice prefix was replayed to the **first pre-combat main-phase decision of the
winning turn, before any extra turn**, then the default autonomous depth-5/20-ms
search took over. Raw commands, boards, and outcomes:
`build/scratch/bloodsun/ref_firstturn/result.json`.

| Reference seeds | Human win | Search from first winning-turn frame |
| --- | ---: | ---: |
| 1 | T4 | **T5** |
| 2 | T5 | T5 |
| 3 | T4 | T4 |
| 4 | T5 | T5 |
| 5 | T3 | T3 |
| 6 | T5 | T5 (reference protocol repaired one old choice) |
| 7 | T3 | **T4** |
| 8 | T7 | T7 |
| 9 | T4 | T4 |
| 10 | T4 | T4 |
| 11 | T4 | T4 |
| 12 | T4 | T4 |

Both misses win on the recorded turn at depth 5 with an unlimited budget. That
proves a same-turn line remains somewhere in the searched package waves, but not
that it is a blind-safe line or the human's exact package. Seed 1's unlimited
search drew a Time Warp after the first Warp, so its result may use future draw
knowledge. Seed 7's saved X=5 package takes Revelation, Exploration, two Lotuses,
and Time Warp at life 17; the old high-life Exploration target restriction
excluded that *exact* package, even though unlimited search found a different T3
line.

The default-on `MTG_BLOODSUN_REV_PRIORITY` recognises two visible-board bridges:
held Emrakul with Fastbond/Lotus/Time Warp and the Revelation/Exploration/two-Lotus/
Time Warp continuation. It admits the latter through a narrow Revelation-only
Exploration exception, places both in package wave 0, and skips their ordinary-wave
copies. The ordinary search still checks castability, payment, and the whole line.
The rule applies only to the current played decision turn; it leaves future-turn
lookahead and mulligan-bottom trial games on their prior package order. Early
versions changed bottoming choices and lost a Lotus or Emrakul in two games.

`test/bloodsun_reference_firstturn.py` replays every saved reference to the first
main phase of its recorded winning turn and hands off to autonomous depth-5/
20-ms search. With the new arm enabled by default, **12/12 match**, including seed 1 at T4
and seed 7 at T3. The seed-1 package is Fastbond, Lotus Field and Time Warp,
with Emrakul held and payable on the extra turn; the seed-7 package contains
Revelation, Exploration, two Lotuses and Time Warp. This checks the regular
winning turn, before any of that round's extra turns.

Paired single-head goldfish runs (same seeds and indices in both arms, d5/b20,
maximum turn 8) checked 100 tuning games and 100 held-out games. The earlier
unscoped arm had two later wins and a lost cutoff win; restricting it to the
current played turn removed those regressions. Results for the final scoped arm:

| Set | Old mean turn score | New mean turn score | Earlier / later | Wins old / new | Old / new deterministic units |
| --- | ---: | ---: | ---: | ---: | ---: |
| Tuning, seed 910000 | 5.3700 | 5.3400 | 3 / 0 | 94 / 94 | 46,012,321 / 45,899,096 |
| Held-out, seed 920000 | 5.3300 | 5.3100 | 2 / 0 | 93 / 93 | 67,911,388 / 67,808,091 |

The complete per-game baseline `.wins` and `.units` files are under
`build/scratch/bloodsun/ref_firstturn/priority_ab/{train100_real,heldout100_real}/glog/`;
the final-arm rows are under `priority_ab/final_200/glog/`.
The 0.25% and 0.15% unit reductions are small; the quality result and 12/12
first-turn coverage motivate the default-on arm. Wall-clock seconds are not used
for the decision because the machine was contended.

A separate 30-game, 30-life/two-head sample (seed 2002) found one slower win in
the first version: index 29 was T6 without the arm and T7 with it. The hands and
boards matched through turn 5. On turn 6, the priority X=5 package fetched a
second Revelation and Exploration even though Grim Tutor was already held; the
old X=4 package fetched Time Warp and larger lands and won that round. The
provider now withholds the five-card bridge priority when Grim Tutor is held.
The repeated 30-game sample had **0 earlier / 0 later**, 27 wins in both arms,
and 20,160,610 versus 20,157,446 deterministic units. Index 29 returned to
the old T6 line with an identical play digest. The sample is a targeted check,
not a broad estimate of two-head quality.

## Next optimization checks

### Wide-package red-flag audit (true two-head replay)

The corrected seed 2018/index 16 replay used `MTG_START_LIFE=30` and
`MTG_OPPONENT_HEADS=2`, depth 5/budget 20 ms. It won on T7. The first wide-list
probe recorded a T7 speculative continuation with Blood Sun and Fastbond on
board, an affordable Revelation X=12, 10,075 Revelation plans in a 10,644-plan
list, and the opponent at 30 life. That is a useful go-off candidate, but X
alone is not a win proof: the plan list itself contained no Time Warp cast, and
the search still has to establish the fetched-card continuation. A later T8
X=12 state had **zero Time Warps left in the library**. Thus the red flag needs
to include package inventory, held pieces, colours, land drops, and life; a
bare `X>=6` assertion would flag exhausted chains as missed wins. Raw probes:
`build/scratch/bloodsun/wide_redflag/gi16_true2hg.{out,err}` and
`gi16_xdiag.{out,err}` in the primary checkout's build directory.
The T7 X=12 event was a depth-1 hypothetical rollout (`rollout=2`), not the
played decision. The first-turn package priority is intentionally inactive
there because applying it inside bottoming trials changed earlier setup
choices. Also, the list records Revelation casts before their fetched-card
continuations, so its zero Time Warp *plans* do not prove that a Time Warp
cannot be cast after Revelation. A useful wide-package red flag must check a
real continuation, not just the first candidate list.

A focused `test_bloodsun_perf.cpp` fixture now makes the conditional X=6
red flag executable: with Blood Sun active, Revelation payable for X=6 from
11 black-producing lands, an open land drop, and the Revelation/Fastbond/two-
Lotus/Time Warp/Emrakul library bridge, the normal depth-5/budget-20 search
finds a win from the **first** main phase against 15 life. On the same board
after the land drop is used, it does not report a win that turn. The test
checks the actual searched continuation, not merely that a package is listed.
It establishes one resource-complete X=6 case; it does not turn every X=6
state, or a two-head 30-life state, into an unconditional win proof.

The provider now has a narrow same-turn wave-zero bridge for Fastbond already
on the battlefield and a max-X setup package assembled from missing roles.
The setup priority is Blood Sun, replacement Revelation, playable 3/4-mana
lands, Fastbond or Exploration, Time Warp, then other combo pieces. Time Warp
can buy another setup turn before the full combo is assembled. A big land in
hand uses a land-drop slot, so the package promotes Fastbond and Time Warp
ahead of surplus lands when those slots are already filled. This is an
ordering change; a package
still goes through the normal cap and group validation. The proposed X and
package *prunes* require quality comparison before adoption.

The first role-based setup ordering passed all 12 first-turn references. In
paired play versus the preceding priority arm, it moved two of 100 tuning
games earlier with none later, moved one of 30 two-head games earlier with none
later, but moved held-out seed 920020/index 20 from T4 to T5. Its T4 X=4
priority package fetched Revelation, Fastbond, and two Scorched Ruins. The old
T4 package fetched three Scorched Ruins and Time Warp and won through an extra
turn; Lotus Vale was already in hand, two Explorations supplied land drops,
and held Dimir Machinations could recover Revelation. A visible-resource guard
now withholds generic next-turn setup priority in that case. The targeted
replay is back to T4 and the 12 references still match; the full paired rerun
is recorded separately in `build/scratch/bloodsun/role_package_guard_ab/`.

The guarded package won the same turn in all 12 saved first-turn references.
Against the prior priority arm, the paired 100-game tuning set had two earlier
wins and no later wins (45,899,096 to 45,864,514 work units); the 100-game
held-out set had no changed win turns (67,808,091 to 67,792,088 units); and the
30-game two-head set had one earlier win and no later wins (20,109,516 to
20,091,630 units). These comparisons use work units because concurrent jobs
make wall-clock times unreliable.

An experimental refusal of wide packages with more than four 3/4-mana lands,
Blood Sun active, and at least nine board mana cut 2,067,989 work units
(4.5%) in the 100-game tuning set, but caused six later wins, including one
from T6 to T8. In the 100-game held-out set it caused seven later wins,
including a lost game and T4 to T7; in the 30-game two-head set it caused two
later wins, including T6 to T8. The cut is rejected; it removed useful extra
mana and package choices before a win was proved. Full paired output is under
`build/scratch/bloodsun/wide_land_cap_ab/`.
In tuning index 34, the restriction changed the T1 setup choice (City of
Brass/Exploration instead of Blooming Marsh), and the winning T6 Revelation
chain was never reached. This is a search-wide policy effect, not merely a
late-turn package substitution.

Moving Time Warp ahead of surplus lands in the max-X setup package kept all
12 saved first-turn wins. In paired play versus the guarded ordering, all 230
win turns were unchanged: 100 tuning, 100 held-out, and 30 true two-head games.
Work units changed from 45,864,514 to 45,988,405, 67,792,088 to 67,803,583,
and 20,091,630 to 20,130,893 respectively. The combined increase is 0.13%;
the ranking expresses the extra-turn setup priority without a measured quality
regression in these samples. Raw results are under
`build/scratch/bloodsun/warp_fifth_ab/`.

An experimental ordinary-X selector kept max X and values that reserve the
mana for a missing green land-drop enabler, Blood Sun, Time Warp, or Emrakul;
the priority go-off packages remained independently available. All 12 saved
first-turn handoffs still matched. In the paired tuning set it saved 11.8% of
work units but produced five earlier and four later wins. In the held-out set
it saved 20.7% but produced six earlier and five later wins; one moved T6 to
T8. In true two-head play it had three earlier and four later wins, and used
slightly *more* work units. This broad prune is rejected as a default. Raw
results are under `build/scratch/bloodsun/x_reserve_prune_ab/`.

Restricting that selector to the current played decision turn also kept the
12 references, but did not meet the quality gate: no earlier wins and one
later win in each paired set (tuning index 86 T3→T4, held-out index 42 T5→T6,
two-head index 29 T6→T7). It saved only 21,725, 34,012, and 1,992 work units
in the respective sets, about 0.04% combined. The experimental selector and
hook were removed. Raw results are under
`build/scratch/bloodsun/x_reserve_scoped_ab/`.

## Revised Revelation X prune and blind counterexamples

The first renewed selector admitted the largest *fillable* X, X values that
reserve the cost of a playable continuation (Fastbond/Exploration, Blood Sun,
Time Warp, or held Emrakul), and the X=2, X=5, and X=6 bridge cases. Explicit
priority packages remain independent of the ordinary X wave. On 100 tuning,
100 held-out, and 30 two-head paired games it saved 9.4%, 13.2%, and 6.2% of
work units. It also delayed several normal-search wins. Blind replay with
`MTG_SEARCH_BLIND_UNKNOWN=1 MTG_SEARCH_BLIND_SALT=1` identified two genuine
losses: tuning index 52 lost its T6 win and two-head index 9 moved T4→T5.
Their first divergences were earlier setup decisions (T1 and T2), before the
Revelation turn; pruning hypothetical future X values had changed the setup
evaluation. The other delayed normal wins in that comparison were not delayed
under the paired blind replay and are treated as clairvoyance artifacts.

Keeping full X on later ordinary turns when the decision root lacked Blood Sun
recovers both blind wins: tuning index 52 is T6 with its original blind play
digest, and two-head index 9 is T4. With Blood Sun already active at the root,
the X filter still applies to later searched turns. A 230-game paired normal
run against the X=3 priority-package control gave:

| Set | Control units | Revised units | Change | Earlier / later normal wins |
| --- | ---: | ---: | ---: | ---: |
| Tuning 100 | 45,988,405 | 44,844,573 | −2.49% | 2 / 1 |
| Held-out 100 | 67,808,674 | 67,084,727 | −1.07% | 2 / 0 |
| Two-head 30 | 20,130,422 | 19,938,476 | −0.95% | 0 / 0 |

The sole later normal result is tuning index 52, T5→T6; both blind arms win
on T6, so this is the clairvoyant case. All 12 saved references still match
from the first main phase of their winning turn. Raw logs and reference result
are under `build/scratch/bloodsun/prune_counterexamples/` (`glog_priority_x3_full`,
`glog_root_sun_full`, `glog_root_sun_focus_blind`, `ref_root_sun.json`). The
refined selector is default on with `MTG_BLOODSUN_REFINED_X=0` or
`MTG_LEGACY_BLOODSUN_FULL_X=1` as a full-X control. It is a modest cost reduction;
it does not meet the overall Blood Sun performance target.
The selector acts only inside a finite budgeted search decision and only while
the Blood Sun user prune is enabled. Standalone enumeration and unlimited
search keep every X, as required by the Revelation completeness tests.

1. Try a pre-list same-round win witness on index 16. It can save the 21.9 million
   entries built after a win was already available, without narrowing choices in
   states where no win is proved.
2. Investigate the exact-repeat signatures in index 16 and the breakpoint twins in
   indices 0, 7, and 26. Fold only identities whose applied states and continuations
   match; compare `candidate-list entries`, scored candidates, and work units.
3. Keep separate quality/cost gates for bottoming trials and actual play. Index 7
   and index 16 have different bottlenecks, so a change that helps one can worsen
   the other.

## Mulligan bucket decision

Keep Lotus Vale and Lotus Field in separate buckets. Their card definitions
make different early turns possible: Vale replaces entry by sacrificing two
*untapped* lands and can tap immediately; Field enters tapped and sacrifices
two lands after entry. Before Blood Sun, those differences can decide whether
the combo turn has red mana or enough mana to cast the next tutor. Merge
Blooming Marsh and Overgrown Tomb for the proposed keep table: both supply
black or green, while Tomb's two-life untap option and Marsh's late tapped
entry are usually small keep-policy differences in this deck. This is a
deliberate approximation, not an exact card equivalence.
The existing profile also scores the first Marsh and Tomb almost equally
(0.268 and 0.240), while its first Vale and Field scores are farther apart
(-0.179 and -0.080). These scores are supporting evidence, not a substitute
for the entry-rule distinction or the later bucket validation.

The proposed rule is recorded in `decks/Blood Sun/Blood Sun.buckets.json`.
Its full discovery validation and profile generation remain behind the suite
cost gate. A one-probe diagnostic cannot validate it: the single-linkage
signatures are almost all identical at that resolution and chain the two
Lotuses despite their different entry rules.

## Bottoming-cost pilot

The existing two-stage bottom evaluator was tried on 30 tuning, 30 held-out,
and 30 true two-head games, paired against the current default by seed and
counted in deterministic work units. Depth 3, budget 10, top K 1 saved 11.9%,
26.8%, and 14.7% respectively. Tuning and two-head win turns were unchanged;
the held-out set had one earlier T6→T5 and one later T5→T6. The later case
(index 12) still needs a correctly seeded blind replay.
This pilot justified a larger A/B; it does not establish an overall cost-gate
pass.

The 230-game expansion completed: tuning 100 saved 6.1% of units (two earlier,
one later normal-search win); held-out 100 saved 15.8% (two earlier, two later);
two-head 30 saved 14.7% (no win-turn changes). The three delayed normal games
are tuning index 62 T7→T8 and held-out indices 12 T5→T6 and 35 T3→T4.
An initial singleton blind manifest accidentally reused the batch base seed
instead of adding the selected game index; its apparent matches are invalid.
The corrected replay set `seed = batch_seed + game_index` and found genuine
blind losses for depth 3/budget 10/top K 1: held-out index 2 T3→T4, held-out
index 12 T6→unwon by turn 8, and two-head index 6 T6→T7. Normal-search win
turns hid two of these. This setting is rejected despite its savings.
Raw results are in `glog_bottom_d3b10k1_230` and
`glog_bottom_later_blind_fixed_*` beside the 90-game pilots.

Depth 2, budget 5, with no full-depth refinement saved 54–61% of units but
delayed or lost seven wins within the eight-turn horizon across these 90 games.
It is rejected for play. Depth 3/budget 10 with top K 2 saved only 1–22% by
set and had the same held-out normal-search divergence as top K 1. A
correctly seeded blind replay found the same three genuine losses at top K 2.
Depth 2/budget 5/top K 1 saved 33–54% by set but likewise lost those three
correctly seeded blind cases. The cheaper bottom-evaluation family is
rejected for Blood Sun at these settings. Raw `.wins` and `.units` files are in
`build/scratch/bloodsun/prune_counterexamples/glog_bottom_*_90`.

The correctly seeded two-head index 6 trace identifies the actual bottoming
divergence. Both arms reject the same first two mulligans, then see Copperline
Gorge, Fastbond, Scorched Ruins, Graven Cairns, Exploration, Revelation, and a
second Copperline Gorge. Full depth bottoms Scorched Ruins and Fastbond, keeps
both Gorges, and wins on T6. Depth 3/budget 10 bottoms both Gorges, keeps the
Fastbond/Ruins pair, and wins on T7. The blind bottomer averages each single-card
removal over reshuffled futures; its code explicitly excludes the top-K refine.
Increasing `MTG_BOTTOM_EVAL_TOPK` therefore cannot repair this particular pick.
Direct traces: `log_bottom_2hg6_blind_control` and
`log_bottom_2hg6_blind_d3b10k1` under `prune_counterexamples/`.

An experimental profile raised the forced keep floor from four to five cards.
The completed tuning arm (30 games) had no earlier wins and two later/lost
outcomes: index 5 T4→T5 and index 22 T5→unwon by T8. Its deterministic units
rose 7.8%; the 27 completed held-out and 26 completed two-head arm games had
unchanged win turns and work units. The pooled A/B was stopped once this
settled the direction; it is not a 180-game result. Both harmful five-card
keeps had **six lands and one spell** before bottoming. The current profile's
`max_lands: 5` correctly rejected them; the new forced floor bypassed that
check. At index 22 the rejected hand had Exploration plus six lands and no
Blood Sun or tutor; the next mulligan found Blood Sun, Grim Tutor, and useful
coloured lands. At index 5 the rejected hand had Dimir Machinations plus six
lands; the next hand had Fastbond and Burgeoning. A five-card force-keep that
still honors the max-land rule would make the same decision in these cases and
offers no demonstrated cost saving. The shipped floor remains four. Raw partial
results and traces: `build/scratch/bloodsun/stop_at5_pilot/`.

## One-Emrakul package-cap pilot

An experimental `MTG_BLOODSUN_EMRAKUL_FETCH_ONE=1` limited a Revelation
package to one Emrakul. All 12 saved first-winning-turn handoffs still
matched. In 30 tuning, 30 held-out, and 30 two-head paired normal games, work
units changed by +3.5%, -21.3%, and +0.9%. Tuning had three earlier and one
later win; held-out had one later win; two-head win turns were unchanged. The
mixed cost is too small for the admission target. The two later cases need
correctly seeded blind replay before deciding whether any narrowed form is
safe. Both blind replays matched their controls exactly. A narrower arm that
caps only while Blood Sun was active at the decision root kept every win turn
in the 90-game pilot, but saved only 0.3% of tuning work and 0.2% of held-out
work while adding 0.4% of two-head work. The arm and its flag were removed:
it cannot materially help the admission cost. Raw pilot logs:
`glog_emrakul_fetch_one_90`, `glog_emrakul_fetch_one_root_sun_90`, and
`glog_emrakul_later_blind_*`.

## Exact Revelation group-check fast path

Blood Sun's Revelation packages can have one capped class group (the two red
sources). The old group check allocated a fresh count vector for each multiset
visited by the rank-lex package walk. A one-group path now counts directly in
an integer; the existing vector path remains for providers with several groups.
This preserves the accepted multiset set and order. The Release unit suite and
all 12 first-turn reference handoffs passed. No speedup is claimed without a
paired measurement; deterministic search work units should remain unchanged.

A follow-up version precomputed the one group's member positions so each
multiset checked only those positions. On the package-heavy true two-head
seed 2018/index 16, both versions produced identical mulligan, opening hand,
turn, and result traces. Process user CPU was 182.61 s with the simple
allocation-free scan and 183.21 s with precomputed positions. The 0.3% slower
sample does not support the extra code; it was reverted. Raw paired result:
`build/scratch/bloodsun/cost_gate_probe/group_pair_2hg16/result.json`.

## Revelation enum-memo experiment

The normal plan-list memo bypasses states with Diabolic Revelation in hand,
because a cache hit skips the emitter's `pending` signal for later package
waves. A default-off experiment cached that signal and the emitted package
count alongside the plan list, then replayed both on a cache hit. The flag-on
unit suite passed 4,127/4,127 cases and all 12 first-turn references matched.
On 31 paired games (ten tuning, ten held-out, ten two-head, plus the package-heavy
two-head seed 2018/index 16), **every win turn, play digest, and deterministic
work-unit total matched**. Memo hits rose from 80,398 to 91,456, but misses
also rose from 151,235 to 170,412. Total thread CPU was 936,071 ms baseline
versus 934,609 ms memo, a 0.16% change; the heavy seed was 200,574→202,990 ms.
This is below measurement noise and does not reduce the cost-gate gap. The flag
and code were removed. Raw paired batches: `build/scratch/bloodsun/revmemo_pilot/`.

## Bottoming trial order screen

The existing exact `MTG_BOTTOM_PREF_ORDER` rule evaluates legal bottom sets in
the heuristic's tie-break order, which lets later sets stop before the best
known win turn. A 30-game paired tuning screen compared the shipped order with
`MTG_BOTTOM_PREF_ORDER=0`. Every game kept the same win turn and play digest.
Disabling the order raised deterministic work from 12,919,150 to 13,871,572
units (+7.4%) and thread CPU from 600,756 to 642,692 ms (+7.0%). The shipped
order remains on. Raw runs: `build/scratch/bloodsun/bottom_pref_pilot/`.

## Current-round wide-land package cap

A default-off pilot capped Diabolic Revelation packages at four big lands only
when Blood Sun was already active at the decision root and the continuation
remained in that turn's extra-turn chain. The 90 paired games had no moved win
turns in tuning or two-head sets, but held-out index 25 changed from T3 to T4.
Deterministic units were 12,919,150→12,943,416 (+0.19%),
14,047,019→14,022,782 (-0.17%), and 19,938,476→20,117,855 (+0.90%)
for tuning, held-out, and two-head respectively. The delayed game kept the
same mulligan and opening hand. Its T3 chain needed an X=6 package of two
Lotus Fields, three Scorched Ruins, and Time Warp; the cap removed that
five-land package. The capped search took an X=3 setup line and won T4.
Raising the cap to five would preserve this package but address even fewer
branches, while the measured four-land cap already had essentially no cost
benefit. The experiment and flag were removed. Raw batch and traces:
`build/scratch/bloodsun/wide_land_root_cap_ab/`.

## Moderate bottom-evaluation pilot

The existing `MTG_BOTTOM_EVAL_DEPTH=4 MTG_BOTTOM_EVAL_BUDGET=15` levers were
screened against the shipped depth-5/budget-20 bottoming rollouts on 30 tuning,
30 held-out, and 30 two-head games. All 90 win turns matched. Deterministic
work units fell from 12,919,150 to 10,844,088 (−16.1%) in tuning,
14,047,019 to 12,358,510 (−12.0%) in held-out, and 19,938,476 to
16,185,191 (−18.8%) in two-head. Play digests changed in three tuning games,
none held-out, and two two-head games. A fresh paired blind replay of the
previously sensitive two-head seed 2008/index 6 gave the identical T6 win and
play digest in both arms. Raw 90-game results and blind pair:
`build/scratch/bloodsun/bottom_d4b15_90/`.

The 230-game expansion completed. Against the same-binary default-rollout
control, tuning work fell 44,844,573→39,459,144 units (−12.0%), held-out fell
67,084,727→57,183,665 (−14.8%), and two-head fell
19,938,476→16,185,191 (−18.8%). All 100 held-out and 30 two-head win turns
matched. Tuning had one earlier ordinary seeded win, index 52 T6→T5, and two
later ones, index 56 T4→T5 and index 82 T3→T4. Correctly seeded blind replays
of both later cases gave identical control and arm win turns **and play digests**:
T5 for each. These are seeded-information cases, not blind quality losses.
The profile now ships `bottom_eval_depth: 4` and `bottom_eval_budget_ms: 15`.
This helps cost but does not approach the suite's ≤3× Hinata gate by itself.
After rebuilding Release, all 4,128 unit cases passed (3,667,048 assertions),
and all 12 saved first-winning-turn reference handoffs still matched.
Raw expansion and blind pairs: `build/scratch/bloodsun/bottom_d4b15_230/`.

## Smaller bottoming budget screen

At depth 4/budget 10, the 90-game screen saved more work relative to the
shipped depth 4/budget 15 setting: tuning 10,844,088→9,347,707 units (−13.8%),
held-out 12,358,510→9,439,725 (−23.6%), and two-head
16,185,191→13,584,752 (−16.1%). However, three normal seeded wins moved
later: tuning indices 2 T5→T6 and 8 T6→T7, and held-out index 12 T5→T6.
The two-head set kept every win turn. Correctly seeded blind pairs for tuning
indices 2 and 8 both matched exactly: T7 with identical play digests in the
control and budget-10 arms. The held-out index 12 blind pair instead found a
real loss: shipped budget 15 won T6, while budget 10 was unwon by T8. Direct
game traces show the two arms kept the same five-card mulligan attempt and
bottomed a Golgari Rot Farm first. Budget 15 then bottomed Lotus Field and
kept Burgeoning; budget 10 bottomed Burgeoning and kept Lotus Field. The
Burgeoning line deployed on T3 and won T6; the Lotus Field line had no win
by T8. A budget-12 blind replay reproduced the same loss.
Budget 10 is not shipped.

An intermediate global budget 12 reproduced the same held-out blind loss.
A profile-only trial now uses budget 10 except when the kept hand contains
Burgeoning, when it uses budget 15 for the whole bottoming choice. This
restored held-out index 12's T6 blind win and its exact control play digest.
In the 90-game normal screen, the guard preserved every held-out and two-head
win turn **and digest** and saved 22.4% and 12.8% of their units relative to
the shipped budget-15 profile. Tuning saved 12.5% and retained the two later
normal wins at indices 2 and 8, both already shown to have identical blind
outcomes and digests. The 230-game expansion followed before adoption.
The trial guard profile is archived under
`build/scratch/bloodsun/bottom_guard_burgeoning/`.
The expansion found an additional later ordinary seeded tuning result at
index 62, T7→T8, and held-out index 35, T3→T4. Fresh paired blind replays
matched exactly in both cases: index 62 was unwon by T8 in both arms with the
same digest, and index 35 won T4 in both with the same digest. The 230-game
guard expansion completed: tuning units fell 39,459,144→34,915,438 (−11.5%),
held-out 57,183,665→50,563,987 (−11.6%), and two-head
16,185,191→14,109,558 (−12.8%). Two-head win turns and digests all matched.
The only moved ordinary win turns were tuning indices 2, 8, and 62 and
held-out index 35. Fresh guard-profile blind confirmations of indices 2
and 8 matched the budget-15 controls exactly, including play digests; the
same was already established for indices 62 and 35. The profile now ships
depth 4/budget 10 with a budget-15 guard when the bottoming hand has
Burgeoning. Against that shipped profile the full Release suite passed
4,128/4,128 cases (3,667,048 assertions), and all 12 saved first-winning-
turn reference handoffs still matched.

The diagnostic `MTG_BOTTOM_ROLLOUTS=0` screen shows the scale of the remaining
cost: its 30-game tuning, held-out, and two-head sets saved 77.5%, 78.0%, and
78.1% of units versus the shipped budget-15 rollouts. They also had 7, 6,
and 6 later or lost wins respectively (held-out had one earlier win). Dropping
bottoming rollouts globally is not a quality-safe optimization. Raw results:
`build/scratch/bloodsun/bottom_rollouts_off_90/`.

## Updated heavy two-head decision census

With the guarded bottoming profile, true two-head seed 2018/index 16 still
wins T7. One-thread Release diagnostics counted 1,578,131 deterministic units,
890,207 emitted Revelation packages, and 935,721 candidate-list entries over
52 decision roots. Its two heaviest roots are both **turn-two setup choices
without Blood Sun active**, not a missed on-board go-off. They cost 337,517
and 337,512 units and together account for 623,785 candidate-list entries
(66.7% of this game's total). One board has City of Brass and a tapped
Copperline Gorge beside Fastbond, with Revelation, Grim Tutor, and Ulamog in
hand; the other has Burgeoning and two Cities, with Revelation, Fastbond,
Grim Tutor, and Ulamog in hand. Each root emits about 66,000 Revelation
packages while looking ahead at setup. A later T4 root costs 82,057 units
with only 16 Revelation packages, confirming that package count alone does
not describe every heavy decision. Raw census, trace, and diagnostics:
`build/scratch/bloodsun/guard_cost_profile_2hg16/`.

## Lower bottoming-budget trial

A depth-4/budget-5 trial guarded Burgeoning, Fastbond, and Exploration at
budget 15. Against the shipped budget-10/Burgeoning-guard profile on 30
tuning, 30 held-out, and 30 true two-head games, the held-out and two-head
play outcomes and digests were identical, but work increased from
9,594,402 to 12,358,510 and from 14,109,558 to 16,185,191 units. The
broad guard effectively restored the expensive budget-15 policy in these
hands. Tuning used 10,014,609 versus 9,485,206 units; two normal seeded
wins moved one turn earlier, with no later wins. Correctly seeded blind
replays of held-out index 2 and true two-head index 6 matched the shipped
profile's win turn and digest exactly in both arms. This broad guard is not
a useful cost optimization. A narrower budget-5 trial guards Burgeoning
alone. Raw screen and blind pair:
`build/scratch/bloodsun/bottom_guard_b5_enablers/`.

The narrower trial (depth 4, budget 5, only Burgeoning at 15) used
9,008,607 versus 9,485,206 tuning units, 7,533,088 versus 9,594,402
held-out units, and 11,266,625 versus 14,109,558 two-head units in the
30/30/30 screen. Its normal seeded wins moved later at tuning index 25
(T3→T4), held-out indices 2 and 11 (both T3→T4), and two-head indices 2
(T4→T6) and 6 (T4→T5); it also moved tuning indices 2 and 8 and held-out
index 0 earlier. Fresh paired blind replays matched exactly for tuning
index 25 (both unwon by T8), held-out index 11 (both T6), and two-head
index 2 (both T5). Held-out index 2 won T4 in both blind arms but with
different play digests. Two-head index 6 won T6 in both blind arms with
different digests. The 230-game expansion used 30,709,142 versus 34,915,438
tuning units (−12.05%), 41,997,260 versus 50,563,987 held-out units
(−16.94%), and 11,266,625 versus 14,109,558 two-head units (−20.15%).
It added normal seeded delays at tuning indices 50 and 94 (T5→T6), tuning
index 52 (T5→unwon by T8), and held-out index 65 (T8→unwon). Paired blind
replays of 50 and 94 won T6 and T5 respectively with matching digests;
index 52 won T6 in both arms with different digests; index 65 was unwon by
T8 in both arms with different digests. Thus none of the identified delayed
normal wins survived as a blind win-turn loss, though the different digests
show that the lower budget changes some decisions. The deck profile now
ships depth 4/budget 5 with the same budget-15 Burgeoning guard. All
4,128 Release unit cases passed (3,667,048 assertions), and all 12 saved
first-winning-turn reference handoffs still matched. A same-run five-game
Release probe at seed 1001 used 171.19 user CPU seconds for Blood Sun and
16.11 for Hinata, or 10.6×. Its 4,385,855 versus 425,539 deterministic
work units give a similar 10.3× scale. This is directional, not the official
suite gate; Blood Sun has no suite cases yet and still needs a large cost
reduction to reach the 3× bar. Raw results:
`build/scratch/bloodsun/bottom_guard_b5_burgeoning/`.

## Emrakul singleton package on the win turn

The regression smoke sanity gate exposed
`bloodsun_emrakul_claimL_21_pruneon_budgeted`: from a T5 board with Blood
Sun, an attacking Emrakul, and 21 untapped Swamps, the budgeted search cast
Revelation X=2 for another Revelation and Emrakul, then cast Emrakul on T6.
The unbudgeted search instead used X=1 for Emrakul and cast it on T5; its
extra turn supplied lethal combat in the same credited round. Raising the
scenario budget from 100 to 5,000 virtual ms still took the delayed line,
so the problem was package order, not a simple timeout. The provider now
promotes the singleton Emrakul package into wave zero when Blood Sun is
active and this turn's estimated mana reaches 21. Normal package caps and
cast payment remain in force. The formerly failing budgeted scenario now
wins T5. The rebuilt binary passed all 4,128 unit cases (3,667,048
assertions), all 12 saved first-winning-turn references, and the Release
smoke tier (243/243 jobs; zero per-game searched play changes versus
committed ground truth). In the rebuilt baseline's 230-game paired replay,
all win turns matched the pre-fix budget-5 run. Play digests changed at
tuning indices 17 and 57 and two-head index 16, with none in held-out;
work changed by only +98, +43, and −682 units respectively. The singleton
promotion repaired the explicit scenario without broad changes to the
sampled play.

## Grim Tutor prune under the cheaper bottomer

The previously tested Grim Tutor prune, with LAND_DROP, LAND_BOARD,
TWNEXT, and LATE enabled, was replayed against the repaired baseline in
one 460-game batch (100 tuning, 100 held-out, 30 true two-head per arm).
Deterministic work fell 30,709,240→29,384,051 units (−4.3%) in tuning,
41,997,303→40,026,095 (−4.7%) in held-out, and 11,265,943→10,134,565
(−10.0%) in two-head. Mean win score moved 5.38→5.32, 5.31→5.32, and
5.30→5.20 respectively. There were many individual changes, so averages
alone cannot approve the prune.

Correctly seeded blind replays of every identified *later* normal win
found two real losses: held-out index 6 T5→T6 and index 75 T5→T6. The
other delayed cases matched or improved their blind win turns, including
tuning index 34 (baseline T7, Grim T6), tuning index 76 (baseline unwon by
T8, Grim T8), and two-head index 24 (both unwon by T8). Direct traces of
index 6 show the divergence begins in T1 setup; the baseline plays
Exploration and holds Fastbond, then Grim fetches Revelation on T2 and
Dimir Machinations finds Blood Sun on T3. The full Grim arm plays
Fastbond on T1, spends five life on land drops, and has Grim fetch Blood
Sun on T2; its Revelation chain starts later. Ablations isolate LATE as
the cause: prune plus all three recovery rules **without** LATE matches
the baseline win turn and digest exactly in both blind counterexamples;
turning LATE back on delays each by a round. Restricting LATE to states with
Blood Sun active, and then to the current decision turn, still delayed
held-out index 75. Its trace shows that the late tier changed a bottoming
trial's evaluation: the baseline bottomed Copperline Gorge and kept Dimir
Machinations; the late arm did the reverse. The four-rule prune without
LATE used 31,121,877 versus 30,709,240 tuning units (+1.3%), 43,670,137
versus 41,997,303 held-out units (+4.0%), and 10,628,423 versus 11,265,943
two-head units (−5.7%) in the 230-game paired screen. Its normal seeded
play moved 34, 40, and 9 games respectively; ten held-out games won later.
Blind replays of held-out indices 20 and 66 matched the baseline exactly,
while tuning index 60 actually improved from T5 to T4. Tuning index 62
matched exactly at the T8 horizon, but index 89 exposed a real blind loss:
the baseline won T4 and the four-rule arm won T5. With higher work in both
100-game single-head sets and this blind win-turn loss, the four-rule arm
does not justify switching the default on. A full trace of index 89 shows
the same six-card keep and bottom, then a T1 setup divergence: the baseline
plays Blooming Marsh, Exploration, and Golgari Rot Farm, while the pruned
arm plays Blooming Marsh, Exploration, Overgrown Tomb, and Burgeoning.
The baseline has Blood Sun and a Lotus by T3 and starts its winning
Revelation chain on T4; the pruned arm starts that chain on T5. Thus the
Grim target restriction changes the value of T1 setup through lookahead,
even before a Grim Tutor is cast. Any further refinement must preserve
this early setup line. No Grim prune is shipped yet. Raw
batch, traces, and blind pairs:
`build/scratch/bloodsun/claimL_grim_ab/`.

## Budget-3 bottoming follow-up

Keeping depth 4 and the budget-15 Burgeoning guard, a budget-3 bottoming
trial used 7,879,110 versus 9,008,613 tuning units (−12.5%), 6,832,181
versus 7,533,088 held-out units (−9.3%), and 9,337,435 versus 11,265,943
true two-head units (−17.1%) in a paired 30/30/30 Release screen. The
two-head win turns were unchanged. Normal seeded tuning games 2 and 22
and held-out games 8 and 29 won later; the first blind checks for tuning 2
and held-out 8 matched the budget-5 baseline exactly. Held-out 29 also
matched exactly at T5; tuning 22 was unwon by T8 in both blind arms, with
a changed play digest. Thus no identified normal seeded delay survived as
a blind win-turn loss. This is a cost probe, not a shipped budget change;
a broader screen is needed because three sets of 30 games cannot establish
the quality of a mulligan-policy change.
Raw data: `build/scratch/bloodsun/bottom_budget_b3/`.

The 230-game expansion used 30,709,240→27,924,120 tuning units (−9.1%),
41,997,303→37,992,545 held-out units (−9.5%), and
11,265,943→9,337,435 true two-head units (−17.1%). Two-head win turns all
matched, with one play-digest change. Normal seeded tuning indices 2, 22,
and 34 were later, offset by an earlier win at index 50; held-out indices
8, 29, and 39 were later. The pilot's blind replays already matched the
baseline win turn for 2, 22, 8, and 29. Fresh blind pairs for indices 34
and 39 also matched the baseline win turn: tuning 34 was T7 in both arms
with different play digests, while held-out 39 was T7 in both with the same
digest. No identified normal seeded delay survived as a blind win-turn
loss. The budget-3 policy is adopted below after the independent depth-3
pilot finished reading the current profile.

## Depth-3 bottoming pilot

Relative to depth 4 at the same budget 5, tuning used 7,779,008 versus
9,008,613 units (−13.7%) with one normal seeded T8→unwon result;
held-out used 7,308,863 versus 7,533,088 units (−3.0%) with identical
win turns and digests; two-head used 11,096,508 versus 11,265,943 units
(−1.5%) with identical win turns and digests. The tuning delay (index 0)
was unwon by T8 in both correctly seeded blind arms with identical
digests. The small held-out and two-head savings do not justify stacking
a depth change on the cheaper budget; the production depth stays four.
Raw data: `build/scratch/bloodsun/bottom_depth_d3/`.

## Budget-2 bottoming pilot

Against the adopted depth-4/budget-3 candidate, budget 2 used
7,576,234 versus 7,879,110 tuning units (−3.8%), 6,453,856 versus
6,832,181 held-out units (−5.5%), and 8,165,251 versus 9,337,435
true two-head units (−12.6%) in a 30/30/30 paired Release screen.
Tuning gained a normal seeded T7→T5 win with no delays; held-out moved
index 8 T4→T3 and index 7 T5→T6, for an unchanged average; two-head
win turns all matched. A paired blind replay of held-out index 7 is
an improvement for budget 2: T4 versus budget 3's T8, despite the
normal seeded T5→T6 result. A 230-game expansion is running. Budget 2
is an experimental next step and is not shipped.
Raw data: `build/scratch/bloodsun/bottom_budget_b2/`.

The 230-game expansion saved 5.6% of tuning work (27,924,120→26,356,726),
6.7% held-out (37,992,545→35,441,102), and 12.6% two-head
(9,337,435→8,165,251). Mean win score was unchanged in tuning and
two-head, and worsened 5.34→5.35 in held-out. Normal seeded tuning
indices 50 and 60 won later, but correctly seeded blind replays matched
the budget-3 win turns and digests exactly. Held-out index 7's pilot blind
pair improved T8→T4; new held-out index 75 matched T5 and the play digest
exactly in both blind arms. Two-head win turns all matched. With no blind
win-turn loss among the identified normal seeded delays, the profile now
uses budget 2 at depth 4 with the budget-15 Burgeoning guard. Validation
of this final setting is recorded below.

## Budget-1 bottoming pilot

Budget 1 against budget 2 saved 8.5% tuning work
(7,576,234→6,935,474), 11.8% held-out (6,453,856→5,690,740), and
11.4% true two-head (8,165,251→7,230,422) in a 30/30/30 paired
screen. Held-out win turns all matched. Tuning index 16 moved T5→T8 in
the normal seeded run but improved from unwon by T8 to T8 under the
correctly seeded blind replay. Two-head index 0 moved T3→T5 and index 2
moved T6→T4 in the normal seeded run. Index 0 matched T7 and its play
digest exactly in both blind arms. A 230-game expansion is running.
Budget 1 is not shipped. Raw data:
`build/scratch/bloodsun/bottom_budget_b1/`.

The 230-game expansion saved 6.6% of tuning work
(26,356,726→24,622,325), 6.9% held-out
(35,441,102→32,987,529), and 11.4% two-head
(8,165,251→7,230,422). Mean win score worsened by 0.01 in each
single-head set and stayed level in two-head. Normal seeded tuning index
68 and held-out index 42 became newly later. The tuning index-68 blind
replay found a **real** T6→T7 loss; index 42 is still being checked. The
budget-1 setting therefore needs a targeted guard before it can be
considered for adoption.

The blind index-68 trace kept the same five-card mulligan attempt and
bottomed Diabolic Revelation in both arms. Budget 2 bottomed Copperline
Gorge, keeping City of Brass beside Blood Sun, Exploration, Golgari Rot
Farm, and Dimir Machinations; budget 1 bottomed City and kept Gorge.
The City line plays Exploration and a second land on T1, casts Blood Sun
on T3, and wins T6. The Gorge line does not play its second land until
T2 and wins T7. A generic all-cards bottoming guard is being tested at
budget 2 only when Blood Sun, City of Brass, and Copperline Gorge all
appear in the bottoming hand. This targets the observed colour and land
timing distinction while leaving other hands at budget 1.
The targeted blind replay restored the budget-2 T6 win and exact play
digest at index 68, with the same 783,325 work units in both arms. A
full 230-game paired screen of the guarded budget-1 profile is now
running before considering adoption.

The guarded 230-game screen used 24,665,898 versus 26,356,726 tuning
units (−6.4%), 33,005,654 versus 35,441,102 held-out units (−6.9%),
and 7,178,411 versus 8,165,251 two-head units (−12.1%). Mean win
score was unchanged at 5.41 in tuning, moved 5.35→5.36 in held-out,
and improved 5.30→5.23 in two-head. In normal seeded play, tuning
index 68 returned to its budget-2 win turn; the only remaining later
single-head cases were tuning index 16 and held-out index 42. Two-head
had no later wins and improved index 2 T6→T4. Correctly seeded blind
confirmations of the two remaining later cases are running before
adoption. Raw screen and target replay:
`build/scratch/bloodsun/bottom_budget_b1_guard/`.

The final blind confirmations gave tuning index 16 an **earlier** T8 win
than budget 2 (unwon by T8), and held-out index 42 the same T6 win.
The deck profile now uses depth 4/budget 1, retains the budget-15
Burgeoning guard, and adds the budget-2 all-cards guard for Blood Sun,
City of Brass, and Copperline Gorge. The generic engine field is absent
on other decks and does not change their bottoming settings.
The rebuilt Release binary passed all 4,128 unit cases (3,667,048
assertions), all 12 saved first-winning-turn references, and the smoke
regression (243/243 jobs, zero searched-depth slowdowns or play changes
against committed ground truth). A same-run five-game Release cost probe
at seed 1001 used 115.789 user CPU seconds and 2,594,213 deterministic
units for Blood Sun versus 14.361 seconds and 425,539 units for Hinata:
8.06× CPU and 6.10× units. The earlier depth-4/budget-5 profile had a
10.6× CPU ratio in the same probe shape, so the guarded budget-1 policy
improved directional cost materially. The deck still exceeds the suite's
3× admission bar, and this small probe is not the official suite gate;
exhaustive mulligan profile generation remains deferred. Raw probe:
`build/scratch/bloodsun/bottom_budget_b1_guard/cost_probe.*`.

## Narrowing the Burgeoning bottoming guard

The final budget-one policy above still makes a budget-15 full-game trial
for **every** hand containing Burgeoning. The heavy true two-head seed 2018,
index 16 opener has Burgeoning but no Lotus Field; two speculative turn-two
setup roots dominate its bottoming cost. Removing only the Burgeoning guard
in a scratch profile changed its cost from 1,577,449 to 386,771 deterministic
work units (75.5% less), with the same T7 outcome and play digest. This is a
paired single-game probe, not yet evidence for a general guard removal.

The known blind counterexample held-out seed 920012, index 12 has both
Burgeoning and Lotus Field in its five-card hand after two bottom choices.
The budget-15 arm bottoms Lotus Field and keeps Burgeoning, winning T6; a
lower-budget arm bottoms Burgeoning and is unwon by T8. Removing the guard
at budget one also leaves the blind game unwon by T8. This gives a concrete
reason to narrow the expensive guard to hands containing **both** cards.
The first pair-only candidate restored that blind T6 win and cut the
seed-2018/index-16 two-head game to 386,771 units with identical T7 digest.
All 12 saved first-winning-turn references and all 4,128 unit cases passed.

The paired 230-seed screen of the pair-only candidate against the broad guard
used 20,667,623 versus 24,665,898 units for tuning (16.2% less), 23,754,211
versus 33,005,654 for held-out (28.0% less), and 5,701,318 versus 7,178,411
for true two-head (20.6% less). Tuning and two-head mean win turns matched;
held-out mean moved 5.36 to 5.37. Tuning index 0 moved T8 to unwon under
seeded search, but both correctly seeded blind arms were unwon with the same
digest: a seeded-information difference. Held-out index 31 was a real blind
loss, T5 to T6. Its trace shows the pair-only budget-one trial bottomed
Burgeoning from a six-card hand containing Scorched Ruins and two City of Brass;
the broad budget-15 trial bottomed one City, kept Burgeoning, and won T5.

That evidence first suggested a companion set of Lotus Field, Lotus Vale,
Scorched Ruins, Golgari Rot Farm, and Rakdos Carnarium. The new companion
condition preserved the exact broad-guard blind T6 and T5 results for held-out
indices 12 and 31, and all 12 saved references and 4,128 unit cases passed.
But the five-land set was too broad: its 100-game tuning outcome **and cost**
were byte-identical to the broad guard (24,665,898 units); held-out outcomes
were identical and cost fell only 1.8% (33,005,654 to 32,418,078). Its true
two-head cost fell 16.6% (7,178,411 to 5,987,733) with identical outcomes.

A tighter test keeps only Lotus Field, Lotus Vale, and Scorched Ruins as
companions. Those are the two observed blind conflicts plus the analogous
Lotus Vale. The targeted held-out index-31 blind T5/digest is exact under this
three-land set; index 12 is covered by the unchanged Lotus Field condition.
The three-land 230-seed screen used 23,929,949 versus 24,665,898 tuning units
(3.0% less), 30,837,636 versus 33,005,654 held-out units (6.6% less), and
5,737,679 versus 7,178,411 true two-head units (20.1% less). The only
normal seeded win-turn difference was tuning index 0, T8 to unwon by T8;
the pair-only candidate had the same result and an identical blind-unwon
digest to the broad guard. Two held-out and one two-head games changed play
digests without changing win turns. The targeted blind index-31 T5 and
index-12 T6 results and digests exactly match the broad guard under the
three-land profile. A repeat blind check for tuning index 0 is pending.
The independent budget-two guard for Blood Sun, City of Brass, and
Copperline Gorge remains. The shipped profile now carries the three-land
condition. The exact-profile tuning-index-0 blind replay was unwon by T8
with the broad guard's digest; all 4,128 unit cases, all 12 first-winning-
turn references, and the 243-job smoke regression passed with no mismatch.
A same-run five-game Release
probe at seed 1001 used 2,594,213 Blood Sun work units versus 425,539 for
Hinata, still 6.10×, so the suite's 3× gate is not yet met and exhaustive
mulligan profile generation remains deferred.
Raw pilots and paired screen:
`build/scratch/bloodsun/narrow_burgeoning_pilot/` and
`build/scratch/bloodsun/narrow_burgeoning_ab/`.

### Remaining five-game cost tail

The seed-1001 five-game probe's 2,594,213 units split by game index as
655,634, 248,322, 282,888, 1,323,201, and 84,168. Index 3/seed 1004
alone is 51.0% of the total. Its per-decision census has 264 roots and
no root above 35,236 units: the cost is repeated trial games, not one
pathological plan list. The kept five-card hand came from a seven-card hand
containing Lotus Field, Diabolic Revelation, City of Brass, Exploration,
Golgari Rot Farm, Time Warp, and Overgrown Tomb. Lookahead bottomed Lotus
Field and Revelation, winning T6. Disabling bottoming rollouts bottomed
Lotus Field and Overgrown Tomb, delaying to T7 while reducing units from
1,323,201 to 75,996. Raising the heuristic's min-land threshold to two
instead bottomed Lotus Field and Time Warp and still won T7. Thus the
blanket heuristic-only bottomer is rejected; a more selective policy must
preserve this resource-sensitive decision.

Index 0/seed 1001 has a different shape: one turn-one trial root costs
337,508 of its 655,634 units and emits 382,613 Revelation packages during
speculative lookahead. The kept opener contained Burgeoning, Lotus Field,
and Fastbond. A scratch profile with the Burgeoning guard removed won T5
with the exact normal play digest at 176,573 units (73.1% less). Under
correctly seeded blind search, guarded and unguarded profiles both won T7
with the same digest, at 3,617,579 versus 425,828 units. This supports
testing a guard exclusion when Fastbond is already in the hand, while
retaining the two proven Burgeoning/large-land conflict sentinels.
Raw per-game units, censuses, and traces are under
`build/scratch/bloodsun/narrow_burgeoning_ab/`.

The 230-seed heuristic-only bottoming screen (`MTG_BOTTOM_ROLLOUTS=0`)
confirmed that simply removing trial games is not a quality-safe answer:
tuning mean rose 5.42→5.66, held-out 5.36→5.57, and true two-head
5.23→5.83, despite cutting units from 23,929,949 to 7,448,901,
30,837,636 to 8,959,394, and 5,737,679 to 3,541,398. There were 14
later tuning wins and 13 later held-out wins; the two-head mean also
worsened substantially. The seed-1004 five-card keep illustrates why:
heuristic-only bottoming retains an expensive Revelation over an early
land. Raising the generic minimum-land setting to two bottoms Time Warp
instead of Revelation and still misses the T6 win. This blanket policy is
rejected. A proposed Fastbond exclusion from the Burgeoning guard is now
building for its own targeted and paired screen; normal and correctly seeded
blind seed-1001 probes with the guard entirely removed have already matched
the guarded win turn and digest.

The Fastbond exclusion now fires only when that card is in the opening hand
alongside Burgeoning and one of the three high-output lands. The revised
binary reproduced seed 1001's T5 normal and T7 blind digests while cutting
normal work from 655,634 to 176,573 units and blind work from 3,617,579 to
425,828. The two no-Fastbond blind sentinels remained exact: held-out index
12 T6 and index 31 T5. In a 230-seed screen against the committed three-land
policy, all win turns matched: tuning 23,929,949→23,637,303 units (1.2% less),
held-out 30,837,636→30,439,349 (1.3% less), and true two-head unchanged at
5,737,679. One play digest changed in each 100-game group without a win-turn
change. All 4,128 unit cases and all 12 saved first-turn references passed.
The five-game seed-1001 Release probe completed at 2,115,152 units, down
from 2,594,213 for the three-land policy, with the exact same 5.8-turn
mean and play digest. Against Hinata's 425,539 units in the same probe
shape, the directional ratio is now 4.97× (previously 6.10×). This remains
above the suite's 3× bar. The 243-job smoke regression passed with zero
searched-depth slowdowns or play changes. The Fastbond exclusion is adopted.

## Heuristic-only bottoming follow-up

The complete 230-game no-rollout trace set had 102 kept hands requiring at
least one bottom. Only four of those lacked all of Lotus Field, Lotus Vale,
Scorched Ruins, Blood Sun, and Diabolic Revelation. A guard that retains
rollouts whenever any such resource is present would therefore skip at most
four relevant bottoming decisions in this sample.

I also tested a more aggressive heuristic-only profile with `min_lands: 2`,
slightly lower first-copy Diabolic Revelation value, and slightly higher
first-copy Time Warp value. This fixes the isolated seed-1004 five-card keep
but does not generalize. Against the adopted rollout policy, the 100-game
tuning mean worsened 5.42 to 5.63 (14 later wins, 2 earlier); held-out
worsened 5.36 to 5.52 (14 later, 4 earlier); and true two-head worsened
5.23 to 5.63 (5 later, none earlier). Its deterministic work was 7,292,791,
10,503,686, and 3,043,379 units respectively, versus 23,637,303,
30,439,349, and 5,737,679 with rollouts. The quality loss rules out
shipping this shortcut. Raw manifest, per-game wins, and traces are in
`build/scratch/bloodsun/narrow_burgeoning_ab/min2warp230*`.

The existing default-off plan-list price was also screened on 30 tuning,
30 held-out, and 30 true two-head games with the adopted profile. It did
not improve win turns: tuning had two later wins, held-out one later and
one earlier, and two-head one later. The priced arm consumed 7,219,295,
7,131,331, and 6,935,153 units respectively. In the two-head set, where
the exact same 30-game baseline consumed 5,737,679 units, it increased
work by 20.9%. Thus the lever stays off. Raw results are under
`build/scratch/bloodsun/narrow_burgeoning_ab/planprice90*`.

An experimental ordinary Revelation package ordering promotes a missing
Blood Sun and a replacement Revelation ahead of big lands. It changes only
rank-lex order, not the reachable package set. All 12 saved first-winning-
turn references still matched. Its 30/30/30 pilot was mixed: tuning had four
earlier and one later win (mean 5.633 to 5.433), held-out two earlier and
three later (5.200 to 5.233), and true two-head five earlier and five later
(5.233 to 5.200). Two-head work increased 5,737,679 to 6,561,829 units
(14.4%). The held-out index-25 normal T3-to-T4 delay became an identical T6
in both correctly seeded blind arms; the two-head index-11 normal delay
reversed to a blind T7-to-T5 improvement. The same-binary split screen found
no consistent cost gain: Sun-only used 7,886,103 versus 6,591,324 tuning
units (+19.6%), 5,726,749 versus 5,708,865 held-out units (+0.3%), and
5,698,714 versus 5,737,679 two-head units (-0.7%). It improved one tuning
win by three turns and two two-head wins by two and one turns, but delayed
held-out index 0 by one. Revelation-only used 6,252,985 tuning (-5.1%),
6,935,895 held-out (+21.5%), and 6,523,686 two-head (+13.7%) units, with
delayed wins in all three sets. The ordinary ordering experiment is rejected;
its flag and code were removed. Raw data:
`build/scratch/bloodsun/narrow_burgeoning_ab/{missingroles90*,sunonly90*,revonly90*,baseline90*}`.

## Shallower bottoming trial depth

With the adopted budget-one profile and its existing guards, reducing the
bottoming trial depth from four to two saved deterministic work in a paired
230-game screen: tuning 23,637,303 to 20,832,965 units (-11.9%), held-out
30,439,349 to 28,388,739 (-6.7%), and true two-head 5,737,679 to
5,392,692 (-6.0%). All 100 tuning and 30 two-head win turns matched; their
play digests changed in one and zero games respectively. Held-out had one
normal seeded T5-to-T6 delay at index 12 and one other digest change.
The correctly seeded blind index-12 pair was exactly T6 with the same play
digest in both arms; depth two used 4,017,782 versus 4,758,307 units. Thus
the one normal delay reflected future-draw clairvoyance, not an identified
blind win-turn loss. The profile now uses depth two. Raw batch, unit logs,
and blind traces are under
`build/scratch/bloodsun/narrow_burgeoning_ab/depth2_*`.

## Depth-one bottoming with a resource guard

An unguarded depth-one profile saved another 18.4%, 28.8%, and 10.5% work
against depth two in the 100/100/30 screen. Its only later normal wins were
held-out index 19 and two-head index 26, each by one turn; correctly seeded
blind replays were identical to depth two in win score and play digest
(both unwon by turn eight). Normal results alone missed two **real** blind
losses, however. With Burgeoning plus a high-output land in the mulligan
hand, held-out index 12 changed from blind T6 to unwon and index 31 from
blind T5 to T6. These are the same hands whose budget-15 guard was already
needed; budget alone could not compensate for a one-ply trial.

The profile now uses depth one generally and depth two under the existing
Burgeoning plus Lotus Field/Lotus Vale/Scorched Ruins guard, excluding hands
with Fastbond. This needed a generic `bottom_eval_guard_depth` profile field,
applied with the same hand predicate as `bottom_eval_guard_budget_ms` and
respecting an explicit `MTG_BOTTOM_EVAL_DEPTH` override. The revised build
restored the blind T6 and T5 sentinel wins, and all 12 saved first-winning-
turn references matched. All 4,128 unit cases passed.

Against the depth-two profile in the full 230-game paired screen, guarded
depth one used 18,471,284 versus 20,832,965 tuning units (-11.3%) and
26,006,133 versus 28,388,739 held-out units (-8.4%). All 200 single-head
win turns **and play digests** matched exactly. True two-head used 4,914,105
versus 5,392,692 units (-8.9%); its sole normal index-26 T5-to-T6 delay is
the previously verified blind-identical case. Raw manifests, logs, and
sentinel results are under
`build/scratch/bloodsun/narrow_burgeoning_ab/{depth1_*,guarddepth*}`.

The same-run seed-1001 five-game directional cost probe used 1,309,729
Blood Sun units versus 425,539 for Hinata, a 3.08x unit ratio (depth two
was 3.53x); both Blood Sun arms retained the same 5.8-turn average and play
digest. Core CPU was 73.5 versus 13.3 seconds, a 5.54x ratio. This small
probe does **not** establish the formal suite gate, whose metric pools
searched regression cases by shape. It indicates further cost headroom is
still needed. Raw output: `build/scratch/bloodsun/narrow_burgeoning_ab/guarddepth_cost5*`.

A default-off wide trial bridge also promoted the complete Revelation,
Fastbond, two-Lotus, Time Warp package when Blood Sun was active and the
visible board had at least 11 estimated mana. It was an ordering-only
attempt to let speculative X>=5 boards find a same-turn win earlier. In a
30/30/30 screen it saved 2.9% tuning and 2.6% two-head units, added 0.2%
held-out units, won one tuning game two turns earlier and one held-out game
one turn earlier, but delayed two-head index 2 from T4 to T6. Correctly
seeded blind replay confirmed a real T5-to-T6 delay. The promoted trial
made the bottomer remove **both Explorations** from a hand with Blood Sun,
Lotus Vale, Revelation, Graven Cairns, and Copperline Gorge; the control
kept one Exploration and bottomed the Gorge. The experiment's flag and
code were removed. Raw screen and blind traces are under
`build/scratch/bloodsun/narrow_burgeoning_ab/widebridge*`.

## Guarded 300-unit bottoming trial cap

The depth-one bottoming trial still ran each decision for up to one virtual
millisecond, about 900 work units. A 300-unit trial cap reduces speculative
search inside ordinary bottom choices. An unguarded env-cap pilot lost the
blind turn-five win for the Burgeoning plus Scorched Ruins sentinel, so the
profile cap is skipped for the existing Burgeoning plus high-output-land
resource guard; an explicit `MTG_BOTTOM_EVAL_UNITS` remains an A/B override.
With that guard, the Lotus Field and Scorched Ruins blind sentinels again
matched the accepted turn-six and turn-five wins and their play digests.

The guarded cap used 16,128,112 versus 18,471,284 tuning units (-12.7%),
23,856,326 versus 26,006,133 held-out units (-8.3%), and 4,095,674 versus
4,914,105 true two-head units (-16.7%) in the 100/100/30 paired screen.
Normal seeded win turns moved later at tuning indices 8, 43, 60, and 73,
held-out index 36, and two-head indices 0 and 8; they moved earlier at
tuning index 22 and held-out indices 35 and 75. Correctly seeded blind
replays found no delayed win: tuning 8, 43, and 60 matched the control
win turn and digest; tuning 73 won on turn five in both arms with different
digests; held-out 36 matched turn six and digest; two-head 8 matched turn
four and digest, while two-head 0 improved from turn seven to turn four.
All 12 saved first-winning-turn references and all 4,128 Release unit cases
(3,667,048 assertions) passed. The full smoke regression passed 243/243 rows
with no searched-depth play changes.

The same-run five-game seed-1001 probe used 1,141,551 Blood Sun units versus
425,539 for Hinata, a 2.68x unit ratio. Its core CPU ratio was 197.8 to 40.3
seconds, or 4.91x. This is a direction sample and not the official cost gate.
Raw manifests, batch output, per-game wins, and blind traces are in
`build/scratch/bloodsun/narrow_burgeoning_ab/guardcap*`.

An instrumented true two-head replay of seed 2018/index 16 with this cap
consumed 307,933 units over 68 decision roots, emitted 263,720 Revelation
packages, built 179,825 candidate-list entries, and scored 110,936
candidates. Its largest root is a turn-two setup state with Burgeoning, two
Cities, and Copperline Gorge in play and Revelation, Fastbond, and Grim Tutor
in hand; Blood Sun is absent. It alone costs 35,649 units and emits 27,611
packages. This narrows the next optimization target to package construction
on setup boards. Raw census: `build/scratch/bloodsun/narrow_burgeoning_ab/guardcap_cost2hg16_census.tsv`.

The same census records 233,286 payment-refinement checks, 116,720 triggers,
and only 93 successful refinements. The refinement clock accumulated 26.7
seconds, including early setup roots with thousands of triggers and no
improvement. That clock is instrumented wall time under contention, so it
identifies a hot path rather than a stable speed ratio. A safe early rejection
for impossible dominance cases is worth investigating; disabling payment
refinement outright would remove real better-payment cases.

## Suite admission gate

With provisional Blood Sun rows in all three suite tiers, the official
same-run regression cost gate passed: Blood Sun's worst searched shape was
16,604.180 core ms/game (depth five, budget 20), versus Hinata's
8,127.913 core ms/game, or **2.04x** against the pinned 3x limit. The
five Blood Sun regression jobs consumed 2,674.0 core seconds in total.
The suite entry rows and ground truth were adopted in smoke (4 rows),
regression (5 rows), and overnight (4 rows), with no pre-existing keys
changed. The mulligan generator can start on this frozen engine.
Raw verdict: `build/scratch/bloodsun/narrow_burgeoning_ab/guardcap_suite_gate.out`.

## Policy correction (2026-11-24)

The 2.04x suite result above used deck-specific reductions to the fallback
lookahead bottoming search. The user clarified that this does not satisfy the
intended cost gate: underlying search cases must be optimized while fallback
bottoming uses the full play-search settings. Treat the suite admission and
this cost verdict as provisional. After the running mulligan generation
finishes, remove the deck-specific `bottom_eval_*` settings, rerun correctness
and the same-run Hinata gate, and withdraw Blood Sun from the suite if it
exceeds the limit. The generation's fixed play-rollout setting and blind
bottoming table are separate from these fallback bottoming settings.
The 3x rule is an admission ceiling, not the final optimization target: the
user wants the finished deck faster than Hinata.

A same-seed true two-head replay of seed 2018/index 16, with environment
overrides forcing fallback bottoming to inherit the full depth-5/budget-20
play search and removing its unit cap, used 3,159,633 deterministic work units.
The reduced-policy census run used 307,933 units: a 10.26x difference. Both
won on turn seven, but their play digests and extra-turn counts differed, so
this is a single-game cost illustration rather than a quality equivalence
claim or a suite verdict. Full-search manifest/output:
`build/scratch/bloodsun/narrow_burgeoning_ab/fullbottom_cost2hg16.{json,out,err}`.

The full-search per-decision census of that game contains 63 roots and 3,159,633
units. Four roots each used about 450,000 units: two real-play T1/T2 roots
and two bottoming-trial T2 roots. Together they used about 57% of the game.
Across all roots, the search scored 1,154,308 candidates, emitted 1,501,906
Revelation packages, built 1,974,344 lookahead candidate-list entries, and
triggered payment refinement 977,039 times, of which 749 found a better
payment. The refinement timer accumulated 309 seconds of instrumented wall
time under contention; the work and event counts are the stable measures.
The full-search line differs from the reduced-policy line, so its 1,045,091
real-play units and 2,114,542 trial units should not be read as a pure
bottoming-only delta against the reduced-policy census. Raw rows:
`build/scratch/bloodsun/narrow_burgeoning_ab/fullbottom_cost2hg16_census.tsv`.

An isolated payment-refinement shortcut was tested against this full-search
seed. It proved that a refinement cannot release any of the already tapped
fixed-yield Blood Sun lands when removing even the smallest yield leaves the
bill unpaid. Both the one-mana-only and expanded fixed-yield forms skipped
just **22 of 977,060** refinement triggers. The expanded form kept the same
T7, play digest, and 3,159,633 work units. Its process CPU was 663.8 seconds
versus 677.0 seconds for the one-mana form in the same fresh Release build,
too small and contention-sensitive to claim a useful improvement. The code
and flag were removed. Raw output is in the isolated `bloodsun-core-opt`
checkout under `build/scratch/bloodsun/pay_refine_unit_bound/`.

## Mulligan generation stopped for underlying optimization (2026-11-24)

The fast mulligan generator was interrupted at 120,480 of 754,112 size-seven
floor rollouts, before any of the 303,400 smaller-hand batches or adaptive
refinement. Its 3 MB journal and rotated backups remain in the deck folder.
The run had been enqueuing about 13–17 floor rollouts per second under
contention. Scaling the completed Fungus fast run's 9.06 size-seven rollouts
per cell-side and 17.98–22.4 smaller-hand rollouts per batch to Blood Sun's
cell counts suggests roughly 12–14 million total rollouts, or around ten
days at the observed rate. This is a rough projection, not a measured finish
time; Blood Sun's refine depth could differ.

The user chose to stop this run and optimize underlying search cost. Commit
`5a56e0fa0` removes every deck-specific `bottom_eval_*` reduction, restoring
fallback bottoming to full play-search settings. The provisional 2.04x
Hinata gate therefore remains invalid; the same-run full-search gate is
recorded at
`build/scratch/bloodsun/narrow_burgeoning_ab/postgen_full_bottom_gate.out`.
Do not resume generation on a changed play engine without checking journal
play-identity compatibility, and do not treat the previous reduced-bottoming
gate as evidence that the finished deck meets the cost target.

The full-search regression game batch has finished. Applying
`suite_gate.measure(..., run=False)` to that batch gives Blood Sun's worst
searched shape as true two-head depth 5 / budget 20 at **36,040.667 core
ms/game** and Hinata's worst shape as depth 5 / budget 30 at **5,416.917 core
ms/game**: **6.65x** the pinned yardstick. The provisional admission therefore
fails the 3x rule. The ordinary depth-5 Blood Sun row at seed 2002 used
1,734,530 CPU ms for 50 games versus Hinata's 622,082 for 150; the two-head
Blood Sun row used 1,068,432 for 30 versus Hinata two-head 301,881 for 75.
These are same-batch process CPU measurements, robust against host contention.
The official gate emitted `VERDICT: FAIL` at 6.65x. The provisional Blood Sun
suite rows, their ground truth, and their cached cost were withdrawn; the
Hinata cache now records the measured same-run control. The complete Blood Sun
batch log and per-game `.wins` remain under `test/logs/regression/` for
diagnosis. In the 50-game depth-5 seed-2002 row, full bottoming found five
earlier wins and one later win versus the reduced-bottoming ground truth;
the 30-game two-head row found four earlier and no later wins. The seed-3003
depth-5 row had three earlier and one later win. These normal seeded results
need blind attribution before drawing a quality conclusion from individual
games. The mean win scores improved from 5.38 to 5.30, 5.3667 to 5.20, and
5.82 to 5.76 respectively.

### Full-search payment-refinement breakdown

The isolated full-search replay of seed 2018/index 16 was repeated with
`MTG_PAY_REFINE_STATS=1`, preserving its T7 result, digest
`4f98d6fc6967aaa8`, and 3,159,633 deterministic work units. Of 977,060
refinement triggers, 709,117 were surplus-only (727 improvements), 265,174
spent-resource-only (zero improvements), and 2,769 had both triggers (22
improvements). The memo returned 750,799 hits and ran 226,261 fresh
refinement searches. Instrumented process time inside refinement was 92.8
seconds of this replay's 184.6 CPU seconds; memo-key construction and lookup
used only 2.1 seconds, while the fresh searches used 89.7 seconds. The
surplus trigger and its rare improvements preclude skipping the whole class.
The spent-only class is a candidate for a narrower proof, but a zero-hit
sample is not itself a sound prune. Diagnostic output:
`bloodsun-core-opt/build/scratch/bloodsun/pay_refine_shape/diag2.{out,err}`.

A scratch-only replacement of the refiner's `std::set<int>` of tapped card
numbers with a unique vector preserved the same T7/digest/work count, but
used 183.432 CPU seconds versus the sequential unchanged control's 182.297.
The difference is small and in the wrong direction; it was reverted. The
paired files are `pay_refine_shape/vector.{out,err}` in the isolated checkout
and `narrow_burgeoning_ab/control_vector_ab.{out,err}` in this checkout.

An isolated package-X counter on the same full-search replay preserved its
T7 result, play digest, and 3,159,633 units. Of 1,501,885 ordinary
rank-lex package emissions (priority packages excluded), X=1–3 made
817,375 (54.4%), X=4–5 made 337,052 (22.4%), and X=6–14 made 347,458
(23.1%). X=7–14 alone made 245,745 (16.4%). This explains why a rule
limited to wide X=6+ packages cannot solve the cost gate by itself: most
emissions on this heavy full-bottoming game are smaller X. The histogram
does not assign downstream search cost to each X. Scratch diagnostic:
`bloodsun-core-opt/build/scratch/bloodsun/pay_refine_shape/xprofile.{out,err}`.

### Contextual Revelation recovery probe

A default-off scratch rule refused X≥5 packages that lacked Revelation, Warp,
or Emrakul when no alternate tutor, Warp, Emrakul, or second Revelation was held.
It preserved the known five-big-land-plus-Warp T3 line. On the full-bottoming
seed-2018/index-16 cost sentinel, the T7 result and digest were unchanged, but
work fell only 3,159,633→3,146,062 units (0.43%). CPU rose from the earlier
184.6 seconds to 200.2 seconds, though this comparison spans contention and
builds. This rule is insufficient for the gate; the scratch code was removed.
The next package experiment must cover the numerous X≤5 packages and choose
targets from the hand/board's missing roles, retaining alternate tutor and
extra-turn routes. Any moved wins need correctly seeded blind attribution;
clairvoyant changes are reported separately from real blind delays.

### Tailored Revelation package trial

An isolated default-off trial promoted one complete missing-role package per
useful X and omitted ordinary packages at X when that package was valid.
It used active Sun, Revelation access, playable big lands, Fastbond/Exploration,
Warp, and Emrakul as the role order. A color-aware land choice repaired saved
seed 12: its X=2 setup needs two Lotus Vales for held Warps, not colorless
Scorched Ruins. All 12 saved first-winning-turn handoffs then matched.

The broad version took the full-bottoming seed-2018/index-16 sentinel from
3,159,633 to 627,934 units and T7 to T5. Across 30 true two-head games it
used 16,921,078 versus the **matching full-bottoming** control's 19,938,476
units (the earlier 5,737,679 baseline was from different bottoming settings).
Five normal win turns moved later and three earlier. Correctly seeded blind
replays found a real T7→T8 delay at index 29: its T6 X=2 needed two Ruins to
fund X=9 on T7; the trial fetched Fastbond and Warp too early. A small-X
mana-setup rule restored blind T7 and kept all 12 references.

That rule's 30-game two-head result was 18,289,486 units versus 19,938,476
(8.3% less), but the two ordinary 50-game rows combined were only
58,360,668→54,362,379 units (6.9% less) while process CPU rose from
2,973,618 to 4,265,209 ms. Blind checks found real losses: seed 2002/index 33
T2→T3 (a colored Lotus alongside Ruins was needed for a same-turn replacement
Revelation), seed 3003/index 23 T5→unwon by T8, and index 42 T5→T6 (both
changed earlier setup tutor choices). Other measured normal-search delays in
the two-head row reversed or vanished under blind replay; those are recorded
as clairvoyance artifacts, not blockers.

Restricting the trial to an active-Sun current decision round and retaining
ordinary packages when Emrakul was held restored all three blind sentinels
with the control digests. All 12 references still matched. It lost the cost
benefit: 19,901,034 versus 19,938,476 two-head units (0.19% less), with one
earlier and three later normal win turns. The hard restriction is **not
adopted**. The next design is a coverage-preserving tailored front with
ordinary packages deferred to later waves, so difficult states can recover
without spending on every package immediately. Raw runs and traces are under
`bloodsun-core-opt/build/scratch/bloodsun/pay_refine_shape/tailored_*`.

A separate default-off coverage-preserving wave-front trial put validated
priority packages in wave zero and shifted ordinary packages for that X one
wave later. It kept all 12 first-winning-turn references, but the full-bottoming
seed-2018/index-16 sentinel consumed 3,160,029 units versus 3,159,633 control
and 183.1 versus about 184.6 core seconds, with the same T7 win. This order
change alone gives no useful cost headroom and is withdrawn. Its raw run is
`bloodsun-core-opt/build/scratch/bloodsun/pay_refine_shape/front_*`.

### Ulamog cast branch probe

A default-off scratch prune of autonomous Ulamog casts saved 870,019 units
(27.5%) on the full-bottoming seed-2018/index-16 heavy game, with the same
T7 result and play digest. On the 30-game true two-head row, all win turns
matched and CPU fell from 1,068.4 to 592.0 core seconds. On the two 50-game
ordinary depth-5 rows, the seed-2002 arm had one earlier and no later win;
the seed-3003 arm had five later wins. Paired blind replays isolated two real
losses, indices 20 and 32: both controls cast a held Ulamog and won on T6;
both cut arms missed a win by T8. The other three normal delays were not
blind losses. This broad prune is rejected. Its large cost gain warrants a
state-aware version that keeps Ulamog when it can be the two-attack finisher;
that refinement still needs evidence. Raw runs: isolated checkout
`pay_refine_shape/ulamog{,30,100,blind5,blind2}*` and this checkout's
`narrow_burgeoning_ab/ulamog_blind{5,2}_control*`.

The refined scratch arm cuts only autonomous casts of a held Ulamog while the
opponent is above 20 life. It does not alter Revelation targets or packages.
At 20 life or less, the two-attack finisher remains available. All 12 saved
first-winning-turn references passed. On an independent 70-game true two-head
row (seed 5100), work fell from 65,453,866 to 37,465,932 units (42.8%) and
CPU from 3,492,219 to 2,793,930 ms (20.0%). Sixty-five games had identical
win turns; four won earlier and one normal-search result moved from T5 to T7.
Paired blind replay of that delay, index 45, gave the same unwon-by-T8 result
and digest for both arms. On the heavy full-bottoming game, the T7 win and
digest matched while work fell from 3,159,633 to 2,278,189 units (27.9%).
This remains default off in the scratch checkout; it has not been adopted.
Raw runs: `pay_refine_shape/ulamog70_refined*`, `ulamog_blind45*`, and
`ulamog_refined_heavy*`; control: `narrow_burgeoning_ab/ulamog70_control*`.

### Payment refinement memo capacity probe

The heavy game's 8,192-entry payment-refinement memo recorded 750,799 hits
and 226,261 fresh searches; these refinements took 92.8 core seconds of the
184.7-second run. In an isolated 32,768-entry capacity probe, the same T7
win, digest and 3,159,633 work units had 800,042 hits and 177,018 fresh
searches. Refinement time fell to 85.4 core seconds; total CPU was 180.8
seconds. This is a modest gain on one game under contention and does not
address the 3× gate. The larger cap remains experimental. Raw run:
`pay_refine_shape/refine_cap32_heavy.{out,err}`.

### Exact Revelation class lookup probe (2026-11-24)

An isolated scratch change replaced the linear class-key lookup in
`BuildClasses` with an `unordered_map`, preserving first-seen class order and
the complete package set. The true two-head, full-search-bottoming seed
2018/index 16 replay remained T7 with digest `4f98d6fc6967aaa8` and
3,159,633 deterministic work units. The first old-binary run took 219.06
process CPU seconds; the new-binary run took 184.03. A second old-binary run
immediately afterward took 184.11 seconds, showing that the apparent gain was
machine variation rather than the lookup change. The scratch change was
reverted. Raw paired output is under `build/scratch/bloodsun/class_lookup_probe/` as
`baseline`, `variant`, and `control2` `.out`/`.err` files. No gate headroom
was claimed from this probe.

### Refined Ulamog cast guard: disjoint 100-game screen (2026-11-24)

The default-off scratch guard that omits autonomous casts of held Ulamog while
the opponent is above 20 life was checked on 100 fresh true two-head games
(seed 6200, depth 5/budget 20, full play-search bottoming). Both arms used the
same Release binary and profile. Deterministic work fell
81,383,558→59,083,586 units (−27.4%); process CPU fell
6,967,029→5,157,478 ms (−26.0%). Mean loss-penalized win score moved
5.47→5.43. Four normal seeded games won earlier, one won later (index 90,
T7→T8), and 95 matched. Three heavy games (indices 10, 13, 31) supplied
15.78 million of the 22.30 million units saved. Index 30 was costlier under
the guard (2,209,780→2,603,811 units) but retained its T8 win and play
digest.

Correctly indexed shuffle-decoupled probes of index 90 used independent
executor/search shuffle salts (0/7777 and 5555/3333). Both arms won T7 in
both probes, but their play digests differed. These probes test only later
shuffles. A separate full blind replay (`MTG_SEARCH_BLIND_UNKNOWN=1`, salt 1)
gave **T7 and identical play digest** in both arms, using 3,308,086 versus
1,834,164 units. Thus the normal seeded delay did not persist in the proper
blind replay. Raw batch, per-game `.wins`/`.units`, shuffle-decoupled probes,
and blind pair:
`build/scratch/bloodsun/ulamog_holdout100/`.

A 2026-11-24 refinement applied that guard only to decisions rooted after
turn one. The eight earlier blind-delay controls reproduced their saved
turns/digests exactly, but the refined guard still delayed six of eight:
index 31 T5→T7, 38 T6→T8, 49 T7→unwon by T8, 66 T6→T7,
68 T5→unwon, and 92 T6→unwon. Full action traces locate the first
differences on turns 3, 5, 5, 4, 4, and 2 respectively. In index 38 the
control *casts Ulamog on turn five*; excluding it removes a real finisher.
Index 49 first diverges in a turn-five X=2 Revelation package, which takes
replacement Revelation plus Ruins in control versus two Ruins under the
guard. A later root-turn threshold would preserve these lines only by
abandoning the early cost savings. The refinement was withdrawn. Raw paired
screens and traces: `bloodsun-core-opt/build/scratch/bloodsun/ulamog_root_guard_probe/`.

The full **known-respecting blind** 100-game pair (same manifest, blind salt 1)
ruled out adoption. Control used 79,285,048 deterministic units and scored
6.42 loss-penalized turns; the guard used 59,403,153 units (25.1% fewer) but
scored 6.49. Control→guard blind delays included index 25 T4→unwon by T8,
31 T5→T7, 38 T6→T8, 39 T6→T7, 49 T7→unwon, 66 T6→T7,
68 T5→unwon, and 92 T6→unwon. There were also earlier wins, so the
aggregate score masks substantial per-game changes. Index 90 matched T7 and
play digest, as in the isolated correct blind replay. In index 25's exact
trace, the guard changes the *turn-one* choice from Exploration plus a land
to passing; the control later wins through the Revelation/extra-turn chain on
turn four. The control casts Ulamog only after the opponent is at 15 life, so
its direct cast was still admitted by the guard. Its removal from earlier
search continuations had changed the setup evaluation. A life-only guard is
not quality safe; leave it default off. Raw full blind rows and the index-25
trace are under `build/scratch/bloodsun/ulamog_holdout100/`.

### Active-Sun X=6 priority probe (2026-11-24)

A default-off scratch ordering arm promoted the complete six-card package
(replacement Revelation, Fastbond, two Lotuses, Time Warp, Emrakul) when Blood
Sun was active, a land drop remained, the board could pay X=6, and recurring
board mana plus the Lotuses could cast Emrakul on an extra turn. It kept all
ordinary packages available. The clean full-search-bottoming seed 2018/index
16 replay was byte-identical: T7, digest `4f98d6fc6967aaa8`, 3,159,633
units in both arms. A paired 30-game true two-head screen (seed 6200) kept
every win turn and scored 5.20 in both arms. Work changed
33,624,831→33,600,342 units (0.07% less); only indices 3, 5, and 8 changed
play digest. The useful condition is too rare to address the cost gate, so the
arm was withdrawn. Raw data: `build/scratch/bloodsun/x6_priority_probe/`.

### Missing-Sun wide-package probe (2026-11-24)

A default-off scratch rule refused X≥5 Revelation packages without Blood Sun
when Sun was absent from hand and board, Sun was fetchable, Emrakul was not
held, and current mana was below 20. This was intended to remove speculative
setup packages that leave the required enabler missing. On the clean full
bottoming seed 2018/index 16, T7, digest, and 3,159,633 units were identical.
The 30-game true two-head screen kept every play digest and win turn; work
changed only 33,624,831→33,624,501 units. The heavy T2 roots start without
Sun, but the identical work suggests their package fan occurs mostly after
Sun is already available in hypothetical continuations. The rule was
withdrawn; its raw data are under
`build/scratch/bloodsun/x6_priority_probe/require_sun_*`.

### Payment-refinement memo capacity probe (2026-11-24)

A scratch-only, default-8,192 numeric capacity lever tested retaining more
exact payment-refinement results per game. On the full-bottoming seed
2018/index 16 sentinel, a 262,144-entry cap kept T7, play digest, and
3,159,633 deterministic units identical. Memo misses fell 226,261→131,363,
and paired process CPU fell 186.06→161.12 seconds (13.4%). The 131,072,
262,144, and 524,288 caps all took about 161 core seconds, so the larger
capacity bought no further speed on this game. A blind singleton replay with
memo-hit verification recomputed 14,854 hits with zero mismatches and kept its
T4 win.

A same-binary paired 30-game true two-head row (seed 6200, full play-search
bottoming) kept **every** win turn, play digest, and per-game work count;
total units remained 33,624,831. Process user CPU fell 1,447.40→1,366.51
seconds (5.6%), memo misses fell 1,562,011→1,065,352, and measured peak RSS
rose 1,514,496→1,544,800 KB (about 30 MB). This is a credible exact CPU
optimization candidate, but it leaves the deck well above the 3× Hinata gate.
After the cross-deck screen below, a 262,144-entry default was adopted in
`fcecf04e7`, with `MTG_LEGACY_PAY_REFINE_MEMO_CAP=1` restoring 8,192. The
rebuilt branch matched all 12 saved Blood Sun first-turn references and the
243-case smoke suite with zero changed play digests or win turns. Raw pairs:
`build/scratch/bloodsun/refine_memo_cap_probe/`.

A same-binary cross-deck check ran six games each of Hinata (its value-play
depth 5/budget 30), Five Colour (depth 7/budget 40), and Maze's End (depth
5/budget 20). The 8,192- and 262,144-entry arms had identical per-game win
turns, digests, and deterministic units in all 18 games. Both made 12,939
fresh refinement searches, so none of these games stressed the old cap; peak
process RSS was 327,800 versus 330,776 KB. This is a compatibility and memory
screen, not evidence of a speed gain outside Blood Sun. Raw manifest and
per-game files: `build/scratch/bloodsun/refine_memo_cap_probe/crossdeck*`.

A further 30-game true two-head run at 131,072 entries also kept every win
turn, digest, and the same 33,624,831 units. It made 1,080,637 fresh
refinements, versus 1,065,352 at 262,144 entries; the small remaining miss
gap supports testing 262,144 as the final cap. The process CPU numbers across
these two batches came from different builds and host conditions and are not
used as a speed comparison. Raw row:
`build/scratch/bloodsun/refine_memo_cap_probe/cap131k_30/`.

### Revelation package contexts and Fastbond-available X=5 front (2026-11-24)

A print-only package histogram on the full-bottoming seed 2018/index 16 game
confirmed that the largest emitted groups have Sun active, Fastbond in hand or
on board, no held Warp or Emrakul, and an open land drop: 334,912 packages at
X=1–3, 205,346 at X=4–5, and 300,654 at X≥6. The 30-game true two-head
histogram showed a different broader bottleneck: with Sun active and
Fastbond *missing*, no held Warp/Emrakul and an open drop, it emitted
2,227,864 packages at X=1–3, 1,692,709 at X=4–5, and 2,021,360 at X≥6.
Both diagnostic runs preserved the prior play digest and units. Raw output:
`build/scratch/bloodsun/refine_memo_cap_probe/context{_heavy,30}.*`.

A scratch ordering arm promoted the X=5 package of replacement
Revelation, two Lotuses, Time Warp, and Emrakul when Sun and Fastbond were
already available, the board could pay X=5, and its recurring mana plus the
Lotuses could reach Emrakul. The ordinary packages remain reachable. On the
full-bottoming seed 2018/index 16 game it found a T6 win instead of T7,
using 3,156,896 versus 3,159,633 units. The **proper blind** pair (unknown
library order rerandomized while preserving known positions) also won T6
instead of T7, with 1,199,096 versus 1,199,464 units. All 12 saved
first-winning-turn reference handoffs passed. A 30-game ordinary true
two-head pair kept all win turns and changed one play digest; work changed
33,624,831→33,624,885 units. A 100-game blind holdout (seed 6200) kept all
win turns; five play digests changed and work changed
79,285,048→79,283,299 units. This is a supported go-off quality improvement,
with negligible cost effect. It was adopted on `bloodsun-analysis` in
`33be654f6` with a legacy hatch. The rebuilt branch matched all 12 saved
first-turn references, and its 243-case smoke suite passed with zero changed
play digests or win turns. Raw pairs: `build/scratch/bloodsun/x5_held_fb_probe/`.

A missing-Fastbond X≥6 prune was also screened. It required a package to
include Fastbond only with Sun active, an open land drop, life above four,
at least two big lands in hand/package, no alternate drop maker or held
Warp/Emrakul/second Revelation, and recurring board mana below 15. All 12
saved first-turn references passed. The heavy game and its package histogram
were unchanged. In 30 true two-head games, all win turns and digests matched;
work changed just 33,624,831→33,624,521 units. The dominant Sun-active,
Fastbond-missing X≥6 histogram row fell only 2,021,360→2,020,155 emissions.
Most wide-package work occurs with enough board mana that Fastbond is not
necessarily needed. The arm was withdrawn. Raw runs:
`build/scratch/bloodsun/require_fb_wide_probe/`.

### High-mana X=5 without Fastbond (2026-11-24)

A separate default-off scratch ordering arm promotes a complete X=5 package
of replacement Revelation, two Lotuses, Time Warp, and Emrakul when Blood Sun
is active, Fastbond is unavailable, an ordinary land drop remains, and the
untapped and recurring board each supply at least 12 mana. Its proposed line
uses the first Lotus to cast Warp, then the second drop on the extra turn to
reach Emrakul; the replacement Revelation can fetch another Warp for the
second attack. Ordinary packages remain reachable. All 12 saved first-turn
references passed. In 30 true two-head games with the priority confined to
the current decision turn, every win turn and digest matched; work changed
33,624,831→33,624,841 units. The current-turn-only form does not address the
expensive hypothetical continuation states. A follow-up screen admitted the
same complete package in those states, leaving the speculative setup
priorities confined to the root round. All 12 references still matched. In
30 true two-head games, win turns stayed fixed, work fell
33,624,831→33,088,738 units (1.6%), and only two play digests changed. The
known heavy full-bottoming game stayed exactly T7, digest
`4f98d6fc6967aaa8`, 3,159,633 units. Proper blind replays of both changed
digest games were byte-identical between arms, so those ordinary changes were
clairvoyance effects. Almost the entire cost saving came from one game
(index 3, 4,626,583→4,120,969 units), and the broader gain is too small for
the gate. The arm was withdrawn. Raw runs:
`build/scratch/bloodsun/x5_no_fb_probe/` and
`build/scratch/bloodsun/x5_no_fb_future_probe/`.

### Revelation plan-cache side-effect probe (2026-11-24)

The ordinary plan-enumeration memo bypasses every state with Diabolic
Revelation in hand because a cache hit would lose the package-wave pending
flag. A default-off scratch arm stores and replays that flag and the number
of admitted packages. It still bypasses later Revelation waves and any
enumeration entered while the pending flag is set. The full-bottoming seed
2018/index 16 baseline recorded 2,441 plan-cache hits, 18,943 misses, and
8,539 bypasses in the catch-all category; another 213,619 bypasses were
inside breakpoint derivations, which already have their own cache. The
Revelation gap is therefore smaller than the whole continuation workload.

On the package-heavy single-head seed 2002/index 0 game, the scratch arm
kept T3, digest `8d5a0ecf2d693e34`, and 276,306 deterministic units.
The baseline had zero enumeration-memo hits; the arm had 386 hits, all
recomputed by `MTG_ENUM_MEMO_VERIFY=1` with zero mismatches. All 12 saved
first-turn references also matched with the arm and verifier enabled. The
full-bottoming seed 2018/index 16 replay kept T7, digest
`4f98d6fc6967aaa8`, and 3,159,633 units while raising plan-cache hits
2,441→2,625. Its CPU time fell 570.875→427.126 seconds across different
contention windows, so that ratio is not a reliable speed estimate. A
same-binary 30-game true two-head pair kept every per-game `.wins` record
byte-identical and the aggregate T5.20/digest/33,624,831 units. Process CPU
fell 1,296.537→1,274.863 seconds (1.7%) in that pair. A further scratch
arm tested later-wave caching with the wave number folded into the key;
the wave-0-only gain is too small to address the suite gate. In the package-
heavy single-head check, the later-wave arm retained the same 386 hits,
T3/digest/276,306 units, and zero verifier mismatches; it added no reusable
hit and was withdrawn. Raw
files: `bloodsun-core-opt/build/scratch/bloodsun/rev_enum_memo_probe/`.

The breakpoint continuation cache's separate read-only probe on that same
heavy game kept T7/digest/units and recorded 744,821 hits, 212,789 misses,
and 25 wholesale clears at its default 8,192-entry cap. A 65,536-entry
capacity arm separated count-cap churn from distinct states: clears fell
25→2 and fresh derivations 212,789→194,334, but paired process CPU stayed
212.723→212.953 seconds and observed mid-run RSS roughly doubled
(about 347 versus 183 MB). T7, digest, and 3,159,633 units
were identical. This 8.7% miss reduction is not a useful speed gain, so the
8,192-entry default stands. Raw pair:
`bloodsun-core-opt/build/scratch/bloodsun/rev_enum_memo_probe/bp_cache_diag.*`
and `bp_cap65k.*`.

### Current full-settings admission check (2026-11-24)

At `6732fe96c`, after adopting the complete Fastbond-available X=5 package
front and the larger exact payment-refinement memo, a manually pooled
same-batch check ran all eight provisional Blood Sun/Hinata searched rows at
full play and full bottoming settings. It used 24 threads and measured process
CPU, not wall time. The worst Blood Sun shape was true two-head depth 5 /
budget 20: 1,322,356 core ms / 30 games = **44,078.53 core ms/game**.
Hinata's worst pooled shape was ordinary depth 5 / budget 30:
(913,009 + 1,369,893) core ms / 300 games = **7,609.67 core ms/game**.
The ratio is **5.79x**, still above the pinned **3x** admission limit.
Blood Sun's two ordinary depth-5 rows pooled to 39,750.74 core ms/game.
This is a manual cost check with the provisional case manifest; it is not a
new official suite admission verdict. The earlier 6.65x official check used a
different run, and the two ratios should not be read as a causal speedup.
Raw manifest and batch log: `build/scratch/bloodsun/current_full_gate/`.
Mulligan profile generation remains stopped until a full-settings check
actually meets the bar.

### Layered payment-refinement suffix-bound probes (2026-11-24)

In the isolated checkout, a default-off exact branch bound precomputed the
largest possible coloured-pip contribution of the remaining sources within
the layered refiner's remaining tap slots. It only prunes a DFS branch when
even that optimistic sum misses a required pip. All 12 first-winning-turn
references matched. A same-binary single-head seed 2002/index 0 pair kept
T3, digest `8d5a0ecf2d693e34`, and 276,306 work units; process CPU changed
7.799→7.686 seconds. The corrected true two-head seed 2018/index 16 pair
kept T7, digest `4f98d6fc6967aaa8`, and 3,159,633 units; CPU changed
159.785→155.993 seconds (2.4%). That is too small to close the admission
gap. Raw files: `bloodsun-core-opt/build/scratch/bloodsun/suffix_pips_probe/`.

A second default-off exact branch bound summed the largest total mana yields
of the remaining tap slots. It kept both paired sample outcomes, digests, and
work units unchanged, and matched all 12 references. The single-head CPU
changed 7.616→7.563 seconds; the corrected heavy two-head CPU changed
157.188→155.230 seconds (1.2%). Both suffix bounds were therefore rejected
as gate solutions; their preprocessing and DFS checks earn only small net
savings on this deck.

### Root extra-turn chain proof probe (2026-11-24)

A default-off scratch probe reused the existing verified extra-turn chain
trial for Blood Sun only when Sun was active, Revelation X=6 was exactly
payable, and the visible inventory contained two Lotuses, Time Warp,
Emrakul, and a land-drop enabler. The small seed 2002/index 0 game stayed
T3/digest/276,306 units and never entered the trial. All 12 saved first-turn
references matched. The corrected heavy true two-head seed 2018/index 16
also stayed T7/digest/3,159,633 units. It entered the trial only once, at
T7: that trial did not win and cost 4,001,481 priced ns (2 process ms).
The heavy game's main cost is in speculative search nodes and bottoming
rollouts, outside this committed-root hook. This placement cannot address
the admission gap, so the probe remains unshipped. Raw files:
`bloodsun-core-opt/build/scratch/bloodsun/chain_trial_probe/`.

### Narrow first Revelation package wave (2026-11-24)

An isolated default-off arm changes the first ordinary rank-lex package wave
from four to one package per X when Blood Sun is active and X can reach six.
Later waves still enumerate every package, so the experiment changes the
search order and the work admitted by a finite budget, not the unlimited
package set. It matches all 12 saved first-winning-turn references. A paired
single-head seed 2002/index 0 replay kept T3 and its play digest while cutting
work 276,306→212,145 units (23.2%). The heavy true two-head seed 2018/index
16 stayed T7 with the same digest and approximately the same work
(3,159,633→3,168,409 units); its expensive turn-two setup roots do not yet
have Blood Sun active.

In an ordinary 30-game true two-head pair (seed 6200), work fell
33,624,831→26,388,298 units (21.5%). Three seeded win turns moved later,
but each corresponding **proper blind** singleton replay gave exactly the
same win turn and play digest in both arms. Those three are seeded future-draw
effects. A disjoint proper blind 30-game holdout (seed 6300) overturned the
apparent quality safety: work fell only 18,518,296→17,825,357 units (3.7%),
and four genuine wins moved T5→T7, T4→T7, T4→T6, and T3→T5. Four same-seed
singleton replays reproduced those losses with the same per-game `.wins`
records. The rule is **rejected**.

Game traces localize the failure. Three affected games choose a different
land/acceleration setup before Blood Sun is active because future speculative
Sun states receive a different search order. The fourth matches its early
setup and X=3 Fastbond/Field/Warp bridge, then misses the X=6 package of
Emrakul and five big lands during its extra-turn chain. Narrowing the first
wave is not a valid generic cost shortcut. A root-Sun-only variant restored
the T5 and one T4 sentinel, but still moved another T4→T7 by changing a
London-mulligan bottom (Copperline Gorge→Lotus Vale), and it still moved the
T3→T5 extra-turn-chain sentinel. It too is rejected. A follow-up experiment
keeps the original four first-wave packages per X and instead makes later
waves smaller. That later-wave arm preserved three of the four blind sentinel
win turns and digests, but it still changed the same mulligan bottom and
moved T4→T7. Its singleton work increased 446,468→510,419 units on that
case, so it is also rejected as a gate candidate. Raw files:
`bloodsun-core-opt/build/scratch/bloodsun/k0_one_probe/`.

### Ulamog opponent-target-only scratch screen (2026-11-24)

A default-off scratch prune keeps every opposing permanent target for Ulamog,
the Ceaseless Hunger, but omits self-targets when at least two opposing
permanents are legal. It is limited to autonomous Blood Sun player turns;
human targeting remains complete. The Blood Sun board's lands, optional land
drop enablers, and attackers are normally beneficial, so spending Ulamog's
mandatory exile on them is a poor line. This remains a quality-screened
heuristic rather than a proven global state equivalence.

On the full-bottoming true two-head seed 2018/index 16 sentinel, the arm found
T6 instead of T7 and cut work 3,159,633→2,756,111 units (12.8%). A proper
blind replay also found T6 instead of T7 and cut work
1,199,464→770,804 units (35.7%). All 12 saved first-winning-turn references
still matched. A disjoint proper blind 30-game two-head holdout had three
earlier and no later wins; work fell 18,519,301→16,262,022 units (12.2%).
Eight previously identified blind losses from the broad Ulamog **cast** prune
all kept their control win turns under this target-only arm.

On the separate proper blind 100-game two-head holdout, six wins moved earlier
and none later; 90 games had identical win turns and digests, four changed line
at the same win turn. Work fell 79,285,048→65,457,057 units (17.4%). The
old control's process CPU was 6,807,409 ms versus 4,844,653 ms for the new
arm, but the control predates the compact payment key, so the CPU difference
cannot be assigned solely to this target prune. Raw files:
`bloodsun-core-opt/build/scratch/bloodsun/wide_redflag_probe/` and the saved
control under `build/scratch/bloodsun/ulamog_holdout100/`.

A same-binary, full-bottoming **blind** ordinary 100-game pair (50 each at
seeds 2002 and 3003) saved 68,893,107→58,458,388 deterministic units
(15.1%) and found one earlier win, but **two later wins**: seed 2044/index 42
T6→T7 and seed 2051/index 49 T7→T8. The kept hands were identical. Direct
traces show both divergences before an Ulamog cast: index 42 put a Golgari Rot
Farm in place of Copperline Gorge on T4, bouncing Blooming Marsh and leaving
one fewer land for its T6 Revelation; index 49 skipped a playable Fastbond on
T5, delaying the land-chain setup. These are real blind-search misses, not
clairvoyant reference artifacts. The broad target prune remains **off**. A
same-decision-turn guard, analogous to the existing Revelation X scope, keeps
the later hypothetical lines that influence setup. Both blind sentinel replays
then recovered their control win turn and exact action sequence, and all 12
first-winning-turn references passed. The paired 100-game ordinary batch kept
all 100 win turns and digests, but saved only 68,893,107→68,828,101 units
(0.094%). The heavy two-head sentinel stayed T7 and saved just 283 of
3,159,633 units. This strict guard is not a useful gate solution.

A less restrictive guard allows pruning on later hypothetical turns if the
current decision root already has Blood Sun active. It still preserves both
ordinary blind sentinel win turns and all 12 references. The heavy two-head
sentinel now finds T6 instead of T7 and uses 2,981,879 units (5.6% below the
full-target control). A paired 100-game ordinary blind screen kept all win
turns, changed two same-turn lines, and saved 68,893,107→67,091,604 units
(2.6%). The separate 100-game two-head blind holdout had two earlier wins,
no later wins, and two same-turn line changes; work fell
79,285,048→76,078,861 units (4.0%). This guard is promoted under
`MTG_BLOODSUN_ULAMOG_OPP_ONLY` with a legacy-off switch. It remains well short
of the 3x cost gate. Single-game traces:
`opp_only_ordinary100_traces/` and `opp_only_same_turn_traces/` under the
scratch path.

The rebuilt main checkout passed all 12 saved first-winning-turn references.
Its two ordinary blind sentinels reproduced the isolated guarded traces
exactly, including T6 on seed 2044/index 42 and T7 on seed 2051/index 49.
The rebuilt heavy two-head seed 2018/index 16 replay found T6 and charged
2,981,258 deterministic units. The full repository smoke gate passed
**243/243** rows with zero searched-depth slowdowns or play changes. This is
not a new full-settings Hinata cost verdict. Rebuilt logs are under
`build/scratch/bloodsun/opp_only_root_sun_{refs,42,49,heavy,smoke}_main.*`.

An independent default-off exact payment-refinement probe skipped a one-tap
City of Brass payment when the pre-payment floating pool lacked enough total
mana to pay the bill without that City. On the small seed-2002/index-0 game,
4,793 of 97,193 refinement triggers met the condition; the win and 16,053
successful refinements were unchanged. On the heavy two-head seed-2018/index-16
game, only 6,956 of 977,060 triggers met it (0.7%); the T7 result, 3,159,633
work units, and 749 successful refinements were unchanged. Instrumented refine
CPU did not improve. This branch is too narrow for the gate and remains
unshipped. Raw `city_single_{small,heavy}_{0,1}.*` files are under the scratch
probe path.

A second isolated payment diagnostic grouped exact-memo misses by the ordered
board's card names instead of physical card numbers, without reusing any
result. At the shipped 262,144-entry memo limit, it saw 57 potential duplicate
misses among 10,840 in the small game and 5,227 among 91,507 in the heavy
two-head game. None of the recomputed answers disagreed, but a sound reusable
key would also have to handle attachments and every source-specific context.
The 8,192-entry scratch default had overstated the heavy opportunity at
79,690 of 166,014 misses; the shipped-limit measurement supersedes it.
This diagnostic does not offer enough headroom to justify a new secondary
memo yet.

A separate one-mana-land exhaustion proof found 18,782 eligible spent-only
refinements in the small game and 7,040 in the heavy game, with zero successful
refinements in either eligible set. The default-off scratch skip preserved the
small game's T3 result and reported cache counters; paired process CPU was 7.41→7.24
seconds. Its premise covers only 0.7% of the heavy game's 977,060 refinement
triggers, so it is too narrow for the cost gate and remains unshipped. Raw
`pay_diag_{small,heavy}_maincap.*` and `one_unit_ab_small_{off,on}.*` files are
under the scratch probe path.

Three exact go-off-ranker micro-optimizations were screened separately in the
isolated checkout. A late return before the turn-mana and second land scan
kept the small and heavy game traces and the heavy work units, with process user CPU
7.35→7.21 and 128.79→131.37 seconds; the latter arm overlapped a compile, so
the pair does not establish a gain. A view-based Revelation-package parser
avoided vector/string allocations and card database lookups for known names;
it kept both traces and heavy units, but CPU moved 7.33→7.43 and
127.55→127.99 seconds. A stronger early return for ordinary plans with no
extra turn or Revelation package kept both traces and heavy units; CPU moved
7.21→7.29 and 128.89→128.09 seconds. None gives meaningful headroom against
the 3x gate, so all remain scratch-only. Raw `gooff_fast_*`,
`gooff_pkg_view_*`, and `gooff_fast2_*` pairs are under the scratch probe path.

### Speculative X=6 witness-front probe (2026-11-24)

A separate default-off arm promotes an active-Sun X=6 package containing
replacement Revelation, Fastbond, two Lotuses, Warp, and Emrakul when the
visible mana, life, and library inventory support that bridge. A validated
priority package gets its own first wave; a failed proof still reaches every
ordinary package in later waves. All 12 first-winning-turn references matched.
The paired heavy true two-head seed 2018/index 16 replay stayed T7 with the
same digest and 3,159,633 units in both arms (163.442→160.917 process CPU
seconds). The expensive turn-two roots lack Blood Sun, so this narrower
witness does not address their cost. Raw files:
`bloodsun-core-opt/build/scratch/bloodsun/witness_front_probe/`.

### Exact Revelation package-name encoder probe (2026-11-24)

An isolated default-off implementation sorts the package's concrete name
references once per Revelation state, then writes each package key directly
from the ranked class counts. The verifier recomputed the old key for every
package in the single-head seed 2002/index 0 run and found no mismatch.
Both arms kept its T3 result, play digest, and 276,306 work units; process
CPU moved 7.863→7.670 seconds (2.5%). The corrected heavy true two-head
seed 2018/index 16 pair also kept T7, digest, and 3,159,633 units; CPU
moved 154.962→154.365 seconds (0.4%). Package-key sorting is not the
dominant remaining cost. This arm is not a gate solution and stays in the
isolated checkout. Raw files:
`bloodsun-core-opt/build/scratch/bloodsun/fast_encode_probe/`.

### No-Sun X=7 complete-witness probe (2026-11-24)

A separate default-off speculative-state priority requires a Revelation X=7
payment while retaining {2}{R} for Blood Sun and {G} for Fastbond. It then
offers Sun, replacement Revelation, Fastbond, two Lotuses, Warp, and Emrakul,
subject to the ordinary class caps and a visible recurring-mana check. This
models the user's high-mana no-Sun bridge without assuming that every wide
package wins. A diagnostic on the corrected heavy true two-head seed
2018/index 16 game recorded **zero admitted X=7 witnesses**. The run kept
T7, digest `4f98d6fc6967aaa8`, and 3,159,633 units; CPU was 155.346
seconds versus the nearby default-off 154.962-second control. This exact
resource-complete front does not touch the measured bottleneck, so it stays
isolated. Raw file:
`bloodsun-core-opt/build/scratch/bloodsun/witness_front_probe/heavy7_on.*`.

### Payment-refiner verification memo container (2026-11-24)

The isolated default-off `MTG_PAY_REFINE_VM_HASH` arm uses a hash table for
the layered refiner's exact pick-key memo instead of an ordered tree. Paired
same-binary checks kept win turn, play digest, and deterministic work fixed:
the single-head package-heavy game used 7.679→7.600 process CPU seconds;
the full-bottoming heavy two-head game used 155.908→154.816 seconds (0.7%).
The container change is too small for the gate and remains isolated. Raw
files: `bloodsun-core-opt/build/scratch/bloodsun/fast_encode_probe/vmhash_*`.

The same memo's false results are not used to skip later verification, so an
isolated `MTG_PAY_REFINE_VM_TRUE_ONLY` arm stored only successful entries.
The small check kept T3/digest/276,306 units and used 7.745→7.733 process
CPU seconds. The heavy game kept T7/digest/3,159,633 units and used 155.734
CPU seconds, essentially the nearby 155.908-second control. Avoiding false
entry allocation is also negligible here. Raw files:
`bloodsun-core-opt/build/scratch/bloodsun/fast_encode_probe/vmtrue_*`.

### Ulamog late-plan ordering probe (2026-11-24)

The earlier hard Ulamog cast prune saved substantial work but caused real
blind losses. A default-off order-only arm therefore moved nonlethal Ulamog
plans to the back while the opponent was above 20 life; it kept every cast
available and let the existing go-off front override the demotion. The
corrected full-bottoming heavy two-head seed 2018/index 16 stayed T7 with
the same play digest, but work **rose** 3,159,633→3,161,832 units and process
CPU was essentially unchanged (157.381→157.152 seconds). The dominant cost
is paid before or regardless of that plan-order tier. The arm is not being
advanced to the blind quality screen. Raw pair:
`bloodsun-core-opt/build/scratch/bloodsun/ulamog_late_probe/heavy_*`.

### Heavy-game CPU sample and library-digest cache (2026-11-24)

`perf record` sampled the corrected full-play/full-bottoming true two-head
seed 2018/index 16 game (T7, digest `4f98d6fc6967aaa8`, 3,159,633 units,
157.024 process CPU seconds). A self-time report over 15,502 CPU-clock samples
put `BuildSimKeyBase` and its lambda at roughly 12.15% combined, `memmove`
at 5.65%, `operator new` at 4.67%, `CollectActions` at 2.14%, `GameState`
copy construction/assignment at 3.07%, and `FsOrderSig` at 1.94%. These are
**self** percentages; the allocation and memory-movement samples are not
assigned to callers. The DWARF inclusive report failed in this container's
`addr2line` reader, so no inclusive percentages are claimed. Raw sample:
`bloodsun-core-opt/build/scratch/bloodsun/profile_nov24/heavy.data` and
`self_nocall.txt`.

An isolated exact cache of the ordered library polynomial digest copied the
digest with the library, updated it algebraically on each draw, and
invalidated it on library reorders. The draw formula passed an independent
size-1-to-99 check. The scratch build required `Library` 32→40 bytes,
`Player` 216→224, and `GameState` 1728→1752. Both measured games kept their
win turn, play digest, and deterministic units: the small single-head game
used 7.576 process CPU seconds versus nearby controls around 7.6–7.8; the
heavy game used 155.980 versus nearby controls around 155–157. The CPU gain
is below measurement noise and does not justify extra per-state memory. The
change was withdrawn from scratch; it is not a gate candidate.

### Future-turn Revelation bridge screen (2026-11-24)

A default-off scratch arm promoted the five-card package of replacement
Revelation, two Lotuses, Time Warp, and Emrakul in speculative future turns
with Blood Sun and Fastbond already active. The ordinary package waves stayed
complete. It matched all 12 saved first-winning-turn references. The heavy
true two-head seed 2018/index 16 game improved T7→T5 and cut deterministic
work 3,159,633→1,522,762 units. In a proper blind replay that earlier win
disappeared, while T7 and the play digest matched and work fell
1,199,464→955,714 units (20.3%).

The disjoint proper blind 30-game holdout exposed the limitation: work rose
18,518,296→19,475,703 units (5.2%), with index 18 improving unwon→T8 and
index 19 improving T6→T5, but index 21 delaying T4→T7. A correctly indexed
singleton replay reproduced index 21 and showed its first divergence was
London bottoming: control bottomed Copperline Gorge, the arm bottomed Lotus
Vale. Counting a held Lotus in a tailored four-card bridge did not restore
the bottom or win turn. Restricting future priority to searches rooted on
turn two or later also left the bottom and T7 result. A stricter complete
bridge requiring exact Revelation payment and enough recurring mana, with
the partial future bridge removed, likewise left index 21 at T7. All these
variants remain isolated and default-off. The first arm is rejected for both
quality and aggregate cost; no full-settings gate or profile generation was
started. Raw logs and traces:
`bloodsun-core-opt/build/scratch/bloodsun/wide_redflag_probe/`.

### Exact Blood Sun payment-refinement memo key (2026-11-24)

`MTG_BLOODSUN_PAY_REFINE_BOARDKEY` uses the already folded ordered battlefield,
mana pools, life/energy, bill, and payer context as the Blood Sun payment memo's
board identity. The previous key also built the entire mid-turn state key for
each refine. The compact key applies only while the Blood Sun player (index
zero) is active; controlled opponent turns and other decks retain the full
key because their mana sources need not be the deck's lands. The legacy switch is
`MTG_LEGACY_BLOODSUN_PAY_REFINE_BOARDKEY=1`.

The same-binary heavy true two-head seed 2018/index 16 replay kept T7, play
digest `4f98d6fc6967aaa8`, and 3,159,633 deterministic units. Process CPU
fell from 156.831 to 127.836 seconds (18.5%); memo misses fell from 131,363
to 91,507. The small seed 2002/index 0 replay kept T3, its digest and 276,306
units, with CPU 7.780→7.300 seconds (6.2%). Exact memo verification found
zero differing recomputations in 86,353 small and 787,146 heavy cache hits.
All 12 saved first-winning-turn reference handoffs passed. A separate proper
blind 30-game two-head holdout had identical per-game win turns and digests to
the legacy key. Total work changed from 18,518,296 to 18,519,301 units
(0.005%). The full-settings cost gate is being measured separately; these
single-game results do not establish admission. Raw data is in
`bloodsun-core-opt/build/scratch/bloodsun/wide_redflag_probe/` and
`build/scratch/bloodsun/boardkey_full_gate/`.

The manual same-batch full-settings check completed 630 games on two workers.
All eight rows kept their saved play digests; Blood Sun's depth-three and
ordinary depth-five rows charged 0.009% and 0.042% more units, respectively,
while the other rows kept their work counts. Pooled by searched shape, Blood
Sun's worst was true two-head depth 5/budget 20 at **18,037.30 core ms/game**;
Hinata's worst was ordinary depth 5/budget 30 at **2,988.81 core ms/game**.
The ratio was **6.03x**, above the pinned 3x limit. This two-worker manual check
is not the suite's standard admission run; the previous 24-worker manual
check was 5.79x, and differing worker counts make their CPU figures unsuitable
for a causal speed comparison. The two-worker batch preceded the additional
own-turn-only safety gate on the compact key. Mulligan generation remains
stopped.

The experimental inline tap-set container did not help: the small replay used
7.787→7.782 CPU seconds, and the heavy replay stayed in the nearby 156–157
second control range. It remains default-off in the scratch checkout and is
not part of this change.

An isolated Ulamog cast-trigger target trial collapsed the target fan only
when every opposing permanent was a basic land. On the full-bottoming heavy
seed 2018/index 16 it kept T7, the digest, and 3,159,633 units, with paired
CPU 165.343→165.478 seconds: no gain. The condition rarely applied because
the opponent has real spell and land development, including nonbasic lands;
targeting different opponent lands can change its later plays. The broader
collapse is therefore not an exact prune. The scratch source was reverted.
Raw pair: `bloodsun-core-opt/build/scratch/bloodsun/wide_redflag_probe/oppbasics_heavy_{off,on}.*`.

The scratch checkout already contained a `MTG_BLOODSUN_REV_K0_ONE` trial that
admitted one ordinary package per X in the first Revelation wave on wide
active-Sun positions, retaining complete later waves. On a 30-game true
two-head row it cut work 33,624,831→26,388,298 units, but the mean win turn
slipped 5.20→5.43. The separate proper blind 30-game holdout slipped
6.23→6.43 while saving only 3.7% work. Correctly indexed blind singleton
replays included T5→T7 and T5→T8 delays. Narrowing the rule to a root with
Sun or changing later-wave growth still left a T5→T7 delay. This is a real
quality cost, so no K0 change is adopted. Raw pairs and traces are under
`bloodsun-core-opt/build/scratch/bloodsun/k0_one_probe/`.

### Missing-red Revelation package (2026-11-24)

When Blood Sun was absent and the hand and battlefield had no red source,
Revelation's target caps rejected City of Brass and Rakdos Carnarium even if
that same package fetched Blood Sun. The cap now admits one red source in a
Sun package, rejects a red-only package in this state, and places City (or
Rakdos if City is unavailable) immediately after Sun in the setup priority.
The package still has to pass exact payment and the searched continuation.
The change is default on, with `MTG_LEGACY_BLOODSUN_REV_SUN_RED_PACKAGE=1` as
the comparison switch. A unit fixture checks the emitted Sun+City package;
another checks setup ordering. All 12 saved first-winning-turn references
passed. Two paired proper blind 30-game true two-head screens (cap-only and
cap plus priority) kept all per-game wins and the play digest
`17b59b38c3b97465`; the latter used 18,519,301 deterministic units in
both arms. CPU timing was affected by contention and is not used as evidence
of speedup. Scratch raw data: `bloodsun-core-opt/build/scratch/bloodsun/sun_red_priority_blind30_*`.
The main checkout's Release unit run passed 4,130/4,130 tests and
3,667,095/3,667,095 assertions; its smoke tier passed 243/243 rows with
zero per-game play changes against committed ground truth.

### Future-state X threshold is not yet safe (2026-11-24)

The refined X selector saves work if it also runs in speculative later
positions, but that changes the choices priced during bottoming and setup.
An experimental restriction to future Blood-Sun-active positions with
fillable X≥6 cut the heavy true two-head seed 2018/index 16 from 3,159,633
to 2,945,739 units (6.8%), with its T7 and play digest unchanged. A proper
blind singleton for seed 910052/index 52 instead lost its T6 win by turn 8:
3,336,724→3,187,825 units, digest `ac41fac626f7b851`→`58512f85107d5a88`.
Raising the threshold to X≥7 and X≥8 kept it unwon by turn 8; X≥9 also
kept it unwon, with a different play digest. This is a reproducible quality
failure under blind search, not a seeded-information result. The threshold
arm remains default off in scratch. Raw singleton results:
`bloodsun-core-opt/build/scratch/bloodsun/future_x_train52_min{7,8,9}.*`.

### Fillable-X setup priority screen (2026-11-24)

The setup package builder currently receives the raw library-size X even if
the target caps can fill fewer cards. A default-off scratch arm passes the
maximum fillable X instead. A proper blind 30-game true two-head comparison
kept all 30 play traces, the digest `3c4aea1be99a702d`, and 13,347,675
deterministic units identical in both arms. Its targeted winning-state fixture
also won with the arm off, so it did not establish a search gap. The change
has no measured benefit on this screen and remains in scratch. Raw pair:
`bloodsun-core-opt/build/scratch/bloodsun/fillable_priority_{off,on}.*`.

### Narrow first Revelation tranche after the red-source fix (2026-11-24)

The earlier one-ordinary-package-per-X wave was revisited with the missing-red
Sun package enabled in both arms. In correctly indexed blind singleton replays
of the four earlier sensitive seeds, the broad arm still delayed seed
6321/index 21 from T4 to T5. Restricting the narrow first tranche to a
decision whose root already has Blood Sun restored T4 in all four cases. A
disjoint proper blind 30-game true two-head screen then kept every win turn,
but changed five play traces and saved only 13,347,675→13,316,378
deterministic units (0.23%). The heavy seed 2018/index 16 stayed T7 with the
same digest and saved only 3,159,633→3,155,854 units (0.12%). The remaining
gain is too small to address the 6.03x cost gate or justify the extra search
policy, so the root-limited arm remains default off in scratch. Raw pairs:
`bloodsun-core-opt/build/scratch/bloodsun/k0_red_known4_correct_*`,
`k0_red_root_blind30.*`, and `k0_red_heavy16_*`.

### Future-state X selector after missing-red package fix (2026-11-24)

The proper blind seed 910052/index 52 that rejected the future-state X prune
without the missing-red package wins T5 after that package fix, in both the
unpruned and X≥9 arms with the same play digest. The X≥6 arm also keeps that
T5 digest while reducing work 2,999,924→2,960,671 units. The earlier
rejection remains valid for the earlier code, but is no longer a counterexample
to the combined variant.

On a disjoint proper blind 30-game true two-head screen (seed 6400), every
win turn was unchanged at X≥6, X≥4, and X≥3. Deterministic work was
13,347,675 for the control, 12,477,298 at X≥6 (6.5% less), 11,846,133 at
X≥4 (11.25% less), and 11,842,678 at X≥3. The X≥3 gain over X≥4 is only
3,455 units, so X≥4 is the narrower candidate. Its 12 saved first-winning-turn
references all matched. The heavy seed 2018/index 16 kept T7 and digest
`4f98d6fc6967aaa8` at X≥6, with 3,159,633→2,945,739 units (6.8% less).
These unit reductions do not establish the 3x wall-clock gate; CPU checks
overlapped with different background loads. A disjoint 100-game screen of
X≥4 used one frozen binary for both arms: average win turn 5.57→5.55,
deterministic work 82,644,516→77,840,797 (5.8% less), four earlier wins and
two later wins. The delayed seed 6583/index 83 control tutored Time Warp on
T2 and then drew its missing Revelation from a T3 Blood Sun trigger; at
X≥6 that T3 line returns. The delayed seed 6589/index 89 control bottomed
the only Blood Sun in its seven-card mulligan draw, then drew another by T3.
Both earlier simulated wins depend on hidden draw order, so these two
delays are classified as clairvoyance-sensitive rather than visible-resource
counterexamples. A disjoint 100-game ordinary single-head holdout (seed
6600) then improved mean turn score 5.44→5.35, moved six wins earlier with
no later wins, and cut deterministic work 44,251,355→33,835,730 units
(23.5%). Both arms used the same frozen binary and full play/bottoming settings.
The X≥4 rule was ported as default on, with
`MTG_LEGACY_BLOODSUN_FUTURE_REFINED_X=1` restoring the former policy for
comparison. The rebuilt Release unit suite passed 4,130/4,130 cases and
3,667,095/3,667,095 assertions; all 12 saved first-winning-turn handoffs
matched. The complete Release smoke tier passed 243/243 rows with zero
per-game searched play changes or slowdowns. The full-settings cost check
follows.
Scratch data:
`bloodsun-core-opt/build/scratch/bloodsun/future_x_red_*` and
`future_x_holdout100_*` and `future_x_ordinary100_*`.

### Revelation package roles on the heavy game (2026-11-24)

A print-only scratch histogram counted 1,500,822 ordinary Revelation package
emissions on the full-bottoming heavy seed 2018/index 16. Blood Sun was active
in 64.0% of emissions. X=1–3 accounted for 817,347 (54.5%); X≥6 for
347,023 (23.1%). Fastbond was active or held in 94.6%. Among the X=1–3
packages, 243,452 with Sun absent and 156,383 with Sun active fetched only
3/4-mana lands among the tracked combo roles. These are setup candidates, so
their size alone does not prove they can be cut. The role mix explains why a
wide-X-only prune has limited leverage and directs the next package-ranking
check. Raw diagnostics:
`bloodsun-core-opt/build/scratch/bloodsun/heavy_rev_{context,small_roles}.err`.

A second default-off scratch arm reduced the ordinary Revelation first wave
from four packages to two when Blood Sun was active and max X≥6. With the
missing-red fix, it restored the earlier sensitive seed 6321/index 21 to T4,
but a disjoint 30-game true two-head screen delayed seed 6401/index 1 from
T3 to T4 and seed 6425/index 25 from T5 to T7. Its average win turn moved
5.13→5.23 while work fell 13,347,675→12,746,434 (4.5%). Seed 1's first
divergence was failing to cast an already-held Blood Sun on T2, a visible
setup loss. The narrower two-package arm remains scratch-only; its guard
needs further refinement before adoption. Raw screen:
`bloodsun-core-opt/build/scratch/bloodsun/k0_red_two_blind30.*`.

### Missing-role Revelation order screen (2026-11-24)

The ordinary rank-lex package order still puts big lands before Blood Sun and
replacement Revelation. A default-off scratch arm moved those two missing
roles ahead of lands without changing caps or the complete package set. On a
proper blind 30-game true two-head screen (seed 6400, full bottoming), the
broad order moved five wins earlier and two later, with work
13,347,675→13,045,611 units (2.3% less). The two delays came after Blood Sun
was already active; the new Revelation-first order missed viable same-turn
chains. Restricting the order to states without active Blood Sun restored
those wins, but moved seed 6404/index 4 from T4 to T5 by skipping a visible
turn-one Fastbond land sequence; one other win moved T7→T5. Work improved
only 13,347,675→13,315,602 units (0.24%). A third arm limited the new order
to the current decision turn and paired it with the accepted future-X rule.
On 30 proper blind true two-head games, work fell just
11,846,133→11,826,621 units (0.16%); seed 6407 won T7→T5 and seed 6418
T5→T7, leaving the mean unchanged at 5.1333. The latter control's T4
Revelation skipped both Sun and replacement Revelation, then won T5 only
because the next draw was Blood Sun and its trigger drew Emrakul. Correctly
indexed search-blind singleton replays gave T5 in both arms for seed 6407,
and the same unwon-by-T8 trace in both arms for seed 6418. The seeded score
trade is draw-order sensitive, and the work saving is too small for the gate.
None of these ordering arms is adopted. Raw screens:
`bloodsun-core-opt/build/scratch/bloodsun/role_order_*`.

### Full-settings cost check after future-state X (2026-11-24)

The rebuilt main checkout ran the same eight provisional Blood Sun/Hinata
searched rows in one isolated 24-worker Release batch, with full play-search
bottoming and no deck-specific depth or budget reduction. Blood Sun's worst
shape was true two-head depth 5/budget 20 at **1,160,703/30 = 38,690.10 core
ms/game**. Hinata's worst pooled shape was ordinary depth 5/budget 30 at
**(952,818 + 1,396,277)/300 = 7,830.32 core ms/game**. The ratio is
**4.94x**, above the pinned 3x admission ceiling; mulligan generation remains
stopped. This is a manual same-batch check of the provisional manifest, not
an official suite admission verdict. Raw batch and per-game `.wins`:
`build/scratch/bloodsun/future_x_main_full_gate_isolated24.*`.

Against the earlier 24-worker manifest run, deterministic Blood Sun work fell
24,282,477→21,701,154 units in depth 3 (10.6%),
32,481,055→29,058,765 in ordinary depth 5 seed 2002 (10.5%),
25,880,739→23,869,307 in ordinary seed 3003 (7.8%), and
19,935,739→18,433,822 in true two-head depth 5 (7.5%). The respective mean
win scores improved 5.34→5.32, 5.28→5.26, 5.76→5.74, and stayed 5.1667.
These work counts establish the effect independent of host contention; the
different runs' CPU ratios are not a controlled timing A/B. An earlier
two-worker attempt overlapping smoke was stopped after its first complete
row because contention inflated its CPU; its partial data are under
`future_x_main_full_gate/` and do not enter this verdict.

### Residual two-head heavy-tail census after future-state X (2026-11-24)

The isolated gate's 30-game two-head row still spent most of its deterministic
work in indices 7, 16, and 26. Each was replayed as a full-settings,
single-game Release diagnostic with its proper seed (`2002 + index`) and game
index. Instrumentation changes absolute elapsed time, so the comparison below
uses charged units and branch counts. The three replays charged 5,843,897,
2,773,218, and 4,003,835 units respectively. They do **not** form one shared
prune target:

| Index | Dominant work in the bottoming trials | Branch/list evidence |
| --- | --- | --- |
| 7 | Ordinary casts/lands/pass 50.6% of total units; breakpoint variants 22.8%; extra-turn casts 19.5% | 988,568 candidates scored; only 3,093 bottoming units under Revelation package casts. The expensive hands already have Exploration, big lands, and Time Warp. |
| 16 | Ordinary casts/lands/pass 32.0%; extra-turn casts 19.6%; breakpoint variants 6.4%; Revelation package casts 4.6% | 910,998 Revelation packages emitted, 949,889 candidates scored, 580,995 enumerated Ulamog nodes. The first two roots reach the 450,000-unit decision cap with Revelation, Grim Tutor, and Ulamog in hand but no Blood Sun. |
| 26 | Ordinary casts/lands/pass 21.5%; breakpoint variants 11.4%; tutor casts 5.7%; Revelation package casts 2.9% | 1,099,384 candidates scored, 377,168 Grim nodes and 67,985 Machinations nodes. The largest T3 bottoming roots have both tutors and Exploration. |

Across these games the rollout-step and greedy-fallback charges are 81.1%,
56.1%, and 57.4% respectively. Index 16's Revelation enumerator traversed
1,123,466 package positions and its payment refiner recorded 42.0 million
microseconds of instrumented time; that is real per-node overhead even though
the Revelation casts themselves account for relatively few charged units.
The ordinary plan scoring and future rollout costs explain why trimming only
wide packages cannot reach the gate. A useful next experiment must either
avoid whole speculative branches while preserving the blind winning lines, or
make their plan and payment evaluation cheaper. Raw diagnostics:
`build/scratch/bloodsun/future_x_tail_gi{7,16,26}_v2.{out,err}` and the
corresponding `_census.tsv` files.

### Machinations before Grim Tutor: branch prune and order (2026-11-24)

The proposed dominance is specific: when both tutors are held and Blood Sun is
missing, Machinations' transmute and Grim Tutor each cost `{1}{B}{B}` to find
Blood Sun, but Grim also loses 3 life and is the more flexible tutor. The
provider trial therefore removes **only Grim Tutor → Blood Sun** from the
autonomous target set; Machinations still finds Blood Sun, and Grim still
finds Revelation, Time Warp, and the other admitted targets. Human play and
`MTG_UNPRUNED` retain the full list. A separate trial moves the Machinations
→ Blood Sun plan ahead of other nonwinning plans. Both are restricted outside
rollout playouts: the first broad combined arm changed an earlier setup choice
in proper blind seed 7231/index 31. It transmuted for Blood Sun on T3 but
waited until T4 to cast it, losing the control's T7 Ulamog win. Grim was not
held on the played T3, so a speculative future pair had affected the T3
decision. The guarded arm restored the exact T3 cast, T7 win, and play digest.

Separate same-seed Release **known-respecting blind** 100-game true
two-head screens (seed 7200, depth 5/budget 20, full play-search bottoming)
showed:

| Arm | Work units | Blind win-turn/play changes vs control |
| --- | ---: | --- |
| Control | 71,895,858 | — |
| Guarded target prune only | 71,809,510 (−0.12%) | None; all 100 digests match |
| Guarded Machinations-first order only | 72,309,330 (+0.58%) | Index 1 wins T7→T3; no later wins |
| Guarded prune + order | 72,245,483 (+0.49%) | Index 1 wins T7→T3; no later wins |

The index-1 gain is a visible line: transmute Machinations for Blood Sun on
T2, retain Grim Tutor, then use Grim for Revelation on T3 and start the
extra-turn chain. The control used Grim for Revelation on T2 and transmuted
Blood Sun on T3, winning on T7. The T3 draw of Time Warp helped the faster
line, but the search was blind to that draw. All 12 saved first-winning-turn
reference handoffs match under the separate arms and combined guard. A
normal-search 30-game two-head screen initially saved 2.9% units with the
unrestricted combined arm; its sole apparent earlier win disappeared in a
proper blind singleton, so that saving is not evidence for adopting the
broader, quality-unsafe arm.

A further root-pair trial allowed the prune inside rollout playouts only when
both tutors were held at the outer decision root. It preserved the two known
blind sentinels and all 30 win turns/digests in a same-binary blind screen
(seed 6400), but **increased** work from 12,794,264 to 13,025,462 units
(+1.8%); index 6 alone added 241,668 units. Its solver-level root state and
cache-key changes were removed. The guarded target prune is real but too
small to materially close the 3× Hinata gap; the order improves play quality
in one measured case while slightly increasing work. Raw screens, per-game
`.wins`, and traces are under `build/scratch/bloodsun/mach_before_grim/`.

A final same-binary 100-game **ordinary 20-life** blind pair (seed 7300,
depth 5/budget 20, full bottoming) kept every win turn; two games changed
play digest but remained unwon by T8 in both arms. Work fell
66,036,639→65,739,234 units (−0.45%). Across this and the two-head blind
holdout, the combined rule is essentially cost neutral and has one genuine
four-turn-earlier win with no delayed wins. The guarded prune and order were
adopted as defaults. `MTG_BLOODSUN_MACH_GRIM_SUN_PRUNE=0` and
`MTG_BLOODSUN_MACH_SUN_ORDER=0` remain individual A/B controls; the
corresponding `MTG_LEGACY_BLOODSUN_MACH_*` flags restore the old behavior.
The final default-on Release build passed 4,131/4,131 unit cases
(3,667,116 assertions), all 12 saved first-winning-turn handoffs, and the
proper blind seed-7201/index-1 and seed-7231/index-31 sentinels with their
expected T3/T7 wins and exact play digests. The focused tutor-pair test also
passed with both legacy switches set and with both new flags set to zero.

### Go-off rank shortcut screen (2026-11-24)

A default-off exact shortcut skipped the go-off rank's hand, mana, and package
checks for plans without a Revelation package, using the same ready-attacker,
cast-creature, and extra-turn formula. An earlier no-cast-only version was
also screened. In proper blind 30-game true two-head runs, both versions
preserved every win and the exact play digest and 21,356,856 charged units.
The no-cast-only pair used 1,063.8→1,066.0 CPU seconds. The broader
same-binary control/on/control bracket used 1,206.7/1,078.4/1,080.0 CPU
seconds. The slow first control is host variation; the enabled arm and
adjacent control are effectively equal. The shortcut and its test were
removed. Raw results: `build/scratch/bloodsun/gooff_nocast_fastpath/`.

### Future no-Sun high-X screen (2026-11-24)

A default-off arm applied the existing resource-aware Revelation X selector
to speculative later states still lacking active Blood Sun, only when Xmax
was at least 9 and a Blood Sun remained in hand or library. Max X and all
existing reservation exceptions remained available. In a proper blind
30-game true two-head screen, all win turns, the play digest, and
13,010,973 charged units were identical. The known heavy seed 2018/index
16 kept its T6 blind win and digest and saved only 877,918→875,534 units
(0.27%). This high-X condition has negligible leverage, so the arm was
removed. Raw results: `build/scratch/bloodsun/future_no_sun_x9/`.

### Future Exploration bridge with narrow Revelation first wave (2026-11-25)

The earlier one-ordinary-package-per-X first wave was paired with a focused
future-state priority for the X=5 Revelation, Exploration, two-Lotus, Time
Warp bridge. The bridge was admitted only when its existing resource guard
held. In four correctly indexed, known-respecting blind two-head replays using
the main checkout and full play-search bottoming, the unchanged search won
seeds 6300/0, 6321/21, 6326/26, and 6328/28 on turns 5, 4, 4, and 3.
The narrow wave alone won them on turns 7, 7, 4, and 4; adding the future
bridge yielded turns 7, 7, 4, and 3. The bridge did not repair the two real
delays. Both experimental switches and source changes were removed. The
same-binary runs and per-game charged units are in
`build/scratch/bloodsun/future_bridge_k0/`.

### Spell breakpoint condemnation census and Revelation sequencing trial (2026-11-27)

The user requested actual cut counts, especially for Revelation followed by a held
Exploration/Fastbond. I ran `MTG_ROLLOUT_STATS=1 MTG_BP_CONDEMN_WHYNOT=1
MTG_CONDEMN_WHO=1 MTG_BP_CLASSIFY=1 MTG_BP_CONDEMN_LAND=0` on two locked
ordinary depth-5 hands, with full-play lookahead bottoming retained:

| Hand | Spell consults | Drops | Searched / rollout / executor | First blocking gates | Charged units vs classify-off |
|---|---:|---:|---:|---|---:|
| seed 2051/index 49 | 576,282 | 18,094 (3.14%) | 18,094 / 0 / 0 | mana grew 251,611; no plan cast 91,519; peer 82,050; plan casts candidate 18,503 | 2,124,327 vs 2,126,994 (-0.125%) |
| seed 3016/index 13 (named s3003_i13) | 54,827 | 731 (1.33%) | 731 / 0 / 0 | mana grew 22,207; peer 12,760; plan casts candidate 5,369; no plan cast 3,249 | 111,636; prior classify-off value to be paired |

The i49 drop trace comprises 5,820 Grim Tutor, 2,999 Burgeoning,
2,828 Ulamog, 2,701 Blood Sun, 2,206 Revelation, 598 Emrakul, 529 Time
Warp, 242 Exploration, and 139 Fastbond, mostly at a `(none)` breakpoint
site; 32 additional Ulamog drops are at Grim Tutor. There were **zero
Revelation-site drops** in both locked runs. i13 had 151 Exploration and 21
Fastbond drops, likewise none at Revelation. These are real, nonzero cuts,
but their distribution explains why the earlier aggregate 0.11% charged-unit
saving cannot be read as zero firing. Charged units omit classification and
cache-key CPU work; the prior observed +0.62% CPU under contention is not a
causal verdict. Diagnostics:
`build/scratch/bloodsun/autonomous_worker/condemn_i49.{err,out}` and
`condemn_i13.{err,out}`, with per-decision census TSVs beside them.

The i49 opening hand contains Exploration and Revelation, but its saved
winning line casts Exploration on T4 and Revelation on T6. The i13 line
fetches **new** Fastbond with Revelation on T4, then casts it and four
Scorched Ruins to cast Emrakul that turn. Neither is the held-dropmaker
witness requested by the user. A default-off coherent order trial now moves
Fastbond/Exploration after Revelation under Blood Sun's special order
(`MTG_BLOODSUN_DROPMAKERS_AFTER_REV=1`). This changes executable order as
well as the rank used by `BpSlotIsAfterSite`; it must be measured on locked
hands and the references before adoption. No gate claim follows from this
census.

The paired classify-off i13 run on the same built binary cost 111,814 units
and won T4 with digest `bb96fc2f0af14c2e`; classify-on cost 111,636
(-0.159%) with the same result. The default-off order variant on the two
locked hands produced **identical** turns, digests, units, consultation
counts, and drop counts to the classify-on control: i13 T4/111,636 and i49
T6/2,124,327. It caused zero Revelation-site drops and thus has no measured
power on these witnesses. Leave it default-off. A useful next diagnostic is a
per-site and per-card first-gate census, including consultations blocked by
mana growth and peer rank, to find a fixed hand where a held dropmaker can
actually be condemned after Revelation. Only then decide whether to pair a
coherent order change with spell condemnation and run a broader paired gate.

The order trial passed **12/12** saved first-winning-turn references. On a
same-binary 30-game ordinary depth-5, full-bottoming pair (`gatebundle_ordinary30.json`),
all 30 winning turns matched; four played digests changed without a turn
loss. Charged units changed 4,807,610→4,806,973 on seed-2002 and
5,190,564→5,190,515 on seed-3003: combined 9,998,174→9,997,488
(**-686, -0.0069%**). This is far below the ~19.4% CPU reduction required
by the current 3.723x gate. Leave the flag off; no full admission gate or
mulligan generation is justified. Raw paired outputs and wins/units are
`build/scratch/bloodsun/autonomous_worker/condemn_order_{base,trial}30*`.

The four changed-game traces include the requested concrete sequence.
Seed-3003/index-2 on T4 casts Revelation, then two Explorations already
held at that breakpoint (card IDs 28 and 30), plus Fastbond fetched by
Revelation, and wins T4. Index 5 and index 7 also cast a held Exploration
after Revelation on their first winning turns. The classified index-2
control/trial pair both won T4: 255,836→255,841 units; actual spell drops
260→265, all searched. **Neither** arm dropped a card at a named Revelation
site. At this witness the `MTG_BP_CONDEMN_WHYNOT` first blockers are mainly
`managrew` (12,574 control; 13,057 trial), `noplancast` (6,710), and
`PEER` (1,790→2,009); plan-cast protection accounts for another 931→998.
The order change alters few paths but does not create Revelation-site cuts.
Raw `condemn_order_changed4_traces/` and `condemn_order_i2_{base,trial}.*`.

Main-session follow-up correctly points out that almost all drops name
`site=(none)`: i49 has 18,062 of 18,094 there; i13 all 731. Source inspection
confirms the site-10 extra-land-drop rearm explicitly sets
`deferred_cantrip_site=nullptr` and binds the section-start hand snapshot.
`BpSlotIsAfterSite` returns false on null site, so every otherwise eligible
held spell passes the order check. A land drop can change payable colors or
mana per source even if `BpTurnManaSettled` sees no increase in source count
(e.g. a sacrifice land); this requires a focused correctness and cost audit,
not attribution of those drops to Blood Sun, Grim, or Revelation. Next test:
add a default-off null-site exclusion with firing counters and compare a
locked site-10 hand, the 30-game pair, and winning-turn references. Preserve
full-play bottoming and leave the cast-order trial disabled.

### Null-site site-10 condemnation audit (2026-11-27)

Main-session review caught the key diagnostic distinction: `drop=` names the
candidate being removed, **not** the breakpoint site. In the classify-on i49
run, 18,062 of 18,094 cuts have `site=(none)`; i13's 731 cuts all do. Source
tracing shows the site-10 extra-land-drop rearm sets
`deferred_cantrip_site=nullptr` and `deferred_hand_before=hand_at_section`.
`CantripOrderScope` binds that null site, and `BpSlotIsAfterSite` currently
returns false for it. The scope takes its mana-source snapshot **after** the
land-drop rearm event, so `BpTurnManaSettled` cannot test the resource change
that opened the site. `LandDropNewlyOpen` opens on a new land play or a newly
available additional drop; the latter can be caused by Exploration/Fastbond.
A bounded index-13 `MTG_BP5_TRACE=1` run recorded 3,038 site-10 and 3,675
site-3 deferred occurrences, alongside the same 731 null-site cuts. The
TurnSolver source has no other assignment of a null `deferred_cantrip_site`
after an armed cast. This supports the site-10 attribution for searched cuts;
it does not prove a specific deleted winning line.

A default-off trial `MTG_BP_CONDEMN_REQUIRE_CAST_SITE=1` makes
`BpSlotIsAfterSite` spare candidates when the bound site is null. On three
locked ordinary depth-5 full-bottoming hands:

| Hand | Classify-on original cuts / units | Require-site cuts / units | Winning turn / digest |
|---|---:|---:|---|
| seed2051/index49 | 18,094 / 2,124,327 | 32 / 2,126,994 | T6, exact digest |
| seed3016/index13 | 731 / 111,636 | 0 / 111,814 | T4, exact digest |
| seed3005/index2 | 260 / 255,836 | 0 / 266,206 | T4, exact digest |

All remaining 32 cuts are searched Ulamog continuations at a named Grim
Tutor site. In each hand the require-site work equals classify-off work
exactly. The spell classifier's small charged-unit savings on these hands
therefore came from null-site cuts, not Sun/Grim/Revelation cast-site cuts.
The previous Revelation→held-Exploration witness at index2 still wins T4;
its cost increases by 10,370 units when null-site cuts are removed.

A same-binary 30-game ordinary depth-5 pair with full play bottoming kept all
30 winning turns **and all played digests** exact, and the require-site arm
matched 12/12 saved first-winning-turn references. Charged work rose from
9,998,174 to 10,019,981 units (+21,807, +0.218%). This is a conservative
correctness guard, not a cost improvement. The tested 30 games did not expose
a delayed win from the existing null-site behavior, so do not claim proven
unsoundness from this sample. Leave both the classifier and this trial flag
off in the admission gate. If classification is revisited, require a
site-specific proof of decline at site 10 or retain the null-site guard;
merely reading a null site as rank-before-everything is unsupported. Raw
`build/scratch/bloodsun/autonomous_worker/nosite_*` outputs and logs.

### Heavy candidate identity and post-apply dedup screen (2026-11-27)

The clean i49 decision census ranks its T5 pre-combat root first at 223,978
units: 131,790 candidate charges (58.8%), 43,373 rollout steps (19.4%), and
43,175 greedy fallbacks (19.3%). Its root holds Blood Sun, Revelation,
Fastbond, Grim Tutor, Ulamog, and two lands, with Exploration already on the
board. The clean i26 T3 root has a different cost mix: 32,490 rollout steps
(31.6%), 31,087 greedy fallbacks (30.2%), and 30,505 candidates (29.7%);
its hand has two Explorations, Machinations, Lotus Field, and lands. These
numbers make the two roots poor substitutes for one generic prune target.

An i49 `MTG_BF_CENSUS=1 MTG_DEDUP_CENSUS=1` diagnostic counted 1,404,295
candidate-list entries, of which 1,313,756 had distinct exact-list
fingerprints (6.45% apparent repeats), and 1,313,756 remained distinct when
physical source IDs were erased. The top action mass was Ulamog 1,159,732
and Grim Tutor 987,728; these overlap because a plan can include both.
Post-apply census: 197,147/1,154,160 scored candidates (17.08%) reached an
earlier sibling's dedup state, but 884,414 copy signatures and 23,540 exact
fingerprint matches were **false** against the post-apply state. Even the
non-breakpoint exact group had 726 false matches. Thus plan-signature
identity cannot safely delete the apparent 6.45% list repeats. The
instrumented game won T6 but charged 2,438,072 units versus the earlier clean
2,126,994; instrumentation changes search scheduling, so compare the census
fractions and not those absolute costs. Raw `autonomous_worker/bf_i49.*`.

The existing state-identity `MTG_CAND_DEDUP=1` switch was screened on the
same Release binary with the ordinary depth-5/full-bottoming 30-game bundle.
All **30 win turns and all 30 played digests** matched. Charged units were
10,019,995 control versus 10,016,460 enabled: **-3,535 (-0.0353%)**.
Observed summed core CPU was 385,904 versus 392,234 ms, a +1.64% difference
under shared-host contention; uncharged `BuildDedupKey` hashing is a plausible
cost, but this pair does not establish causality. The switch charges each
candidate before its post-apply skip, so even the i49 17% state-duplicate
fraction overstates its reachable charged saving. Leave it off. Raw
`autonomous_worker/dedup_{base,trial}30.*` and per-game logs. No full gate or
mulligan generation follows from this low-reach trial.

### i26 depth-1 width and searched copy-fold check (2026-11-27)

The clean seed2028/index26 T3 root (102,793 units) holds two Explorations,
Dimir Machinations, Lotus Field, and lands. A same-settings one-worker
`MTG_LA_HIST=1 MTG_BF_CENSUS=1` replay won T5 with exact digest
`942b9625528f079e` and 2,763,881 units. The histogram counted 939,623
candidate-list entries across 33,424 lists: **867,673 entries (92.34%) at
depth 1**; rollout nests 1/2/3 accounted for 409,397/379,668/134,179
entries (98.26% combined). Turns 5–8 contained 903,481 entries (96.15%).
This is mostly speculative future-turn work, not the opening T3 choice.

The BF census counted 939,623 raw entries, 704,487 distinct exact-list
fingerprints (25.0% apparent repetition), and the **same 704,487** when
source IDs were erased. Non-breakpoint entries had 370,139 raw versus
324,891 exact (12.22% apparent repetition). The copy-axis count is zero,
despite multiple Explorations in the opening hand and two Time Warps in a
wide future list. Existing fold validation tagged 2,225,089 hand-cast
actions, but rejected zero selections on the greedy side. The search side
had zero odometer provenance with the default-off `MTG_FOLD_SEARCH_ODO`.

The widest dumped future list had **2,046 candidates** at turn 8/depth 1,
with only Time Warp and Ulamog in its action alphabet, four Scorched Ruins
plus Lotus Vale in hand, and active Fastbond/Blood Sun. Other dumped lists
had widths 260–288. Repeated visible spell+land plans may differ in hidden
plan axes or breakpoint provenance, so the dump does not prove exact twins.
Raw `autonomous_worker/{hist,bfdump}_i26.*`.

To test whether enabling the existing searched canonical-copy fold would
capture the width, a locked i26 replay used `MTG_FOLD_SEARCH_ODO=1
MTG_FOLD_VERIFY=1 MTG_BF_CENSUS=1`. It activated provenance on **1,032,372
searched selections**, 12,641 carrying fold tags, but rejected **zero**.
The verifier found zero unrecoverable cases. Winning turn, digest, and
2,763,881 charged units matched exactly. Thus the copy fold is genuinely
inert on this hand; do not adopt it as a Blood Sun cost lever. The next
mechanical target is the wide post-Fastbond land-order/breakpoint list, with
candidate counts by provenance before a semantic prune. Raw
`autonomous_worker/fold_i26.*`.

### i26 wide-list provenance correction (2026-11-27)

The width-2,046 future T8/depth-1 list was instrumented under the existing
print-only `MTG_BF_DUMP=256` diagnostic. A same-settings locked i26 replay
retained its T5 win, exact played digest `942b9625528f079e`, and 2,763,881
charged units. The list has **1,950 base plans** and 96 breakpoint variants,
with **zero identical full `Plan` objects**. All 2,046 use `land_slot=0`;
594 pass the land drop, 726 choose Lotus Vale, and 726 choose Scorched Ruins.
Four physical Scorched Ruins are already represented by one land name in
this list. Thus neither physical land copies nor breakpoint variants explain
the width.

The visible plan printer omits hidden axes. Comparing plans that print the
same land/actions/breakpoint signature found 666 differing in
`cast_trigger_target_choice bp_wave0`, another 666 differing in those fields
plus `actions value`, and 582 differing in `cast_trigger_target_choice` with
or without `actions value`. The remaining groups are small (24 or fewer).
The source constructs this rank axis for Ulamog, the Ceaseless Hunger's
two-permanent exile trigger, including every eligible target class; its
variants are genuinely different target policies, not interchangeable land
orders. This corrects the previous land-order hypothesis. Counts describe
field differences from the first plan in each visible-signature group, not
unique target ranks or proven distinct post-apply states. Raw traces:
`autonomous_worker/{bfprov,bfdiff}_i26.*`.

The ledger's earlier broad Ulamog opponent-target-only experiment saved
15.1% charged work on an ordinary 100-game pair but caused two later blind
wins; the adopted active-Sun guard saved 2.6% on its paired ordinary sample.
Do not reapply the unsafe broad rule. The next useful target is to determine
which target ranks survive post-apply state identity on a bounded wide list,
then find a semantic equivalence or ordering that retains the two blind
sentinels and the saved first-winning-turn references. The existing
post-apply candidate dedup saved only 0.0353% across the recent 30-game
sample, so exact state identity alone may have limited reach.

### Root-held-Sun Ulamog target guard (2026-11-27)

Main-session guidance prompted a route-visible expansion of the adopted
opponent-target-only Ulamog rule. The default-on
`MTG_BLOODSUN_ULAMOG_FUTURE_ROOT_HELD_SUN` arm also omits own-permanent exile
target policies on later hypothetical turns when **Blood Sun is in the
decision-root hand**. The root current-turn choices were already narrowed by
the existing rule. A root with only tutor access remains complete on later
turns; this matters for seed2044/index42, whose kept hand had tutors but no
Sun. It is a quality-screened heuristic, not a target-state equivalence.

The same Release binary, ordinary depth-5/full-bottoming **blind** locked
seed2044/index42 and seed2051/index49 pair kept both T7 wins. Index42's
digest was exact (2,006,989→2,009,544 charged units); index49 changed line
at T7 and saved 1,318,508→1,155,607 units (12.35%). The saved
nonclairvoyant first-winning-turn references passed **12/12**. A blind
30-game pair kept all win turns and all digests while saving
12,917,458→12,039,997 units (6.79%).

The same-binary ordinary blind 100-game pair kept **100/100 win turns** with
two same-turn line changes. Work fell 41,399,581→39,738,716 units
(-4.01%); observed summed core CPU fell 3,051,025→2,999,956 ms (-1.67%
under shared-host contention). The separate **nonblind** ordinary 100-game
pair kept **100/100 win turns**, with one same-turn line change, including
index42/index49 at T6. Work fell 36,532,921→34,796,162 units (-4.75%);
observed CPU fell 2,138,891→2,073,752 ms (-3.05%). The flag was therefore
promoted to default on, with `=0` restoring the prior active-Sun-root guard.
All tests kept full-play lookahead bottoming. Raw
`autonomous_worker/ulamog_held_{base,trial}{30,100}.*` and
`ulamog_held_nonblind_{base,trial}100.*`, plus `ulamog_held_refs12.*`.
The final default-on Release rebuild succeeded; a post-build nonblind i49
replay reproduced the trial's T6, exact digest `8d8dfa5dd83f5df8`, and
1,274,945 units.

The locked-sentinel chunk geometry was checked against the full 100-game
batch after main-session confusion about `seed` and `game_index`.
`BatchRunner.cpp` passes `job.seed + local_game` and separately passes
`job.game_index + local_game` to setup. Thus a one-game chunk at global
index 42/49 needs seed 2002+42/49 and game_index 42/49. The blind
`seed=2044,index=42` chunk matched the full 100-game i42 T7 digest
`4dfb571917929696`; `seed=2051,index=49` matched its T7 digest
`b3fc1ca3a93ec3c2`. The temporary base-seed-2002 chunks differed
(i42 T7 digest `a61f27826b7e61aa`; i49 T3 digest
`4ba40abe7434d6c4`) and are **invalid as i42/i49 sentinels**.
The full nonblind 100-game control has i42/i49 T6, separately from the
blind T7/T7 control. No historical T6 recovery is claimed from a blind T7
result.

This sample-sized gain cannot close the last measured 3.723x admission gate
alone; it is not a new full same-run Hinata verdict. The next route expansion
should target a root-visible tutor-to-Sun condition without reopening the
index42 tutor-only loss, and should measure actually scored Ulamog target
ranks before inferring savings from raw candidate-list width.

### i26 wide Ulamog list: actual scored work (2026-11-27)

A default-off, print-only `MTG_CTT_SCORE_PROBE=1` diagnostic counted paid
candidate-loop entries and the existing post-apply land-twin skip on the
turn-8/depth-1 width-2,046 lists. The adopted root-held-Sun target guard was
on for this measurement. There were **24 such lists**, 49,104 listed plans
in total, but just **24 charged candidates**: exactly one base candidate per
list, **zero** `cast_trigger_target_choice` variants, and zero post-apply
land-twin skips. The nested round-win stop returned after the first plan in
each list. Their raw width does not represent target-rank scoring work on
this hand; pruning these target variants cannot save those scored rollouts.
The list may still have construction overhead, which this charged count does
not price. The run kept i26 T5, digest `f02977cc99152195`, and 2,763,881
units; a same-binary no-probe replay exactly matched all three. This digest
differs from the earlier pre-root-held-Sun i26 replay, a same-turn line
change after the adopted guard. Raw `autonomous_worker/ctt_score_i26.*` and
`ctt_score_control_i26.*`.

The next census should group **actually charged candidate loops** by
width, turn, depth and plan family across a heavy hand, before proposing
another raw-list prune. The i26 width-2,046 Ulamog list is not that target.

### Charged target lists and conservative Ulamog self-target width trial (2026-11-27)

After the i26 width-2,046 lists proved uncharged beyond their first plan,
the default-off `MTG_CTT_SCORE_PROBE` was broadened to report Blood Sun
candidate lists of at least 100 entries that actually charged at least 200
candidate loops, including dynamically appended breakpoint waves. A clean
post-root-held-Sun i49 replay kept T6/digest `8d8dfa5dd83f5df8`/
1,274,945 units. Its node-kind attribution put 41.2% of units under
breakpoint continuation variants, 18.7% under extra-turn casts, 14.1% under
ordinary bases, 13.6% under tutor casts, and 7.8% under Revelation packages;
these are nested attribution totals, not disjoint source-code unit sites.
The large-list probe printed 114 lists, comprising 175,764 charged loops
(37.7% of the run's 465,894 scored candidates); 157,203 of those charged
plans carried a cast-trigger target rank (89.4%). It counted 66,814
post-apply land-twin skips, 63,170 with target ranks. In these lists charged
counts often exceed initial listed width because breakpoint waves add
candidates. This identifies i49's searched Ulamog target axis as a real
cost center, unlike i26's uncharged wide lists. Raw
`autonomous_worker/nodekind_i49.*` and `charged_i49.*`.

The first default-off width trial,
`MTG_BLOODSUN_CTT_EXCLUDE_SELF=1`, subtracts one from the Ulamog
cast-trigger target option upper bound when the plan casts a targeted
permanent from hand. The **last** such targeted permanent spell cannot be
on the battlefield when its own cast trigger chooses targets; earlier
targeted spells and all other potential additions stay in the upper bound.
This is a rules-sound candidate-width bound, but smaller lists can still
change budgeted search ordering and therefore play. The same-binary i49
pair kept T6 and exact digest while saving 1,274,945→1,209,080 charged
units (5.17%) and 465,894→425,207 scored candidates. All 12 saved
nonclairvoyant first-winning-turn references passed. A 30-game nonblind
ordinary depth-5/full-bottoming pair kept every win turn and digest, saving
9,939,700→9,867,418 units (0.73%).

The larger **blind** 100-game pair exposed a quality failure. Seed2002
index16 changed from T6/digest `d6139b9ddb362f98` to no win
(`-1`)/digest `d973b5d63ca29720`; index48 retained T6 but changed
line, and the other 98 wins/digests were exact. Work fell
39,738,716→39,460,997 units (0.70%). The focused correctly chunked
seed2018/index16 replay reproduced control T6/digest
`9cf693bac6d92f8b`/760,643 units versus trial no-win sentinel T9/
digest `f922d87b636c55dd`/786,703 units. The whole-game digest differs
from the 100-game row digest because that row is a per-game compact win
digest; win-turn agreement is the quality gate. A turn-six solve trace
shows a different top-level Exploration line in the trial; it does not yet
identify the earlier decision that first diverged. The candidate remains
**default off** and is not admitted. Raw
`autonomous_worker/ctt_self_{base,trial}_i49.*`,
`ctt_self_refs12.*`, `ctt_self_{base,trial}30.*`,
`ctt_self_blind_{base,trial}100.*`, and `ctt_self_i16_{base,trial}.*`.

The next step is to trace the first i16 blind decision divergence and
recover its T6 route with a root-visible guard or ordering, then repeat
the blind pair. The 0.70% blind-unit gain alone is far short of the last
19.42% admission gap, so prioritize a condition with broader reach only
if it preserves first-winning-turn coverage.

#### i16 width-trial regression isolated to bottoming (2026-11-27)

The full JSON traces for correctly chunked blind seed2018/index16 show both arms
mulligan once and keep the same seven-card attempt. The **bottom card differs**:
control bottoms Copperline Gorge (card 16), whereas the width trial bottoms
Grim Tutor (card 40). Thus the played six-card hands differ before the first
main phase. Control starts City of Brass → Burgeoning and wins T6; the trial
starts Copperline Gorge → Burgeoning and finds no win by its T8 horizon.
With the trial still on but the control's bottom forced using the existing
single-game diagnostic `--force-mulligan 1:16`, the engine wins T6 and all
34 logged turn/phase action lists match control exactly. This is a reachable
same-turn witness on the **same kept hand**. It does not excuse the blind
bottoming regression, so the arm stays off. Raw
`autonomous_worker/i16_line_{base,trial}_trace/` and
`i16_forced_baseline_bottom_trial_trace/`. The trace-dir runs preserve
the full-play settings; the forced-bottom replay is a diagnostic only.

The reciprocal fixed-bottom checks complete the two-by-two diagnosis. With
Grim Tutor (card 40) forced to the bottom, **both** the control and the width
trial are unwon by T8 (reported sentinel 9). With Copperline Gorge (card 16)
bottomed, the control's unforced run and the trial's forced run both win T6;
the latter reproduces all 34 control action lists. Thus the lost first win
comes from the changed bottom decision, rather than a play-search inability
on either fixed six-card hand. The full-play bottom policy remains in scope;
the self-target width arm is still off. Raw
`autonomous_worker/i16_forced_trial_bottom_{base,trial}.*`.

### Post-Sun land slot rank-5 trial (2026-11-28)

The existing default-off `MTG_BLOODSUN_LAND_POSTSUN_ORDER=1` can now take a
numeric `MTG_BLOODSUN_LAND_POSTSUN_RANK` (default 7). Rank 5 ties Grim Tutor
and precedes Diabolic Revelation, aiming to keep Revelation-site land cuts
without Grim-site land cuts. The adopted
`MTG_BLOODSUN_CAST_ORDER_PAIR_OR_ACTIVE=1` guard disables the specialized
cast order on many roots. This explains why a first rank-1/5/7 sweep of
seed3016/index13 yielded **identical** T4/digest/111,636 units and no named
land cuts: the site's generic cast rank was 20, and the post-Sun land slot
was inactive. It is not evidence that the old rank-1 land cuts disappeared.

With the guard set to zero in **both** same-binary arms to reproduce the
older broad-order context, rank 7 gave T4/digest `103de6f8238de117` and
125,930 charged units. Rank 5 kept that exact win/line but increased work to
145,375 units (+15.44%). `MTG_CONDEMN_WHO` showed **3,078 rank-5 held-land
cuts at Revelation** and zero rank-5 cuts at Grim Tutor, as intended. The
older rank-1 trace had 7,117 land cuts at Revelation and 1,990 at Grim;
these are distinct from the spell-classification null-site cuts. Rank 5
removes the Grim-site part, yet its changed downstream search still costs
more on this hand. The old rank-1 multiplication was concentrated on
hypothetical turn 6: `EnumeratePlans` 1,947→49,778 and `SolveUncached`
193,239→1,268,283 overall. The actual played line wins T4, so turn 6 is a
lookahead state; a played-game trace alone cannot identify its first fork.

The locked seed3005/index2 Revelation→held-Exploration witness kept its T4
win and exact digest `588497f398a37d63` in both arms under the adopted
guard. Rank 5 cut **135** held-land options at Revelation and changed work
only 255,850→255,752 units (-0.038%). Its trace still casts Revelation,
then the held Explorations, and later fetched Fastbond. Heavy nonblind
seed2051/index49 kept T6/digest `8d8dfa5dd83f5df8` and exactly 1,250,242
units in both arms; rank 5 made **zero** land cuts there. These fixed-hand
results show actual tutor-site pruning and a same-turn sibling but no useful
ordinary reach yet. The rank-5 lever and land condemnation remain default
off. Raw `autonomous_worker/land_rank{1,5,7}_i13.*`,
`land_rank{5,7}_order_i13.*`, `land_rank{5,7}_i2.*`, and
`land_rank{5,7}_i49.*`. Do not infer CPU impact from these few contended
runs; the deterministic charged units are the A/B measure.

#### Current-binary reach and historical turn-6 geometry (2026-11-28)

A same-binary ordinary depth-5/full-bottoming 30-game pair compared the
rank-7 and rank-5 land slots with the adopted cast-order guard left on.
**All 30 winning turns and all 30 play digests matched.** Charged work fell
9,927,702→9,882,614 units (-45,088, **-0.454%**). Of that saving, 44,789
units came from seed3003/index14 (700,942→656,153); seven other changed
hands each moved at most 316 units, and 22 were exact. The two jobs'
observed summed CPU rose 386,767→398,610 ms, but the runs were sequential
on a shared host; this is not a causal CPU conclusion. Raw
`autonomous_worker/land_rank{7,5}_ordinary30.*` and their `.wins`/`.units`
logs.

The rank-5 locked index14 diagnostic made **7,387 Revelation-site held-land
cuts** and 30 Grim-site *spell* cuts; there were no Grim-site land cuts.
Its T4 win and actual line were unchanged. The line establishes active
Blood Sun on T3 and on T4 casts Grim Tutor twice, then Revelation, fetched
Fastbond, lands, a second Revelation, and Emrakul. Thus the useful cuts are
in an active-Sun, tutor-heavy continuation with a same-turn rank-7 sibling.
They do not establish a general semantic dominance rule for held lands.
Raw `autonomous_worker/land_rank5_i14.*`.

The historical rank-1 T6 explosion is **not reproduced** on the current
binary. With broad cast order forced in both arms, rank 7 versus rank 1
kept T4/digest while changing 125,930→144,826 units. Fresh branch-shape
stats show T6 `EnumeratePlans` calls only 986→1,009, versus the historical
1,947→49,778. Current T5 calls grow 9,568→11,071 and total
`SolveUncached` visits 190,508→276,503. The earlier turn-6 trace describes
a previous search geometry and should not drive a new code guard without a
current reproduction. Raw `autonomous_worker/land_rank{7,1}_order_stats_i13.*`.

Rank 5 remains default off. Its 0.454% charged saving on this sample is
small against the last 19.42% gate gap; a broader, quality-screened branch
cut is still needed before a full CPU admission run.

### No-tutor-root Ulamog target guard (2026-11-28)

The existing `MTG_BLOODSUN_ULAMOG_FUTURE_NO_TUTOR` route condition extends
the opponent-target-only Ulamog rule to later hypothetical turns when the
decision root has **no tutor**. Roots with tutors keep their own-permanent
target options unless Blood Sun is already active or held under the adopted
guards. This is a quality-screened search cut, not a target-state identity.
It has now been promoted to **default on**, with `=0` restoring the prior
held-Sun-root behavior.

Correctly chunked, blind seed2044/index42 and seed2051/index49 sentinels
both kept T7, exact digests, and exact 2,009,544/1,155,607 charged units in
a same-binary pair. Their kept hands contained tutors, so the new condition
does not fire at the critical roots. The saved nonclairvoyant first-winning-
turn references passed **12/12**. An ordinary blind depth-5/full-bottoming
30-game pair kept all win turns and digests while saving
13,599,108→12,039,997 units (-11.46%). The larger blind 100-game pair kept
**100/100 win turns and digests**, saving 41,216,532→39,738,716 units
(-3.59%). Its savings were uneven: seed2002/index13 and index7 supplied
1,535,505 units, while index34 cost 363,522 extra units, all with exact
played lines. The same-binary **nonblind** 100-game pair kept **100/100 win
turns**, with two same-turn line changes, saving
36,101,933→34,796,162 units (-3.62%). These runs kept full-play lookahead
bottoming and the normal depth-5 budget; no bottoming shortcut was used.

The default-on Release build passed. Post-build, the 12 saved references
again passed and the two corrected blind sentinels reproduced their trial
T7/digests/charged units. Raw
`autonomous_worker/ulamog_notutor_{base,trial}_sentinels.*`,
`ulamog_notutor_{base,trial}30.*`,
`ulamog_notutor_{base,trial}100.*`,
`ulamog_notutor_nonblind_{base,trial}100.*`,
`ulamog_notutor_refs12.*`, and `ulamog_notutor_default_*`.

**Runner configuration correction:** `heavy_reprofile/run_cast_order_base.sh`
already exported `MTG_BLOODSUN_ULAMOG_FUTURE_NO_TUTOR=1` before this
source-default promotion. Every A/B above explicitly overrode it **after**
sourcing the script (`=0` control, `=1` trial), so the paired 3.59%/3.62%
charged savings are valid. The previous gate setup also used this script;
therefore enabling the provider's default does **not** create a new gain in
that gate configuration. The source change aligns standalone/default runs
with the already adopted runner setting. The post-build reference script
also exports `=1`; its 12/12 result validates that configuration, while the
corrected sentinel run validates the rebuilt runner configuration. A separate
post-build blind seed2015/index13 run explicitly **unset** the variable after
sourcing the runner and reproduced the trial's T7, per-game win digest
`253294ce9c1e9b78`, and 1,572,012 units. This affected hand verifies the
provider's new default independently of the runner override. Raw
`autonomous_worker/ulamog_notutor_default_i13.*`.

The fresh 630-game same-run Hinata/Blood Sun CPU gate completed under
`autonomous_worker/notutor_full_gate.*` on 24 workers. Blood Sun's worst
ordinary depth-5 row was seed2002 at **24,614.54 core ms/game**
(1,230,727 ms/50); the pooled ordinary depth-5 Hinata control was
**7,296.35 core ms/game** ((892,518+1,296,387)/300). The exact ratio is
**3.374x**, improved from the previous 3.723x but still above the pinned
3x limit. At this Hinata baseline the Blood Sun worst row needs a further
**11.07%** CPU reduction. This is a same-run cost verdict, not a causal
attribution of the ratio change to the no-tutor arm: the runner already
forced that arm on, while the earlier gate predated the root-held-Sun target
guard and had a different host load. Full-play
bottoming remained on. Mulligan generation is not started and the
`VERIFIED_GATE_PASS` marker remains absent.

The worst ordinary Blood Sun job's heaviest charged hands are seed2002
index26 (2,763,881 units), index7 (1,425,721), index37 (1,414,338), and
index49 (1,274,945). Index26's previously measured Ulamog target-rank fan
remains the next high-reach branch target. Its 2,046-candidate hypothetical
list has 1,950 base plans differing chiefly in cast-trigger target ranks;
the new no-tutor condition does not remove that broader target-axis cost.

### Rechecked target scoring and root-Sun width guard (2026-11-28)

The current gate runner already exports `MTG_BLOODSUN_ULAMOG_FUTURE_NO_TUTOR=1`.
The previous turn's same-binary A/B explicitly set `=0`/`=1` **after** sourcing
that runner; the 3.374x full gate used `=1` and receives no new credit from
making the provider default on.

A fresh current-binary, nonblind seed2051/index49 `MTG_CTT_SCORE_PROBE=1`
replay kept T6, digest `8d8dfa5dd83f5df8`, and 1,274,945 charged units.
The 114 large lists charged 175,764 candidates, including 157,203 with
Ulamog target ranks. By hypothetical turn, 102,737 charges occurred on T7,
65,114 on T8, and 7,913 on T6. All these lists were depth-1 unbudgeted
nested searches; 125,239 charges occurred at rollout nest 2, 33,823 at
nest 3, and 16,702 at nest 1. The existing print-only probe does not
attribute list construction time. This confirms actual target-axis scoring
on index49, while the earlier index26 width-2,046 lists charged only their
first base candidate. Raw `autonomous_worker/ctt_score_i49.*`.

A narrow trial applied the default-off `MTG_BLOODSUN_CTT_EXCLUDE_SELF=1`
width reduction only when the decision root had Blood Sun active or held.
The hypothesis was that seed2018/index16's no-Sun kept hand would avoid
its known bottom-policy reversal while seed2051/index49's held-Sun hand
would retain target cuts. `./build.sh release -- --target mtg` passed, but a
same-binary blind index16 pair refuted the guard: control won T6 at
427,600 units, whereas trial was unwon (`-1`, T9 sentinel) at 513,295
units. Per-game win digests were `d6139b9ddb362f98` and
`d973b5d63ca29720`. Its bottom-policy regression therefore still occurs
inside at least one root eligible under the narrow predicate; the kept
hand's lack of Sun is insufficient to rule that out during bottoming's
full-play searches. No index49 pair or broader gate was justified. The
trial source guard was removed, restoring the prior default-off width
switch. Raw `autonomous_worker/ctt_width_sun_i16_{0,1}.*` and build log.
`git diff --check` passed. The full 3.374x gate and 12/12 saved references
from the prior turn remain the last admission evidence; the pass marker is
absent and mulligan generation has not started.

### Width-guard root census and broader heavy-hand attribution (2026-11-28)

The main-session follow-up identified that the prior failed root-Sun guard
allowed `!DecisionRootOpen()`. A print-only trial census carried the existing
`MTG_BOTTOM_TRIAL_TRACE` candidate ID through each full-play bottom rollout
and counted eligible Ulamog target-width plans and actual trims by root-open,
root-active-Sun, and root-held-Sun. The diagnostic was built with
`./build.sh release -- --target mtg`; the modes were explicit in one binary:
mode 1 reproduced the prior guard (`!open || active || held`), and mode 2
required `open && (active || held)`. The trial flag remained default off.

In blind seed2018/index16, mode 1 counted **2,170 eligible plans and 1,796
trims**. Its 192 no-root trims all had bottom ID 0 (untagged, outside the
indexed bottom trials); every indexed bottom trial had `open=1`. Mode 2
removed those 192 trims, leaving **1,604**, and produced exactly the same
unwinnable result and 513,295 charged units as mode 1. Its indexed bottom
trials include 932 eligible active-Sun-root plans (all trimmed) and 715
held-Sun-root plans (all trimmed). The culprit is therefore not established
as the no-root path. A same-binary flag-off control won **T6** at 427,600
units, while mode 2 was unwon (`-1`, T9 sentinel) at 513,295 units. Per-game
win digests were `d6139b9ddb362f98` and `d973b5d63ca29720`. The bottom
trial for Copperline Gorge (ID 16777220, index 4) still scored T6 in both
arms; the Grim Tutor trial (ID 16777218, index 2) changed from capped/no-win
in control to T5 under the trim, reversing the bottom choice. Prior two-by-
two forced-bottom tests showed both arms T6 when Gorge is bottomed and both
unwon when Grim is bottomed. Full-play bottoming was enabled throughout.
Raw `autonomous_worker/ctt_root_i16_{m1,m2,a0}.*`.

The nonblind seed2051/index49 same-binary mode-2 pair kept **T6 and exact
play digest**. Flag off used 1,274,945 charged units; flag on used 1,232,360,
a saving of **42,585 (3.34%)**. The on arm logged 4,076 trims from
root-open/held-Sun contexts (root-active-Sun had zero eligible plans in this
hand); the control logged 5,984 eligible plans and zero trims. These counts
come from distinct downstream search geometries, so they are not a list-size
subtraction. Raw `autonomous_worker/ctt_root_i49_a{0,1}.*`. The open-root-only
trial still fails index16's first-winning-turn coverage and remains off.
The temporary root-mode and census code was removed from source after
measurement. The diagnostic binary was built before that removal; rebuild
for any later source trial or gate.

The current full gate's ordinary seed2002 row totals 18,205,632 charged
units. Its top ten hands contribute 12,589,388 (**69.15%**); index26 alone
is 15.18%, and the top five contribute 44.63%. Existing per-game gate logs
provide the distribution. New one-hand node-kind profiles for index7 and
index37 reproduced exactly their gate work and winning turns:

- Index7: T5, 1,425,721 units. Rollout steps plus greedy fallback are
  892,626 units (**62.61%**); candidate scoring is 380,066 (26.66%). In
  bottom trials, breakpoint continuation variants own 438,943 units (33.8%),
  base casts/lands/pass 518,746 (40.0%), and extra-turn casts 320,877 (24.7%).
- Index37: T6, 1,414,338 units. Rollout plus greedy are 570,061 (40.31%);
  candidate scoring 285,924 (20.22%), breakpoint waves 275,028 (19.45%).
  In bottom trials, breakpoint continuations own 459,709 units (34.0%),
  base casts/lands/pass 529,955 (39.1%), and Revelation packages 115,775
  (8.6%).

Raw `autonomous_worker/nodekind_i{7,37}.*`. The shared breakpoint and base
continuation work is a more promising broad branch target than the small
Ulamog width bound. No new full gate or reference suite ran. The last true
same-run gate is 3.374x Hinata, above the 3x bar; mulligan generation has not
started and `VERIFIED_GATE_PASS` is absent.

### Ulamog width bound scoped to the original bottom trial (2026-11-28)

Before editing, the turn-14 census showed that all **4,076** index49 width
trims occurred in ten legal two-card bottom masks that **kept Blood Sun** in
the candidate hand. The five masks that bottomed Sun had 1,941 eligible plans
but zero trims under the open-root guard. All **1,604** harmful index16 trims
were inside indexed bottom trials that began without Sun. This measured a
candidate-level guard's reach before rebuilding.

The new A/B code records whether Blood Sun was active or held at the start of
each full-play bottom candidate, preserving that bit through later searched
turns. With `MTG_BLOODSUN_CTT_EXCLUDE_SELF=1`, the target-width reduction
requires both this original-trial route (when in a bottom trial) and an open
decision root with Sun active or held. Ordinary play roots retain the latter
condition. The flag remains **default off**; no bottom depth or budget changed.
The optimized `./build.sh release -- --target mtg` build passed.

Same-binary focused results: blind seed2018/index16 recovered **T6 and exact
digest** (427,600→427,093 charged units); nonblind seed2051/index49 kept
**T6/exact digest** and saved 1,274,945→1,232,360 units (3.34%). Corrected
blind seed2044/index42 kept T7/exact digest and 2,009,544 units; blind
seed2051/index49 kept T7/exact digest and saved 1,155,607→1,151,819 units.
The saved first-winning-turn handoffs passed **12/12** with the flag on.

An ordinary blind 30-game pair kept all win turns/digests, saving
12,039,997→12,002,848 units (**0.309%**). The blind 100-game pair kept all
100 win turns; 99 digests were exact and one changed only to a same-turn line.
It saved 39,738,716→39,641,621 units (**0.244%**). A nonblind 30-game pair
kept all turns and digests but saved only 9,939,700→9,938,428 (**0.013%**).
This guard fixes the quality regression, but its broad cost reach is too
small to close the remaining 11.07% gate gap, so the width trial stays off.
Raw `autonomous_worker/outer_*` and `outer_guard_refs12.json`. CPU from
separate runs is not an admission result. The last full same-run gate remains
**3.374x**; mulligan generation has not started and the pass marker is absent.

The subsequent **blind** heavy-hand condemnation census used the same runner
settings in all arms (`MTG_BP_CLASSIFY=0` control; classification on with and
without `MTG_BP_CONDEMN_REQUIRE_CAST_SITE=1` trial). Index7's classify-on
arm made 7,464 searched spell cuts: **7,394 at null site 10, 70 at Grim
Tutor, zero at Sun or Revelation**. Its charged work was 885,464 units,
versus 865,931 in both the require-site and classifier-off arms; all three
won **T9 with exact digest**. The earlier index7 T5/1,425,721 profile was
**nonblind** and cannot be used as this blind arm's control. The require-site
arm proves the null-site cuts caused the 19,533-unit increase in this hand,
not a quality loss. Index37's classify-on/require-site arm saw 1,035,356
consultations and just **19 searched named-site cuts** (18 Revelation, one
Grim). It matched classifier-off exactly at blind T8/digest/792,746 units.
This is additional evidence that the current named-site spell classifier
has negligible broad cost reach; the null-site route remains unsupported and
can increase work. Raw `autonomous_worker/condemn_i{7,37}*`.

### Active-Sun land-deferral dominance trial (2026-11-28)

A default-off `MTG_BLOODSUN_ACTIVE_SUN_USE_DROP=1` trial makes
`BloodSunProvider::OffersLandDeferral` reject no-land plans when Sun is
active, no controlled Fastbond exists, and the hand has no Blood Sun, Grim
Tutor, Diabolic Revelation, or Dimir Machinations that can reveal/fetch
another land. Land-after-cast plans remain available. The diagnostic
`MTG_BLOODSUN_ACTIVE_SUN_DROP_STATS=1` counts actual filtered lists and
removed plans. The targeted `./build.sh release -- --target mtg` passed;
full-play bottoming depth and budget were unchanged.

Same-binary nonblind index7 preserved T5/exact digest and saved
1,425,721→1,172,917 charged units (**17.7%**), with 123,183 no-land plans
removed across 78,522 lists. Index37 preserved T6/exact digest but saved
only 1,414,338→1,414,226 units (609 removals). A 30-game ordinary
nonblind pair preserved both job digests and all win turns, saving
9,939,700→9,594,594 units (**3.47%**); 339,467 plans were removed. Its
separate-run CPU rose and is not a causal or gate measurement.

The blind ordinary 100-game pair **failed quality**: seed2002/index16
changed from T6 to unwon within the horizon. The other 99 win turns matched,
but the seed2002 job digest changed. Aggregate charged work fell
39,738,716→39,177,961 (**1.41%**) with 1,230,325 removed plans.
The focused bottom-trial trace identifies a policy reversal: bottoming
Copperline Gorge scores T6 in both arms, while bottoming Grim Tutor changes
from capped/no-win to a forecast T5 under the prune; the real game then
does not win. The no-prune captured Grim-bottom line plays Gorge T1, draws
and casts Sun T2, casts Revelation T3 and Ulamog T4, and has no T5 win.
This is not evidence that the land play itself is dominated in every
searched continuation. Raw `autonomous_worker/active_drop_*`.

A follow-up guard requiring the **original bottom candidate** to have Sun
active or held (`t_bottom_trial_start_sun != 0`) restored index16's T6
win and exact digest at 427,599 versus control 427,600 units. It also
removed the broad gain in index7: T5/exact digest, only
1,425,721→1,419,342 units (**0.45%**) and 10,235 cuts. The flag stays
default off. No saved-reference run or full gate was justified for this
version. The last full same-run gate remains **3.374x Hinata**; mulligan
generation has not started and `VERIFIED_GATE_PASS` is absent.

### Land-hold forecast replay and tutor-bottom guard (2026-11-28)

The blind index16 failure is the same **Copperline Gorge versus Grim Tutor
bottom-policy reversal** described above. A newly captured broad-rule Grim
Tutor-bottom forecast (`active_drop_i16_grim_broad.json`) actually plays a
T5 winning line: Gorge/Burgeoning T1; draw and cast Sun T2; Revelation T3;
Ulamog T4; Exploration and Time Warp T5, then Lotus Vale and a second
Ulamog attack on the extra turn. The game logger records a player win T5,
so this is an engine-played line in that blinded library, not a hypothetical
illegal plan. The corresponding locked real replay used `force_mulligan:
"1:40"` (Grim Tutor) and followed the same T1 action, but its **first
unknown draw on T2 was Fastbond rather than Blood Sun**. Both broad-rule
and control real replays were unwon with exact digest. The locked Gorge
bottom (`"1:16"`) won T6 with exact digest in both arms. This separates
the real-library draw divergence from an executor failure. The blind
bottomer preferred a reachable T5 in its one blinded sample, but the real
library did not provide that route. Raw `active_drop_i16_grim_broad.json`,
`active_drop_force_*`, and the paired bottom-trial traces.

Index7's initial kept seven has **no Sun or Sun-access tutor**, and its broad
land-hold saving is distributed across all seven candidate bottoms. Its
candidate work changes were 379,362→300,910, 111,202→96,919,
119,975→103,054, 122,322→95,820, 216,293→192,915,
226,758→188,053, and 122,077→73,898 charged units. The original
no-Sun bottom-trial guard kept only 10,235 of index7's 123,183 plan cuts.
This measured reach motivated a narrower **route-class** guard: when a
bottom trial began without Sun and removed a Sun-access tutor (Grim Tutor,
Diabolic Revelation, or Dimir Machinations), do not apply the active-Sun
land-hold prune during that trial. A scoped thread-local bit records the
removed tutor from the original candidate, surviving nested turn search.
The new guard is enabled only by the explicit three-flag trial combination
`MTG_BLOODSUN_ACTIVE_SUN_USE_DROP=1`,
`MTG_BLOODSUN_ACTIVE_SUN_DROP_BROAD_BOTTOM_TRIAL=1`, and
`MTG_BLOODSUN_ACTIVE_SUN_DROP_KEEP_BOTTOMED_TUTOR=1`. All remain default
off. `./build.sh release -- --target mtg` passed.

The guarded focused pair recovered blind index16 **T6/exact digest** at
425,994 units versus control 427,600, and retained nonblind index7
**T5/exact digest** at 1,172,917 versus 1,425,721 (**17.7%**). A same-binary
blind ordinary 100-game pair kept **all 100 win turns and both job digests**,
saving 39,738,716→39,169,016 units (**1.43%**). A nonblind 30-game pair
kept both job digests and all turns, saving 9,939,700→9,608,305 units
(**3.33%**). A nonblind 100-game pair kept all 100 win turns; seed2002's
job digest was exact, while seed3003 had a different same-turn line and
job digest. It saved 34,796,162→34,359,750 units (**1.25%**). The saved
first-winning-turn handoffs passed **12/12** at depth 5/20 ms. The CPU
readings come from separate arms and are not admission evidence.

This is a useful quality-preserving charged-work candidate, but the
remaining gate gap is larger than its measured ordinary saving. The flag
stays default off pending a same-run CPU gate with further gains. The last
full gate remains **3.374x Hinata**; mulligan generation has not started
and `VERIFIED_GATE_PASS` is absent.

### Active-Sun land hold paired with rank-5 land condemnation (2026-11-28)

A copied runner, `autonomous_worker/run_active_drop_condemn.sh`, parameterizes the
base runner's final `MTG_BP_CLASSIFY` and `MTG_BP_CONDEMN_LAND` exports. This
matters because `run_cast_order_base.sh` otherwise forces both off, overriding
command-prefix settings. All measurements here used the current Release `mtg`,
ordinary depth 5/20 ms, full-play bottoming, and the three-flag active-Sun
land-hold tutor-bottom guard. No broad cast-order override was used.

The focused seed3017/index14 pair compared the guarded land-hold arm alone to
that arm plus `MTG_BP_CLASSIFY=1 MTG_BP_CONDEMN_LAND=1`, post-Sun land slot
rank 5. Both won T4 with exact digest. Charged work fell **696,189→652,976**
(-43,213, -6.21%). `MTG_CONDEMN_WHO=1` counted **7,417 held-land cuts at
Diabolic Revelation** (Scorched Ruins 4,047, Lotus Field 1,817, Overgrown Tomb
612, Blooming Marsh 612, Lotus Vale 321, Rakdos Carnarium 8). There were zero
Grim-site land cuts. The spell classifier dropped 3,759 searched spells, most
at null site; named-site spell cuts were just 34 Grim→Exploration, 10
Revelation→Exploration, and one Grim→Blood Sun. The `WHYNOT` first-gate
histogram on 171,072 consultations found mana grew 75,783, peer/order 42,557,
no plan cast 11,123, and plan casts the candidate 8,206; after reaching the
candidate test, 19,831 were not dominated and 9,493 unpayable. These global
counts explain why many apparent spell opportunities are not settled declines,
but they are not per-site blocker counts. The 10 Revelation→Exploration drops
need a same-turn sibling check before treating that order as generally safe.

An ordinary 30-game nonblind pair against guarded land hold alone kept **all
30 first winning turns** but changed seven played digests. Charged work fell
**9,608,305→9,553,062** (-55,243, -0.575% incremental); versus the prior
unmodified arm's 9,939,700, combined saving was 3.89%. Sequential CPU was
not used as a causal comparison. The paired arm is **not quality-admissible**:
blind seed2018/index16 moved T6→T9. Classifier-only stayed T6 with the original
digest; rank-5 alone moved to T9, and `MTG_BP_CONDEMN_REQUIRE_CAST_SITE=1`
(nulling site-10 spell cuts) still moved to T9. Thus the land rule, not the
null-site spell classifier, causes this regression. Forced Gorge bottom under
rank 5 still won T6 with exact control digest, while forced Grim Tutor bottom
was unwon and had the exact digest of the unforced rank-5 T9 run. This is a
bottom-policy reversal, not a same-hand play-search loss on the real library.
The earlier forced-bottom comparison under the active-Sun land-hold arm also
found Gorge T6 and Grim unwon. Its blind Grim forecast T5 depended on a sampled
T2 Sun draw; the real Grim-bottom library draws Fastbond on T2. This is a
clairvoyance/sample mismatch, not a guaranteed T5 or an executor defect.

A default-off diagnostic guard `MTG_BP_CONDEMN_LAND_REQUIRE_BOTTOM_SUN=1`
now prevents rank-5 land condemnation while evaluating a bottom trial whose
original hand had no active/held Sun. Targeted `./build.sh release -- --target
mtg` and `git diff --check` passed. It restored blind index16 T6 and exact
digest (425,698 units). But on index14 it removed **all** named Revelation land
cuts and returned cost to 696,165 units, essentially the land-hold-only arm.
The index14 trace shows the kept hand originally had no Sun, bottomed one Grim
Tutor, and retained Grim Tutor plus Dimir Machinations; simply guarding all
no-Sun bottom trials is too coarse. A next hypothesis is to preserve land
condemnation for bottom candidates with redundant visible tutor-to-Sun routes,
while protecting the index16 Grim-bottom candidate with only Revelation. This
requires a measured route census before adding scope state. Rank-5 and the new
guard remain **default off**. The last full same-run gate is unchanged at
3.374x Hinata; no mulligan generation or pass marker.

Raw outputs: `autonomous_worker/combo_i14_*`, `combo_ordinary30*`,
`combo_i16_blind*`, `rank5_i16_blind*`, `classify_i16_blind*`,
`rank5_nosite_i16_blind*`, `rank5_force_{gorge,grim}*`, and
`rank5_bottomguard_i{14,16}*`.

### Rank-5 Revelation land cuts: separate order from condemnation (2026-11-28)

The blind index16 Grim-bottom rank-5 *forecast* was captured in
`autonomous_worker/rank5_i16_grim_forecast.json`. It is a playable T5 in the
**sampled** library: T2 draws Blood Sun, T3 draws Lotus Field, and T3
Diabolic Revelation X=2 fetches Scorched Ruins plus **Time Warp** (the
classifier/land-hold control forecast fetched a second Ruins instead). A T5
Exploration draw makes Warp and a second Ulamog attack possible. The fixed real
Grim-bottom replay draws **Fastbond** on T2 and remains unwon; fixed Gorge
bottom wins T6. Rank-5 made the sampled Grim line score ahead of Gorge; it did
not make the real Grim line win. A rank-4 land slot also produced the T9
bottom reversal, so simply moving the slot earlier was not a remedy.

The first rank-5 quality audit mixed two effects. The four blind sentinels
(seed2002/index14, seed2002/index29, seed3003/index36, seed2018/index16) under
rank-5 with spell classification ON but **land condemnation OFF** showed i29
T7→unwon and i36 T6→T7; i14 stayed T6 with a different digest and i16 stayed
T6. Rank **7** with condemnation OFF yielded those exact same outputs and
charged units. Source inspection found that enabling
`MTG_BLOODSUN_LAND_POSTSUN_ORDER=1` also forced the nominal rank of an already
active Blood Sun from 4 to 1 and its executable action rank to 50. Thus the
i29/i36 losses came from this Sun cast-order change, not any held-land cuts.
The same-binary classifier-only control preserved all three delayed games'
original turns/digests; its land-order flag was off.

A default-off `MTG_BLOODSUN_LAND_KEEP_ACTIVE_SUN_ORDER=1` trial keeps the
existing active-Sun rank/action order while declaring a land slot. The rank-5
**condemnation-off** arm then exactly matched all four sentinel turns, digests,
and charged units against the classifier-only control. This disentangles the
cast-order effect. Rank-5 is after active Sun's nominal rank 4, so it still
cannot condemn held lands at a Sun draw; it is before Revelation rank 6.

With corrected Sun order, broad rank-5 land condemnation still gave i16 T9
and i14 T7, though it recovered i29 T7 and i36 T6. On the four hands it made
**5,185 Revelation-site land cuts**: 2,328 in actual play, 1,621 in no-Sun
bottom trials with one tutor route, 284 in no-Sun trials with two routes, and
952 in Sun-held trials. This is actual branch removal, not an inference from
charged units. The previous two-route bottom guard with old Sun order had
preserved all **7,417** i14 Revelation land cuts and i16 T6, plus **8,759**
Revelation land cuts in ordinary 30; however, blind 100 had three delayed
first wins (seed2002 indices14/29, seed3003 index36). Captured game traces
showed **identical bottom choices** on all three: the delays were subsequent
play-search changes, not bottom-policy reversals. All three classifier-only
replays matched control; land condemnation/order caused the divergences.

Two narrower default-off scopes were tested with the corrected Sun order:
`MTG_BP_CONDEMN_LAND_NO_SUN_BOTTOM_TWO_ROUTES=1` permits cuts only while
scoring a no-Sun bottom candidate with at least two retained visible
Sun-access tutors; `MTG_BP_CONDEMN_LAND_BOTTOM_ONLY=1` with
`MTG_BP_CONDEMN_LAND_REQUIRE_TWO_ROUTES=1` also permits Sun-held bottom
candidates with two routes. The first retained 284 Revelation land cuts across
the four blind sentinels and kept **all four exact turns/digests**. On focused
nonblind index14 it retained **all 7,417 Revelation land cuts**, T4/exact
digest, and 652,976 charged units. On ordinary nonblind 30 it kept **all turns
and digests** and saved 9,608,305→9,543,677 units (-64,628, -0.673%) over the
guarded active-Sun land-hold arm; all **7,417** logged land cuts were at
Revelation. On blind 100 it kept **all 100 first winning turns**, changed one
same-turn digest, and saved just 39,169,016→39,159,489 units (-9,527,
-0.024%). Saved first-winning-turn references passed **12/12**. The middle
scope also kept all four sentinel turns/digests, with **1,236** Revelation
land cuts there; on blind 100 it kept all winning turns, changed one digest,
and saved 39,169,016→39,130,237 units (-38,779, -0.099%). These are charged
A/B comparisons; separately observed CPU is not admission evidence.

The land cuts are real and the corrected cast order matters, but even the
wider quality-preserving scope has too little blind ordinary reach to close
the **3.374x** full same-run Hinata gate. Leave all new flags default off;
do not claim a new gate result or launch mulligan generation. The next broad
optimization should return to candidate/rollout and Ulamog target-axis width,
with the corrected Sun-rank isolation retained as a diagnostic. A per-site
spell first-blocker census remains needed before changing the
Revelation→Exploration cast relationship; the prior i14 trace had 10 such
named-site spell cuts.

Raw captures: `autonomous_worker/rank5_i16_{grim,gorge}_forecast.json`,
`rank5_delays_{base,trial,classify,who}*`, `rank5_{orderonly,bottomonly}*`,
`rank7_orderonly_four*`, `sunorder_keep_{orderonly,broad,nosun,bottomroutes}*`.

### Corrected-order rank-5 i14: a reachable same-hand sibling (2026-11-28)

I traced seed2002/index14 with the active-Sun cast-order override removed
(`MTG_BLOODSUN_LAND_KEEP_ACTIVE_SUN_ORDER=1`) and broad rank-5 land
condemnation. The bottom choice stayed Diabolic Revelation #22 in both arms.
At ordinary blind depth5/20, the corrected-order, condemnation-off arm wins T6
(595,747 charged units), while broad condemnation wins T7 (585,289 units).
The first executable fork is T5's first Revelation: control chooses X=6 and
fetches Emrakul, Fastbond, three Scorched Ruins, and Time Warp; broad chooses
X=4 and fetches Fastbond, Lotus Field, and two Ruins, then chains a second
Revelation X=3 and Warp. This is a tutor-package/search-choice divergence.

The `MTG_CONDEMN_WHO=1` focused diagnostic logged 2,800 **named Revelation
land cuts**: 1,848 in actual-play search (`bottom_sun=-1`; 1,821 at solver
turn 6 and 27 at solver turn 5), and 952 in Sun-held bottom trials
(`bottom_sun=1`). The trace's first T5 Revelation starts after the sole held
Scorched Ruins was played; the remaining hand contains Ulamog and two
Revelations, no land. The control's three Ruins are newly fetched, so those
particular cards are not pre-cast held-land declines. We cannot attribute the
lost X=6 package directly to a condemnation of those fetched lands. Other
searched Revelation continuations do lose held-land branches and reshape
which package wins the bounded comparison.

Fixing the **same bottom** (`force_mulligan=1:22`) under the broad arm reproduces
T7 at depth5/20, 58,304 units. At depth5/budget0 it wins **T5** in 27,234
units; depth8/budget0 gives the identical T5 digest and units. The executable
T5 sibling uses Revelation X=3 for Fastbond, Lotus Field, Ruins; a second
Revelation X=4 for another Revelation, two Fields, and Warp; then chains extra
turns to cast Ulamog and two Emrakuls. This proves a nonclairvoyant, same-hand
win at least as early as the control's T6 is reachable despite the land cuts.
The ordinary T6→T7 loss is bounded search geometry, not evidence that rank-5
made every same-turn win semantically impossible. It still fails the required
ordinary first-win quality bar, so broad rank-5 remains default off. The
forced-bottom high-budget replay is diagnostic only; full-play bottoming stays
on in every admission gate.

Raw captures: `autonomous_worker/sunorder_keep_broad_i14{,_d5b20,_d5b0,_d8b0}*`.

### Recovering rank-5 siblings through Revelation package order (2026-11-28)

The corrected-order broad rank-5 seed2002/index14 T6→T7 delay was a bounded
search-choice failure. At depth5/budget0 and depth8/budget0, the same locked
bottom wins T5 by first fetching Fastbond, Lotus Field, and Scorched Ruins with
Revelation X=3, then using the second held Revelation X=4. Turning the entire
refined-X selector off (`MTG_BLOODSUN_REFINED_X=0`) at ordinary depth5/20
recovered T6 on the locked hand, but changed all X options. A narrower
provider-owned default-off trial `MTG_BLOODSUN_X_HELD_REV_RESERVE3=1` admits
X=3 with three mana reserved for a Sun-active hand with two held Revelations,
a held finisher, Fastbond accessible, and large lands accessible. Admission
alone did **nothing** on the locked hand: T7/exact digest and 58,304 units.
The high-budget package was outside the useful first wave. Pairing the
admission with a priority package `{Fastbond, Lotus Field, Scorched Ruins}`
recovered an executable **T5 at ordinary depth5/20** (57,441 units locked,
versus 58,304 broad rank-5 baseline); it still made **1,835** actual-play
Revelation-site held-land cuts on that locked replay. The initial condition
mistakenly required held Emrakul; the actual hand holds Ulamog and has Emrakul
in the library. The corrected trial accepts either held finisher.

Across four full-bottoming blind sentinels, the package trial kept i14 T5,
i29 T7/exact, and seed3003/i36 T6/exact, but seed2018/i16 still bottomed
Grim Tutor and delayed T6→T9. Broad rank-5 made **5,172** named Revelation
land cuts there: 2,315 in actual-play search, 1,621 in no-Sun one-tutor
bottom trials, 284 in no-Sun two-tutor trials, and 952 in Sun-held trials.
A diagnostic route-count guard (`MTG_BP_CONDEMN_LAND_REQUIRE_TWO_ROUTES=1`,
without `BOTTOM_ONLY`) restored i16 T6/exact while retaining **3,549** of
those cuts, including **2,313 actual-play** Revelation cuts. This guard
changes only one-route no-Sun bottom evaluations; it is not a final semantic
justification for a bottom/play policy asymmetry. Forecast/executor lockstep
still needs explicit analysis before adopting it.

A paired full-bottoming **blind 100** with both trial flags and the route
count guard kept all first winning turns and improved seed2002/index14 T6→T5.
Against the active-Sun land-hold control, charged work was
**39,169,016→39,093,972** (-75,044, -0.192%). Three digests changed. The
saved first-turn reference sweep initially failed **gi11** (human T4,
search unwon) even with the new X=3 package disabled, so the cause was the
broad actual-play land rule. A focused reference sweep logged **44**
actual-play Revelation-site held-land cuts (18 Rakdos Carnarium, 16 City of
Brass, 5 Blooming Marsh, 5 Copperline Gorge). The T4 first handoff is unwon,
while the handoff immediately after the human's first Revelation X=2 wins T4;
the initial search was failing to choose the two-Lotus package. The reference
fetches two Lotus Vales, plays them under active Exploration, and uses held
Time Warp; it still has Grim Tutor for the next Revelation.

A second default-off provider package-order flag,
`MTG_BLOODSUN_REV_LOTUS_WARP_BRIDGE=1`, promotes `{Lotus Vale, Lotus Vale}`
when Sun and Exploration are active, another Exploration and Warp and Grim
Tutor are held, and two land drops remain in the current root. It restores
**12/12 saved first-winning-turn references** with the broad actual-play land
rule. It made no win-turn, digest, or charged-work change in the same blind
100 sample. The ordinary **nonblind 100** preserved every first winning turn
(two same-turn digest changes), but charged work was essentially neutral:
**34,359,750→34,362,442** (+2,692, +0.008%) against the active-Sun land-hold
control. CPU from sequential, contended runs is not a same-run gate.

The two package-order refinements recover actual same-turn siblings and retain
substantial named-site cuts, but the measured ordinary cost gain is far below
the ~11.1% Blood Sun reduction needed for the **3.374x** last full same-run
CPU gate. Leave all three trial flags (X=3 bridge, two-Lotus bridge, route
guard) **default off** and do not launch mulligan generation or create the gate
marker. The next high-reach optimization should target candidate/rollout width
and scoring on worst seed2002 hands; separately investigate the remaining
bottom/play asymmetry and named-site spell first blockers.

Raw outputs: `autonomous_worker/sunorder_keep_broad_i14_fullx*`,
`sunorder_keep_broad_i14_reserve3*`, `sunorder_keep_reserve3_four*`,
`sunorder_keep_reserve3_routes_four*`,
`sunorder_keep_reserve3_routes_{blind100,refs12}*`,
`sunorder_keep_routes_nopkg_refs12*`, `i11_land_sweep*`,
`sunorder_keep_reserve3_lotus_{refs12,blind100,nonblind100}*`.

### Visible mana and land-drop need in Revelation order (2026-11-28)

The two-Lotus X=2 priority above restored gi11's **first T4 pre-main
handoff**, not merely a continuation after the human's Revelation. I replaced
its reference-shaped trigger (active Exploration, held Exploration/Warp/Grim)
with a default-off `MTG_BLOODSUN_REV_MANA_DROP_NEED` trial: Sun is active, a
Warp is held, no big land is held, two land drops remain, and visible land
mana is short of Revelation X=2 plus Warp. The priority now selects two
untapped effective three- or four-mana lands from the actual library, ranking
colored production first. It does not require a held Grim, Exploration, or a
specified future tutor chain. The package emitter still checks ordinary caps
and payment; this only changes its first wave.

At ordinary full-play-bottoming settings with broad rank-5 land condemnation,
the package-only arm matched **12/12 saved first-winning-turn references**, gi11
T4 included, and all **100 blind first-win turns and digests** against the
previous literal-package arm. Charged work changed only
**39,093,972→39,093,948** units (-24); seed3003's 50 games were byte-identical.
The first need-trigger version with the old two-Lotus target also matched
12/12 and the same blind 100 win turns/digests, with the same 24-unit saving.
Thus the more general land selection preserves the recovered first handoff,
but does not add material reach in this sample. It is still default off.

I also tested `MTG_BLOODSUN_REV_DROP_MAKER_FIRST=1`, which moves Fastbond and
Exploration ahead of lands in Revelation's class order when no current land
drop remains. This better expresses the user's priority in that situation,
but the broad trial **fails first-win quality**: blind seed2002/index5 T4→T5.
It improved seed3003/index1 from unwon to T7, index28 T7→T6, and index36
T6→T5, but those improvements do not excuse the delayed reference-like hand.
The 100-game blind charged work was **38,697,041** units versus 39,093,972
for the prior arm (about -1.02%); the aggregate saving is too small for the
3x gate and comes with the index5 loss. A same-binary two-hand isolation
confirmed index5 T4 and index14 T5 with the property-based package alone;
turning on only the drop-maker class reorder made index5 T5 while index14
stayed T5. The index5 trace has the same keep and same T1–T3 plays. At T4,
the safe arm plays Scorched Ruins then Revelation and finds a T4 extra-turn
chain; the reordered arm casts another Blood Sun before Revelation and wins
T5. This is a bounded search-order choice, not proof the T4 line vanished.
The next refinement should promote a drop-maker only when it can actually be
cast after Revelation and unlock a land still needed for a visible same-turn
mana bill, then replay index5 before a broad sweep. Keep this class-order
flag default off.

Neither trial closes the last full same-run **3.374x Hinata** CPU gate; no new
full gate ran. The route-count bottom-trial guard still lacks a semantic
forecast/executor lockstep justification, and the full-play bottoming settings
were untouched. No mulligan generation was launched and no pass marker exists.
Raw captures: `autonomous_worker/needrank_{refs12,blind100}*`,
`mana_need_{refs12,blind100,focus_pkg,focus_drop,i5_pkg_trace,i5_drop_trace,
pkg_blind100,pkg_refs12}*`.

### Exhausted-drop order with payable-maker and root-Sun guards (2026-11-28)

The broad Revelation drop-maker class promotion saved 1.02% blind charged
work but delayed seed2002/index5 T4→T5. A visible-state action-rank trial,
`MTG_BLOODSUN_REV_DROP_KEEP_PAYABLE_REV_FIRST=1`, moved a redundant Sun cast
after a payable held Revelation; it **did not recover** index5. A local
active-Sun/held-Sun check in Revelation package ranking also failed. The
successful guard carries the decision root's active-Sun-plus-held-Sun fact
through speculative states and suppresses drop-maker promotion for that root.
It recovered index5 T4 with the exact package-only digest. This changes
ranking, not package admission, and is default off as
`MTG_BLOODSUN_REV_DROP_KEEP_REDUNDANT_SUN=1`.

The root-Sun guard alone kept all blind 100 first turns and improved
seed3003/index1 unwon→T7, saving 39,093,948→38,660,414 charged units
(-1.109%). In nonblind 100 it delayed seed3003/index46 T5→T6: on T4 the
control Revelation X=2 fetched Revelation plus Scorched Ruins, whereas the
trial fetched Revelation plus Fastbond. The Revelation spent all `{5}{B}{B}`
mana, so the fetched Fastbond could not be cast that turn. A second default-off
guard, `MTG_BLOODSUN_REV_DROP_REQUIRE_PAYABLE_MAKER=1`, promotes a maker only
when the current state can pay for Revelation X=1 with a land held or X=2
without one **and** the maker's cost. This alone recovered index46 T5 with
the exact control digest but did not recover blind index5; both guards are
needed for these two hands.

With both guards, the 12 saved nonclairvoyant first-winning-turn references
passed, including gi11's **first T4 handoff**. In a same-binary paired blind
100, every prior first win was preserved, seed3003/index1 improved unwon→T7,
and charged work was **39,093,948→38,637,960** (-455,988, -1.166%). Six
per-game digests changed. In the paired ordinary nonblind 100, **all first
winning turns were identical** (eight digests changed), and charged work was
**34,362,442→33,829,658** (-532,784, -1.550%). These are deterministic
charged units; no causal CPU claim is made from sequential contended runs.
The last full same-run admission gate is still **3.374x Hinata**, so this
recovery and saving alone cannot pass it. All three new trial flags remain
default off. Full-play bottoming settings were unchanged; mulligan generation
and the pass marker remain pending.

Raw captures: `autonomous_worker/drop_{payable_focus,redundant_focus,
rootsun_focus,rootsun_refs12,rootsun_blind100,rootsun_nonblind100,
rootsun_nonblind100_control,i46_control_trace,i46_trial_trace,
payablemaker_focus,payablemaker_i46,bothguards_focus,bothguards_i46,
bothguards_refs12,bothguards_blind100,bothguards_nonblind100}*`.

A four-hand blind `MTG_CONDEMN_WHO=1` replay with both guards and the full
rank-5 land trial logged **2,055 Revelation-site held-land drops** (including
bottom-trial and actual-play contexts), 63 searched spell drops at Revelation,
269 at Grim Tutor, 3 at Blood Sun, and 16,111 at null-site rearm. These are
actual removed branches, not inferred savings. The run used the older four
sentinel manifest and is a reach census, not a paired quality or CPU gate.
Raw capture: `autonomous_worker/drop_bothguards_four_who*`.

### Revelation continuation base provenance (2026-11-28)

The latest combined flags leave nonblind seed2028/index26 at T5 with
2,759,975 charged units. Its 344,641 shared group-wave scorer charges are
Revelation package/continuation waves; `MTG_GROUP_WAVE_PROBE=1` found zero
ordinary group-wave nodes. `MTG_BP_WAVE_PROBE=1` counted 236,824 lookahead
breakpoint waves, 97,841 post-apply duplicate states, and 13,265 duplicate
prefix snapshots among 72,318 snapshots. Those duplicates are already
checked after apply, so the counts alone are not a new saving. Index49 had
312,360 lookahead waves and 103,182 post-apply duplicates; its charged
candidate lists remain dominated by Ulamog targets. `MTG_BP_ENUM_PROBE=1`
on index26 counted 840,903 hits, 226,907 misses, and 27 clears.

`RevContWaves` previously handed every base plan to every continuation
wave once *any* plan reported a pending Revelation package. New diagnostic
`MTG_REV_CONT_BASE_PROBE=1` records which base's apply reported pending.
Index26 control had 669 continuation-wave calls and 13,568 base entries,
but only 1,435 entries were attributed pending. Six calls had an unbound
report. The default-off `MTG_BLOODSUN_REV_CONT_PENDING_BASE_ONLY=1` trial
filters lookahead bases only after the whole candidate scan, with no
unbound report; it does not filter the full-line search. It skipped 9,945
base entries on index26, preserving T5 and lowering work to 2,389,186
(-13.43%). Index49 skipped 6,012 bases, preserved its exact T6 digest, and
lowered 1,250,261→1,237,727 units (-1.00%). The 12 saved references passed.
In paired blind 100, all win turns and digests matched, and work fell
38,637,960→38,354,966 (-0.732%).

The unguarded trial failed ordinary nonblind quality: seed3003/index33
changed T8→unwon. Locked replay with the same Burgeoning bottom showed the
first fork at T6 Revelation X=1: control fetched Fastbond, trial Lotus Field.
Control then fetched Sun/Ruins at T7 and used Fastbond's extra land plays for
its T8 chain. At d5/budget200 with the original bottom forced, the trial
found the exact control T8 digest; the same-hand win is reachable, but its
20 ms ordering failed. The unforced higher-budget run bottomed a different
card and is not same-hand evidence. Nonblind 100 unguarded work fell
33,829,658→33,278,087 (-1.630%) with this one first-win delay.

A second default-off switch,
`MTG_BLOODSUN_REV_CONT_KEEP_MISSING_SUN_REV_ROOT=1`, leaves the full base
fan when the original decision root has Revelation but neither active nor
held Sun. This route guard restored index33's exact T8 digest and 896,602
units. Index26 still skipped 9,945 bases with unchanged 2,389,186 units;
index49 skipped 3,600 bases and kept its exact T6 digest at 1,240,978 units.
The guarded arm passed 12/12 saved references. In paired ordinary nonblind
100, all win turns matched control, with 33,829,658→33,298,765 units
(-1.569%); two seed2002 digests changed. In full-bottoming blind 100, all
100 win turns and digests matched control, with 38,637,960→38,427,984 units
(-0.543%). These are deterministic charged-unit comparisons, not a CPU gate.

The pending-base filter still needs a correctness audit of every host path:
`candidates_done` includes some skipped applies, and pending reports can be
unbound. It remains default off, as does the route guard. The last full
same-run depth-5 admission gate remains **3.374x Hinata**; mulligan generation
has not started and the pass marker is absent. Captures are under
`autonomous_worker/rvbase_{i33,i26,i49,blind100,nonblind100,refs12}*` and
`rvbase_guard_{i33,i26,i49,blind100,nonblind100,refs12}*`.

### Continuation-base fail-closed audit (2026-11-28)

The main-session audit correctly identified a gap in the first provenance
trial: `candidates_done >= n_cands` proves that the loop advanced, but
pre-apply `continue` paths can advance it without calling `ApplyPlanDirect`.
Those base plans did not report either pending or nonpending Revelation
continuation status. The first filter could therefore omit a wave-k fan
without an observation. It remains default off.

The revised default-off trial records `observed_bases` **inside the
`ApplyPlanDirect` call site**, after the base plan's wave-0 apply returns.
`RevContWaves` now skips a base only when it was observed and did not report
pending; every unobserved base remains in the fan. A report with no base
provenance disables the filter for that host, and an incomplete candidate
scan also disables it. The FSLine host is unchanged. This is a fail-closed
answer to the skipped-apply gap; it does not by itself justify adoption of
the whole search change or replace reference-quality checks.

On the revised binary, guarded nonblind index26 still skipped **9,945**
bases, retained T5/digest `ca69d21c78aca0b9`, and used **2,389,186**
charged units. Guarded index49 skipped **3,593** bases (seven fewer than
before), retained T6/digest `8d8dfa5dd83f5df8`, and used **1,241,006**
units (28 more). Unguarded index33 still failed at ordinary settings,
T8→unwon, despite retaining unobserved bases. Thus its T6 Fastbond→Lotus
target fork is **not explained by the skipped-apply gap** in this run.
The missing-Sun/Revelation root guard restored exact T8/digest
`14e5a6308bb7b56b` and **896,602** units, with zero bases skipped on
that focused hand.

Full-bottoming guarded blind 100 matched the control's **100 win turns and
digests** while reducing **38,637,960→38,428,506** charged units
(-0.542%). Guarded ordinary nonblind 100 preserved **all first winning
turns**, with **33,829,658→33,298,801** units (-1.569%) and two changed
seed2002 digests. All **12 saved first-winning-turn references** passed.
The observed-base revision added only 522 blind and 36 nonblind units to
the earlier guard trial. These are deterministic units, not a same-run CPU
gate. The last full same-run gate remains **3.374x Hinata**. Keep both
continuation switches default off while investigating a visible-state
pre-Sun Fastbond package order that can recover index33 without disabling
the prune at its Revelation root, and then seek a larger population saving.
No mulligan generation or pass marker yet. Raw captures:
`autonomous_worker/rvbase_observed_{i33,guard_i33,guard_i26,guard_i49,
blind100,nonblind100,refs12}*`.

### Pre-Sun Fastbond Revelation package priority (2026-11-28)

The fail-closed continuation-base filter's unguarded ordinary
seed3003/index33 loss began at T6 Revelation X=1: Lotus Field replaced the
control's Fastbond, and the later T8 land chain was missed. A first
default-off class-order trial moved Fastbond before lands when the pre-Sun
state had no current land drop and at least two lands held. A bounded rank
probe confirmed Fastbond reached key 0 before all land classes in such
states, but index33 **still fetched Lotus Field and remained unwon** at
ordinary d5/20; charged work rose 916,240→921,035 versus the revised
unguarded filter. Class order alone did not move the needed X=1 branch
early enough in the full candidate search.

The successful default-off `MTG_BLOODSUN_REV_PRESUN_FB_HELD_LANDS=1` trial
instead promotes the single-card `Fastbond` Revelation package into wave 0
when the **current** pre-Sun state has two or more held lands, multiple
held Revelations, no available land drop, no held Fastbond, and Fastbond in
the library. Ordinary caps, refusal, payment, and later-wave enumeration
are unchanged. It does not assume a particular draw or future Sun.
Combined with the earlier class reorder, this restored index33's exact
T8 digest `14e5a6308bb7b56b`, fetched Fastbond at T6, skipped 8,663
continuation bases, and used 871,361 charged units. Removing the class
reorder kept the exact T8 digest, skipped **8,173** bases, and lowered the
hand further to **866,566** units versus control **896,602** (-3.35%).
The final code for this trial contains only the package priority; the
rank probe and failed class reorder were removed.

With the package-only flag and fail-closed continuation-base filter on,
nonblind seed2028/index26 kept exact T5/digest with **9,945** base skips
and 2,389,186 units; seed2051/index49 kept exact T6/digest with **5,913**
base skips and 1,238,088 units. All **12 saved first-winning-turn references**
passed. In paired full-bottoming blind 100, all win turns and digests matched
the same-binary control, with **38,637,960→38,348,551** charged units
(-0.749%). In paired ordinary nonblind 100, all first-win turns matched,
with **33,829,658→33,190,474** units (-1.889%) and two changed seed2002
digests. These are deterministic charged units, not a same-run CPU gate.

The continuation filter and package priority remain default off. The last
full same-run depth-5 CPU gate is still **3.374x Hinata**, leaving much more
work than these small population savings supply. Full-play bottoming
depth/budget remained unchanged; mulligan generation and the pass marker
remain pending. Raw captures under `autonomous_worker/rvfb_{i33,
probe_i33,priority_i33,priority_i26,priority_i49,priority_refs12,
priority_blind100,priority_nonblind100,pkgonly_i33,pkgonly_i26,
pkgonly_i49,pkgonly_refs12,pkgonly_blind100,pkgonly_nonblind100}*`.

### Narrow visible-route Fastbond package trial (2026-11-28)

The earlier Fastbond wave-0 condition was broader than the visible bridge
that mattered on seed3003/index33. A new default-off A/B overlay,
`MTG_BLOODSUN_REV_PRESUN_FB_ROUTE=1`, requires Sun absent from hand/board
but present in the library, at least one large land still in the library,
and no Fastbond or Exploration active or held. The existing condition already
requires two held lands, two held Revelations, no available current land
drop, and Fastbond in the library. These tests describe an X=1 Fastbond
setup followed by a held Revelation that can fetch Sun plus a large land;
they do not use future draws. The normal pre-Sun Sun priority is unchanged.

The i33 executable trace confirms the call-state timing: T6 plays Graven
Cairns, then Revelation X=1 fetches Fastbond; T7 plays Overgrown Tomb and
Revelation X=2 fetches Blood Sun and Scorched Ruins. The provider priority
is consulted for the post-land-drop Revelation state, so its exhausted-drop
test can fire even though a pre-land state would fail it. With both the
Fastbond flags and fail-closed continuation filter on, the narrow arm
retained i33's exact T8 per-game digest and **866,566** charged units,
identical to the broad package trial. It passed **12/12 saved first-winning
turn references**.

The narrow and broad package trials were byte-for-byte identical in the
paired full-bottoming blind 100: all per-game win turns, digests, and units
matched. Against same-binary control, 38,637,960→38,348,551 units
(-0.749%). They were also identical per game in ordinary nonblind 100:
all first-win turns matched control, two seed2002 digests changed without
turn delay, and 33,829,658→33,190,474 units (-1.889%). Thus narrowing did
not erase measured savings in these samples; it also provides no additional
cost reduction. Sequential CPU observations are not a same-run admission
gate. Full gate remains **3.374x Hinata**; neither switch is adopted,
mulligan generation is pending, and the pass marker is absent. Captures:
`autonomous_worker/rvfb_route_{i33,refs12,blind100,nonblind100}*`.

### Charged work after finite-budget exhaustion (2026-11-28)

The i49 target-list probe has 114 large lists and 157,203 actually charged
target-rank candidates; 63,170 of those have post-apply duplicate-state
hits. Grouping the existing printed list counters yields only 35 distinct
counter signatures, but a matching signature does **not** prove equal game
state or reusable scores. The prior self-target width bound saved only
0.244% blind work when guarded for first-win quality, so that target-axis
bound alone is not a plausible 11.07% gate closer.

A read-only per-charge-site extension of `MTG_ROLLOUT_STATS=1` now partitions
units charged after a finite budget was already spent. With the current
runner flags and the continuation filter off, ordinary nonblind seed2002
index7 retained T5 and charged **1,172,915** units; **494,783** (42.18%)
were post-budget: 187,575 candidate scoring, 161,746 rollout steps, 145,193
greedy fallback, 251 full-search pre, and 18 full-search breakpoint nodes.
Index26 retained T5 and charged **2,759,975** units; **811,172** (29.39%)
were post-budget: 303,989 candidate scoring, 257,904 rollout steps,
241,115 greedy fallback, 6,621 full-search pre, 1,438 breakpoint nodes,
and 105 equip-route. These totals differ from earlier i7 attribution
because the current runner has later adopted flags; compare each partition
to its own run's total.

`SolveWithLookahead` deliberately lets nested solves finish their candidate
lists after the root budget is spent; the budgeted root keeps a complete
candidate ranking. The measured share is therefore an optimization target
for exact state/plan reuse or semantic branch reduction, **not** authority
to stop nested scoring or change full-play bottoming depth/budget. Next
diagnostic: attribute post-apply duplicate Ulamog-target states by actual
target-option count at cast resolution versus pre-apply width. This can
show whether a tighter rules-sound bound avoids both apply and rollout
without deleting a reachable target. Raw captures:
`autonomous_worker/{ctt_score_i49,spent_site_i7,spent_site_i26}*`.

### Ulamog actual target count and opponent-only width trials (2026-11-28)

`MTG_CTT_ACTUAL_PROBE=1` is a read-only solver-side diagnostic of searched
cast-trigger ranks against the folded legal option count at trigger time.
On nonblind seed2051/index49 with the current runner it saw **464,027**
searched trigger calls, **115,167** clamped ranks (24.8%), and no zero-option
triggers. The probe left T6/per-game digest and **1,250,261** charged units
identical to the same-binary control. The 112 large candidate lists in this
run charged 156,823 target-rank candidates and had 62,944 post-apply target
duplicates. These counts overlap in unknown ways: one candidate can produce
multiple trigger calls, and a duplicate state need not be a clamped rank.

The default-off `MTG_BLOODSUN_CTT_SINGLE_OPP_WIDTH=1` trial removes the
pre-apply upper bound's added own permanents only for a single-action
Ceaseless Hunger cast, with the provider's opponent-only target rule active
and at least two legal opposing permanents. A self-cast and own land drop
cannot join that legal target set. It affected **1,231** focused plans and
removed **9,859** enumerated ranks; i49 kept T6/exact digest and saved
1,250,261→1,244,033 units (-0.50%).

The separate default-off `MTG_BLOODSUN_CTT_SAFE_CASTS_OPP_WIDTH=1` trial
extends that case to a plan with exactly one Ceaseless cast and only named
Blood Sun setup/tutor/extra-turn casts that leave opposing permanents and
their target legality alone; Blood Sun casts and another target-removal cast
are excluded. This is a **hypothesis**, not a completed exactness proof:
a breakpoint continuation before the listed Ulamog could cast an unlisted
removal spell and alter the opponent-only premise. On i49 it affected
**2,327** plans, removed **21,327** target
ranks, lowered large-list charged target candidates 156,823→143,089 and
target post-apply duplicates 62,944→54,281, and saved
1,250,261→1,188,348 units (-4.95%) with exact T6/digest. The exact-width
code avoids its extra old/new option-count calculation unless rollout stats
are requested. **12/12 saved first-winning-turn references passed.**

The wider arm failed blind full-play quality. In the paired 100, 99 games
kept their win turns and digests, but seed2002/index16 changed T6→unwon;
charged work fell 38,637,960→38,393,480 (-0.633%). The correctly indexed
single-hand blind replay reproduced control T6/digest
`d6139b9ddb362f98`/422,233 units versus trial unwon/digest
`d973b5d63ca29720`/505,240 units. Forced bottom choices under both arms
isolate a **bottom-policy reversal**: Gorge-bottom wins T6/exact digest in
both (74,722→74,159 units); Grim Tutor-bottom is unwon/exact digest in both
(157,635→157,610 units). Thus the original same-hand Gorge play line was
not removed. The prior width trial documented sampled unknown-draw
clairvoyance on this hand, but this trial's own bottom forecast was not
traced, so do not label its forecast cause more narrowly without that trace.

The wide trial remains default off. Its 0.633% blind saving, before a
quality guard, cannot close the 11.07% gate gap. The last full same-run gate
is still **3.374x Hinata**; full-play bottoming settings were unchanged,
mulligan generation has not started, and the pass marker is absent. Raw
captures: `autonomous_worker/ctt_{actual,single,safe}_i49*`,
`ctt_safe_i16_{base,blind,gorge_0,gorge_1,grim_0,grim_1}*`,
`ctt_safe_{refs12,blind100}*`.

### Exact-key large-list reuse audit (2026-11-28)

The wider opponent-only width hypothesis also requires a proof that every
breakpoint continuation before Ulamog leaves the opponent's targetable set
and the provider's opponent-only condition intact. The current named-action
whitelist alone does not supply that proof. Its measured charged target-rank
reduction on i49 was **156,823→143,089** (-13,734); generated-width savings
of 21,327 ranks must not be substituted for reached work. The i16 bottom
reversal and forced-bottom results above still prevent adoption.

`MTG_CTT_SCORE_PROBE=1` now prints both the turn-boundary key and the exact
mid-turn key already built by the pre-combat rollout memo. The former was
initially mistaken for an exact state key: it omits floating mana, spells
cast, and breakpoint context. On seed2051/index49, 112 large-list solves
charged 175,159 candidates (156,823 target ranks). The boundary key had 27
same-epoch repeats and 41,448 repeated candidate charges, but the actual
memo key had only **12 same-epoch repeats / 16,364 repeated charges**. All
12 were bounded computations. Across all 112 large-list memo misses, **96**
were skipped from storage after both a truncation and a budget bind; only
**16** were stored. Thus ordinary exact memo reuse cannot recover the 16,364
charges: the returned plan may depend on available budget. `MTG_ROLLOUT_STATS`
reported 407 memo hits, 5,860 misses, 85 epoch clears, and zero cap clears
across the whole game. The read-only probe kept i49 T6, digest
`8d8dfa5dd83f5df8`, and **1,250,261** charged units. Raw captures:
`autonomous_worker/ctt_{statekey,context,exactkey,memostats}_i49*`.

Next: seek a semantic candidate/rollout reduction with broader blind reach,
starting with the post-budget i7/i26 candidate and rollout site census.
Do not cache bounded plans across changed budget, stop nested candidate lists
at budget exhaustion, or relax full-play bottoming.

### Current-flag i7/i26 branch-family census and pending-Warp check (2026-11-28)

The main session's state-key caution is resolved by the exact mid-turn memo
key audit immediately above; the 27 turn-boundary-key repeats are only an
upper bound. No bounded memo result was reused.

One two-job batch with current adopted runner flags replayed ordinary
seed2002/index7 (effective seed2009) and index26 (effective seed2028), full
depth-5, 20 ms play search and full-play bottoming. Both retained their T5
win and exact digest. Charged units were **1,172,915** and **2,759,975**;
3,720,407 of their combined 3,932,890 charged units were in
bottoming trials. Inside those trials the node-kind attribution was:

| Plan family | Charged units | Share of bottom trials |
| --- | ---: | ---: |
| Ordinary base casts, lands, pass | 1,451,082 | 39.0% |
| Breakpoint continuation variants | 1,000,334 | 26.9% |
| Extra-turn casts | 584,424 | 15.7% |
| Tutor casts without Revelation package | 327,013 | 8.8% |
| Breakpoint node children | 241,197 | 6.5% |
| Revelation package casts | 107,947 | 2.9% |

This attribution is under plan scopes and may leave a small outside share;
it does not split total CPU by source-code operation. The same run charged
855,314 lookahead candidates and recorded 25,955 searched order-condemnation
drops (3.63% of 714,416 consultations). The adopted wave-0 uniform collapse
skipped 264,087 variants; **86,669** uniform variants could not be collapsed
because their rank sibling reached at least two class-on breakpoints. Those
are a potential exactness diagnostic, not a proven prune: uniform and rank
plans can differ at the later breakpoint. Raw capture:
`autonomous_worker/nodekind_current_i7_i26.*`.

The existing default-off `MTG_BLOODSUN_DEFER_WARP_WHEN_PENDING=1` rule was
tested with the same binary and hands (runner now accepts `TRIAL_DEFER_WARP`).
It preserved both T5 wins and digests but changed units only
**1,172,915→1,172,235** on index7 and **2,759,975→2,759,694** on index26:
961 units combined (0.0244%). This visible-state rule seldom reaches the
costly extra-turn branches and remains off. Sequential CPU values are not a
controlled A/B under possible contention. Raw capture:
`autonomous_worker/warp_pending_i7_i26.*`.

Next diagnostic: measure how often the 86,669 multi-breakpoint uniform
variants actually reach the same post-apply state and breakpoint provenance
as their rank sibling, and identify a visible exact condition before adding
any skip. Preserve the current full-play bottoming depth/budget and the
first-winning-turn references. The last full same-run gate remains 3.374x
Hinata; mulligan generation has not started, and the pass marker is absent.

### Current land-order equivalence reach on i7/i26 (2026-11-28)

The current search already folds some land permutations *after application*:
`MTG_FOLD_LAND_ORDER_SEEN` is default on. `SeenKeyGiven` sorts only same-class
lands entered in the same Blood Sun segment, then compares the full post-apply
dedup key. `LandTwinSet` skips the later twin only if the earlier evaluation
finished without a truncation, budget bind, condemnation drop, or sibling
deferral. Thus the rule keeps bounceland/Lotus/Ruins timing across Blood Sun
distinct, and does not assert that all land orders commute. Each plan folds
at most one land; a second land is searched in an extra-drop continuation.

`MTG_VAMP_AXIS_CENSUS=1` on current-flag seed2002/i7 and i26 found 369,776
charged `land-name` variants (43.2% inclusive scoped units), 183,331
`land-slot` variants (16.1%), and 504,025 `land-or-hold` variants (72.9%).
These percentages overlap. The `land-name` signature also masks fetch target,
land face, and related fields, so it is only a broad upper bound on otherwise
identical casts with different land choices, not an equivalence or possible
saving. With `MTG_LAND_TWIN_STATS=1` under the same settings, the actual
post-apply fold checked **958,381** exact-fresh states, skipped **124,795**
clean-key twins, and searched **22,583** twins whose predecessors were cut.
There were 596,357 clean closes, 21,098 cut closes, and 216,131 unclosed
windows. Both hands retained exact T5/digests and 1,172,915 + 2,759,975 =
3,932,890 charged units. These are state-key counts, not units saved by the
fold; skipped plans can still have prior apply cost.

The provider's pre-Sun class is normally limited to decision roots holding
Machinations without held Sun. A default-off A/B setting
`MTG_BLOODSUN_PRESUN_ROOT_MACH_ONLY=0` broadened that pre-Sun eligibility
without changing source or bottoming settings. On the same two hands it kept
exact T5/digests, changed skipped twins **124,795→126,117** (+1,322), and
charged units **3,932,890→3,902,729** (-30,161, -0.767%). i7 changed
1,172,915→1,172,680; i26 changed 2,759,975→2,730,049. The expanded
pre-Sun rule is **not adopted** from two nonblind hands: bounded search can
change bottom choices and first wins. It is also too small on this sample to
close the 11.1% gate gap alone. Sequential CPU 22,636+62,531 versus
22,416+62,096 ms is not a same-run causal comparison under contention.

Next: instrument the remaining land-order pairs by pre/post-Sun segment,
provider class and exact post-apply key, separating land-choice branches
from true order permutations. Look for a broad visible-state proof that
preserves the first reached same-turn winner, and validate on blind i16 with
both forced bottoms, first-win references, paired 100s, then a full same-run
gate if savings justify it. The pending-Time-Warp deferral remains off: a
second Warp cast now may bank a turn using spare mana and free the next
turn's mana, so the two-hand 0.0244% trial does not establish dominance.
Raw captures: `autonomous_worker/land_axis_i7_i26.*`,
`land_twin_i7_i26.*`, `land_twin_presun_broad_i7_i26.*`.

### Land-order phase census and blind-100 reach (2026-11-28)

A diagnostic-only `MTG_LAND_TWIN_PHASE_STATS=1` now classifies the existing
post-apply land-twin checks by whether fewer than two lands entered, the
provider class is unavailable, an eligible pair is pre-Sun or post-Sun, or
the entered lands straddle a Sun cast. It also counts pairs containing
Lotus Field/Vale, Scorched Ruins, or a bounceland. The diagnostic does not
alter candidate order or pruning. `./build.sh release -- --target mtg`
passed; current-flag i7/i26 replay kept exact T5/digests and **3,932,890**
combined units. Of 124,795 skipped post-apply twins there, **6,149** were
pre-Sun, **117,976** post-Sun in one segment, and **670** occurred with
lands across a Sun boundary (the canonical key only reorders within each
segment). Of 22,583 cut-twin searches, 22,358 were post-Sun. The broad
pre-Sun class flag again kept exact T5/digests and **3,902,729** units;
eligible pre-Sun skips rose 6,149→7,705. These are candidate counts, not
units saved or proof that a different land choice is an order twin.

Blind seed2002/index16 also retained exact T6/digest
`d869b0af6870a5e0` with broad pre-Sun eligibility, at
422,233→421,535 charged units. The same-binary, full-play-bottoming blind
100-game pair (50 each of seed2002 and seed3003) had **100/100 identical
per-game winning turns and digests**. Units were
20,322,403+18,315,557 = **38,637,960** control versus
20,267,677+18,195,324 = **38,463,001** broad, a saving of **174,959
(0.453%)**. Clean post-apply land-twin skips rose
672,777→777,720 (+104,943), nearly all in the pre-Sun category
(3,316→108,371). In the control, 540,346 checked states with at least two
entered lands had the pre-Sun class unavailable; those were *possible
checks*, not known equivalent states. The broad arm also searched 14,851
pre-Sun twins whose predecessors were cut, versus 980 control; it did not
silence those budget-sensitive repeats. Both arms used the same Release
binary, depth-5/20 ms play and unchanged full-play bottoming. Summed CPU
values were 2,970,192 control and 3,032,279 ms broad across separate
batches, so this is **not** a same-run CPU verdict; the charged-unit saving
is the deterministic A/B.

The broad eligibility is still **default off** (`PRESUN_ROOT_MACH_ONLY=1`).
The extra 104,943 exact post-apply matches save only 0.453% units because
the candidate apply and charge have already occurred before the fold.
The 104,943 candidate charges are only 0.272% of the 38.64M control total,
but this is **not a CPU ceiling** for a pre-apply proof: list construction,
state copy, `ApplyPlanDirect`, and key construction are not represented by
that single charge. A pre-apply fold would also change
bounded search order and needs a separate quality proof. The next broad
cost target is the multi-breakpoint wave-0 continuation family, not a
blind broadening of land commutation. Raw captures:
`autonomous_worker/land_phase_i7_i26.*`,
`land_phase_presun_broad_i7_i26.*`, `land_phase_blind_i16_{base,broad}.*`,
and `land_phase_blind100_{base,broad}.*`.

### Land-twin application cost and interleaved CPU check (2026-11-28)

The candidate loop charges `kLookaheadCand` before copying the state and
calling `ApplyPlanDirect`. `LandTwinDup` runs only **after** that apply. The
existing fold therefore saves downstream scoring/search on an exact clean
key, but still pays plan-list construction, the candidate charge, state copy,
and application. A pre-apply decline would need a visible commutation proof
for both orders (same intervening spells, no Sun boundary, legal/payable
either way, and no differing ETB, sacrifice, or bounce effects), or an exact
cached apply result. The current phase census is a post-apply match count,
not such a proof. The cut-watermark safeguard remains necessary: 22,583
cut-twin repeats on i7/i26 must still be searched.

`perf record -F 99 -g --call-graph dwarf,4096` on current-flags i7/i26
sampled 8,458 CPU-clock events (none lost), keeping both T5 wins/digests
and 3,932,890 charged units. `ApplyPlanDirect` accounted for about **17.0%
inclusive** of sampled CPU across *all* applies; `CollectActions` was 9.8%
inclusive and `EnumeratePlansCore` 6.2% inclusive. These overlap and are
not additive. The apply share is an upper bound on any land-twin pre-apply
saving, because only some applies are land-order twins. The sampled run's
CPU was 85,583 ms, which includes profiler overhead; it is not an A/B gate.

Four sequential, diagnostic-off, same-binary locked-hand runs were
interleaved **broad/default/default/broad** with one batch at a time and
the same ordinary settings. Both hands kept exact T5/digests every time.
Broad `PRESUN_ROOT_MACH_ONLY=0` used 83,702 and 83,559 summed CPU ms;
default `=1` used 85,094 and 84,415 ms. Broad saved 2,248/169,509 =
**1.326% CPU** on these two hands, alongside the deterministic 0.767%
charged-unit saving. This is a local measured result, not a blind-population
gate: the earlier separate-batch blind-100 CPU totals moved in the opposite
direction under possible contention. The broad flag remains default off
because its blind charged saving was only 0.453% and the 3x gate needs about
11.1% CPU. Raw profiler and A/B captures are under
`autonomous_worker/land_cost_perf.*` and `land_cpu_{0a,1a,1b,0b}.*`.

### Multi-breakpoint uniform-key census (2026-11-28)

Added read-only `MTG_W0_MULTI_KEY_CENSUS=1` at the wave-0 lookahead
candidate host. It records the post-apply `BuildDedupKey` of each rank-0
variant and compares its uniform-policy sibling **only when the rank apply
reached two or more enabled-class breakpoints**. It makes no candidate or
budget decision. `./build.sh release -- --target mtg` passed. With the
current full-play settings, seed2002/index7 and index26 retained exact
T5/digests and **3,932,890** combined charged units.

The rank map recorded 295,171 applies. All **86,669** surviving uniform
multi-breakpoint applies found their rank sibling, and all rank siblings
reached exactly **two** enabled breakpoints. **23,611 (27.2%)** uniform
applies reached the same final key; **63,058 (72.8%)** reached a different
key. This directly rules out a blanket multi-breakpoint uniform collapse:
most second choices change the state. The 23,611 convergent applies are
only a post-apply observation. Their intervening breakpoint choices may
differ, and the prior evaluation may have been budget-cut; a pre-apply
decline needs an independent visible identity plus the existing cut-watermark
safeguard. Even eliminating every convergent apply would avoid at most
23,611 candidate charges (0.60% of the combined charged total) and their
application CPU, far short of the gate alone. No prune was adopted. Raw
capture: `autonomous_worker/w0_multi_key_i7_i26.*`.

The next diagnostic should partition the larger ordinary base-cast/land/pass
family's charged candidates by exact post-apply duplicate outcome and
budget-cut status. It owns 1,451,082 (39.0%) of i7/i26 bottom-trial units;
the 86,669 multi-uniform applies were a smaller, mostly non-equivalent
subset. Keep full-play bottoming and the cut-watermark safeguard intact.

### Ordinary base candidate post-apply census (2026-11-28)

Added default-off, read-only `MTG_BASE_CAND_CENSUS=1` at the lookahead
candidate host. It classifies `nodekind::kOther` (ordinary base casts,
single lands, pass) at the candidate charge and at the existing exact-key
and land-order dedup exits. The split is whether the finite decision budget
was already exhausted **before** the candidate charge. The land-order
cut-twin counter records a canonical predecessor that was reached but had
not closed cleanly; the existing cut-watermark rule still searches it.
The first census build inadvertently called `SearchBudget::Exhausted()` to
label the post-budget class. That method increments `budgetbind::t_binds`
when true, so this *diagnostic* changed the land-twin clean watermark and
memo-store eligibility. Its original counts and +99 charged units were
contaminated; they are not behavior-neutral evidence. The call was replaced
by the existing side-effect-free `ExhaustedQuiet()` API and Release `mtg`
rebuilt. The corrected census changes no search decision.

With the current full-play runner on locked seed2002/index7 and index26,
the corrected census reached **476,812** charged base candidates: 210,267 while
budget remained and **266,545 (55.9%)** after exhaustion. Existing
post-apply dedup skipped **94,164 exact-state repeats (19.7%)** and
**66,038 clean land-order twins (13.8%)**. It searched another **2,273
land-order twins of cut predecessors**. These are candidate counts, not
units or CPU saved, and the two skip categories are disjoint. No
`CandDedupActive` exits occurred under the current flags. The after-budget
group contained 51,517 exact skips and 38,540 land-order skips.

The corrected diagnostic replay kept both T5 wins/digests **and exact
control charged units** (1,172,915 + 2,759,975 = 3,932,890). A same-binary
run with the diagnostic **off** reproduced all three values for each hand.
The census is therefore a branch-reach
measurement, not a deterministic work A/B or a gate. The pre-apply
opportunity is potentially broader than the multi-uniform or pre-Sun land
trials, but the 94,164 exact matches can arise from distinct cast orders,
unpayable tails, or cross-family transpositions. None is yet a semantic
identity. Next, record which earlier plan kind each `kOther` exact repeat
collides with and whether its own apply dropped a cast; trace a few
high-frequency collision shapes before proposing a pre-apply decline.
Raw corrected captures: `autonomous_worker/base_cand_quiet_{on,off}_i7_i26.*`;
the earlier `base_cand_i7_i26.*` is superseded.

### Ordinary base collision provenance and chain-collapse control (2026-11-28)

Extended the default-off, read-only `MTG_BASE_CAND_CENSUS=1` to retain the
first candidate kind for each exact post-apply key and observe whether the
current apply dropped a cast. Release `mtg` built with `./build.sh release --
--target mtg`. A same-binary locked i7/i26 replay preserved both T5 wins,
digests (`b2f522a4576bacc1`, `f02977cc99152195`), and **3,932,890**
combined charged units. The diagnostic still calls only `ExhaustedQuiet()`
to classify budget status; it does not touch the bind watermark.

Of **94,164** exact-key ordinary base skips, the first key holder was another
ordinary base in **89,100**, an extra-turn cast in **3,916**, a breakpoint
continuation variant in **1,121**, and a tutor cast in **27**. Only **223**
current applies dropped a cast (0.24% of these skips), so the dominant
mechanism is not a later unpayable cast disappearing. Bounded samples include
apparently identical Exploration and pass signatures, but `PlanCopySig`
omits physical-copy handles and other apply fields; identical text is not
a plan-identity proof. Raw capture: `base_cand_collision_on_i7_i26.*`.

The existing whole-list dedup census, run on the same locked hands, recorded
855,314 post-apply candidates and 208,896 duplicate states. It recognized
162,511 duplicates as copy permutations, yet also found **394,123**
copy-signature matches with *different* final states. Its full-fingerprint
non-breakpoint census found 11,918 repeats, of which **9,167** had different
final states. These forbid a broad copy-blind or fingerprint-only pre-apply
skip. Only 984 of 208,896 duplicate states were caused by the current apply
dropping a cast. The 94,164 base skips are already removed after apply, so
they are an application/list-building opportunity, not 94,164 missing
scored continuations. Raw capture: `base_cand_dedup_i7_i26.*`.

As a small proof-scoped check, enabled the existing default-off
`MTG_BP_W0_CHAIN_COLLAPSE=1`. It reported **5,544** skipped wave-0 chain
variants, but saved only **31** of **3,932,890** charged units (0.00079%) on
locked i7/i26. Same-binary control and trial kept both T5 wins and exact
digests; control units were 1,172,915 + 2,759,975, trial units 1,172,915
+ 2,759,944. Separate-run CPU was control 86,121 ms and trial 85,052 ms,
not a causal CPU comparison under contention. The proof scope excludes
empty chains, multi-breakpoint cases, and cut-sensitive continuations; do
not widen it without a new argument. No behavior change adopted. Raw
captures: `chain_{control,collapse}_i7_i26.*`.

Next: identify an apply-relevant exact identity within the 89,100
ordinary-base-to-ordinary-base collisions. Compare all action/pin/physical
copy fields, rather than `PlanCopySig` or the current fingerprint alone;
measure how many candidates that identity would cover and whether the first
evaluation closed without a budget bind. If the identity covers only a
small share, shift to the higher-reach candidate enumeration/rollout
geometry rather than paying for another low-reach pre-apply lever. Preserve
full-play bottoming and first-win quality.

### Chain `ci<0` versus explicit Empty: sibling census (2026-11-28)

Main-session guidance identified a potential sibling for the unresolved
wave-0 chain arm: an explicit `kBpEmptyChoice` variant at `bp_at=0` is emitted
before chain variants. The chain slot with `ci<0` falls through to the same
empty `Plan{}` at the first eligible breakpoint. The two arms are not yet
proved equivalent: `bp_all` can make chain empty a *later* breakpoint too,
and `resolved_by_plan` differs between the explicit Empty arm and the chain
fallback. Site 8 reads that distinction. A pre-apply skip also needs a
budget-clean sibling and any route-tape/continuation metadata checked.

Added a **read-only** sibling-count census within the existing default-off
`MTG_BP_W0_CHAIN_COLLAPSE=1` path. It records the explicit Empty arm's
class-on breakpoint count and classifies the negative-chain misses. Release
`mtg` built. Locked full-play seed2002/i7 and i26 retained exact T5 wins,
digests, and the prior chain-setting **1,172,915 + 2,759,944** charged units.
Of **112,677** chain `ci<0` consultations, **9,745** had an observed explicit
Empty sibling that reached at most one class-on breakpoint; zero observed
siblings reached 2+, and **102,932** had no Empty measurement. The large
missing group is consistent with earlier pre-apply folds of Empty, including
the existing playout wave-0 fold, which separately reported 165,943 Empty
skips and 113,729 chain-empty skips on these hands. Those counters are not an
overlap cross-tab; no saving is yet claimed. The 9,745 is only a potential
identity count, not a validated skip. Raw capture:
`autonomous_worker/chain_empty_census_i7_i26.*`.

Next: cross-tab each negative-chain candidate against the playout fold's
reason, then compare its exact post-apply key to the actual explicit Empty
sibling in the 9,745 observed cases. Include a site-8/resolved-by-plan
counter and budget-bind watermark. Only test a pre-apply skip if the same
state and metadata are proved and the predecessor evaluation closed cleanly.

### Chain-empty overlap and exact-key check; base identity ceiling (2026-11-28)

The new read-only cross-tab resolved the previous **102,932** missing Empty
measurements: all were explicit Empty arms already declined by the adopted
playout wave-0 fold, which had measured the base's breakpoint count. Carrying
that count into the census, all **112,677** negative-chain consultations had
an Empty sibling with <=1 class-on breakpoint. Of them, **102,932** chain
arms were themselves already skipped by the playout fold. The remaining
**9,745** reached application: 8,187 were observed at the lookahead
playout-fold check with no skip, and 1,558 were outside that check. All
**9,745/9,745** produced the *same
exact post-apply key* as their actual explicit Empty sibling (zero different,
zero missing). This was a read-only comparison; no branch was removed.

The matching key is necessary but not sufficient for a pre-apply identity.
`resolved_by_plan` is snapshotted before the chain fallback sets `resolved`,
so chain `ci<0` returns false while explicit Empty returns true. The callers
read this bool at sites 5, 8, and 9, and route/continuation metadata may
not be in the state key. A safe skip would require first-site and metadata
proof plus a budget-clean sibling; its *maximum newly avoided applies* on
these two hands is 9,745, because 102,932 are already folded. The original
positive-chain collapse saved only 31 charged units on the same hands. No
chain-empty behavior trial was adopted. Raw captures:
`chain_empty_{overlap,key}_i7_i26.*`. Both runs preserved the prior chain
setting's T5/T5 wins, digests, and 1,172,915+2,759,944 units exactly.

The next read-only census compared actual `Plan` members for the 89,100
ordinary-base-to-ordinary-base exact-state collisions. **74,501** pairs had
identical `actions`, **86,818** identical `land_to_play`, but **zero** were
memberwise-equal `Plan`s. `Plan::operator==` includes `bp_self` (a positional
permutation witness), value, and other scheduling metadata, so zero full
equality is *not* evidence that no apply-relevant identity exists. This
diagnostic did not yet count the action+land intersection or identify which
remaining fields differ. Release `mtg` built; locked i7/i26 retained exact
T5 wins, digests, and **1,172,915+2,759,975** units with the chain flag off.
Raw capture: `base_cand_identity_i7_i26.*`.

Next: measure action+land intersection and a field-diff frequency for base
collisions, separating apply inputs from value/order/bp_self metadata. Use
the existing `PbVerifyFieldDiff` field list as an audit aid, not as a lossy
identity. Only consider a pre-apply skip when every apply-relevant field and
the prior evaluation's clean status are covered; otherwise pivot to a
higher-reach semantic prune. Full-play bottoming and first-win quality
remain the admission bar.

### Ordinary base field differences and active-Sun Karoo fan (2026-11-28)

Read-only field census on the same locked full-play i7/i26 found **72,403**
base-to-base exact post-apply collisions with the same action list and land
name (of 89,100 base/base collisions). Their differing `Plan` fields were
`bounce_choice` 60,508, `bp_wave0` 43,591, `land_slot` 6,340,
`bp_base` 3,793, `bp_all` 3,397, `cast_trigger_target_choice` 1,942,
`bp_choice` 322, and `bounce_group` 12; counts overlap. This is a post-apply
collision census, not a pre-apply identity proof. The existing bounce fold
cannot remove choices when no Karoo trigger resolves, because it needs a
resolved bounce index from the first sibling.

The Karoo bounce axis reads the printed `etb_bounce_land` property when it
fans plans. With Blood Sun active, `EffectiveLandDef` removes that ability.
Read-only counts found **160,133** fan emissions under active Sun, including
**65,667** on plans with no spell or breakpoint actions. Of the 60,508
same-action/land exact collisions differing in bounce choice, **60,189**
began with Sun active and **43,984** also had no actions. The diagnostic run
kept i7/i26 T5/T5, exact digests, and 1,172,915+2,759,975 units.

A default-off `MTG_BOUNCE_ACTIVE_SUN_LANDONLY=1` trial declines the bounce
fan only when the plan has no casts or breakpoint actions and the land's
effective definition in the current state has no bounce. With no intervening
actions, an already-active Sun remains active as the land enters; the omitted
bounce pins are inert. Release `mtg` built. Same-binary locked control/trial
preserved both T5 wins and digests. Control units were **1,172,915 +
2,759,975 = 3,932,890**; trial **1,139,969 + 2,718,909 = 3,858,878**,
saving **74,012 (1.88%)**. Sequential summed CPU was 83,997 versus 83,458 ms;
contention makes that noncausal. Raw captures:
`autonomous_worker/base_cand_bounce_i7_i26.*` and
`autonomous_worker/sun_bounce_{base,trial}_i7_i26.*`.

The flag stays default off pending 12 first-turn references and paired blind
and nonblind quality/cost sampling. If these pass, measure same-run CPU; widen
to plans with casts only after proving the Sun cannot leave before the Karoo
enters. The last full gate remains **3.374x Hinata**; mulligan generation has
not started and the pass marker is absent.

### Active-Sun Karoo quality screen and land-first proof scope (2026-11-28)

The default-off land-only flag passed **12/12** saved first-winning-turn
handoffs under the current gate flags. Same-binary blind 100 (seed2002/3003,
50 each) kept **all 100 per-game win turns and digests**; charged units fell
from **38,637,960 to 38,063,423**, saving **574,537 (1.487%)**. Same-binary
nonblind 100 likewise kept every win turn/digest; charged units fell from
**33,829,658 to 33,477,654**, saving **352,004 (1.041%)**. Sequential summed
CPU rose 3,097,028→3,160,712 ms blind but fell 2,697,212→2,674,754 ms
nonblind. This contradiction is consistent with contention; neither is a
same-run CPU gate or a causal estimate. Full-play bottoming depth/budget were
unchanged. Raw captures: `autonomous_worker/sun_bounce_refs12.*`,
`sun_bounce_{blind,nonblind}100_{base,trial}.*`.

Source audit: `LandPlay.cpp` computes `EffectiveLandDef` immediately before
entry and reads its projected `etb_bounce_land` for the trigger. Both
`ApplyPlanDirect` and `AIEngine::TakeTurn` check that effective definition
before choosing whether a Karoo is deferred. If Sun is already active and
`land_slot == 0` with no pre-land search actions, both play the land **before
casts or cast breakpoints**; no same-plan cast can remove Sun first. This is a
broader, generic proof scope than land-only, without assuming Ulamog is
opponent-only. For `land_slot != 0`, the land may enter after casts and
breakpoint continuations, so initial Sun alone is insufficient. Added a
separate default-off `MTG_BOUNCE_ACTIVE_SUN_LANDFIRST` trial plus read-only
fan count; build/locked A/B are the immediate next measurements. No broader
cast-plan rule has been adopted. The last full gate remains 3.374x Hinata;
no mulligan generation or pass marker.

### Land-first active-Sun bounce trial and T1 Exploration recovery (2026-11-28)

After the land-only prune, a read-only census found **93,318 of 96,797**
remaining active-Sun Karoo bounce fan emissions on locked i7/i26 were
`land_slot == 0` with no pre-land search actions. Under that scope, both
`ApplyPlanDirect` and `AIEngine::TakeTurn` see the effective Karoo definition
with Blood Sun active, then play it **before any casts**. `LandPlay` reads the
same effective definition immediately before entry and the bounce trigger is
absent. This proof does not rely on the provider's conditional Ulamog
opponent-target heuristic; deferred Karoo slots are excluded. Added
default-off `MTG_BOUNCE_ACTIVE_SUN_LANDFIRST=1`.

Same-binary locked i7/i26 comparison on top of land-only preserved both T5
wins; i26 chose a different same-turn line. Charged units fell from
**3,858,878 to 3,531,144**, saving **327,734 (8.49%)**. Twelve saved
first-winning-turn references passed. A same-binary 100-game blind pair
saved **382,796/38,063,423 (1.01%)** charged units, but seed2002/index5
slipped T4→T5. Seed3003/index1 improved T7→T6; seed2002/index30 and
index41 changed digest on the same winning turn. The new rule stays off.

The corrected index5 one-game replay uses shuffle seed **2007** and global
game index **5** (the batch's base seed2002 plus local index5). The kept
opening hand is identical in both arms; no bottom choice is involved. Control
T1 plays Copperline Gorge, casts Exploration, then plays Rakdos Carnarium and
wins T4. Trial T1 only plays Copperline Gorge and wins T5. Raising the
trial's one-game budget from 20 to 80 ms did not recover T4. An earlier
seed2002/index5 focus was a different shuffle and is not evidence for this
regression.

The existing T1 Exploration filter treats an unpayable held Grim Tutor or
Diabolic Revelation as a competing spell, so it does not prioritize the
Exploration+Karoo plan for this hand. Added default-off
`MTG_BLOODSUN_T1_EXP_WITH_TUTOR=1` to ignore just those two tutors in that
T1 test; the payable <=2 mana competitors and Blood Sun remain blockers.
With both bounce flags enabled, this refinement restored index5's exact T4
digest and T1 line. Its 12 saved first-turn references passed. A 100-game
blind sample of the combined arm is running; no adoption or CPU gate claim
until its per-game quality and broader cost are known. Raw captures:
`autonomous_worker/sun_bounce_landfirst_{control,trial}_i7_i26.*`,
`sun_bounce_landfirst_{refs12,blind100_{control,trial}}.*`,
`sun_bounce_i5_{control,trial}_correct.*`,
`sun_bounce_i5_tutorfix.*`, and `sun_bounce_tutorfix_refs12.*`.

The combined T1-refinement + land-first + land-only arm then completed blind
100. It retained **every first winning turn** against the land-only control;
seed3003/index1 improved T7→T6 and seed2002/index30 and index41 had
same-turn digest changes. Seed2002/index5 recovered the original T4 and
exact digest. Charged units were **37,654,861** versus the land-only
**38,063,423** (saving **408,562, 1.073%**); against the original
no-bounce-flag control of 38,637,960, the combined saving is **983,099,
2.545%**. A nonblind 100 trial is running next. No CPU gate claim from
sequential runs. Raw capture: `autonomous_worker/sun_bounce_tutorfix_blind100.*`.

The combined arm also completed nonblind 100 with **no delayed first wins**;
seed3003/index1 improved T7→T6 and four other games changed line/digest on
their original winning turns. Charged units were **32,385,077** versus the
land-only control's **33,477,654**, saving **1,092,577 (3.264%)**; versus
the original no-bounce-flag control of 33,829,658, saving **1,444,581
(4.270%)**. Its sequential summed CPU was 2,482,594 ms versus the
land-only control's 2,674,754 ms, but contention prevents causal attribution.
Raw capture: `autonomous_worker/sun_bounce_tutorfix_nonblind100.*`.

A full 630-game Blood Sun/Hinata **same-run CPU gate is now running** with
the combined flags, the existing full-play-depth/budget manifest, and 24
workers. Its output is `autonomous_worker/sun_bounce_tutorfix_fullgate.*`.
Only its completed CPU ratio can replace the last verified 3.374x result;
no mulligan generation or pass marker until it is <3x with quality intact.

### Active-Sun bounce full same-run gate (2026-11-28)

The combined default-off arm (`MTG_BOUNCE_ACTIVE_SUN_LANDONLY=1`,
`MTG_BOUNCE_ACTIVE_SUN_LANDFIRST=1`, and
`MTG_BLOODSUN_T1_EXP_WITH_TUTOR=1`) completed the existing **630-game,
8-job same-run** manifest with `nproc=24`. The worst ordinary Blood Sun
depth-5 block was seed2002: **1,457,293 CPU ms / 50 = 29,145.86 core
ms/game**. The paired ordinary Hinata depth-5 blocks totaled **1,074,249
+ 1,550,889 CPU ms / 300 = 8,750.46 core ms/game**. The admission ratio is
**3.33078x**, down from the prior 3.374x, but above 3x; about **9.93%**
further Blood Sun CPU reduction is needed at this Hinata denominator.
The two ordinary Blood Sun d5 seed blocks had **no first-win delays** versus
the prior full gate; seed3003/index1 improved T7→T6, and same-turn digests
changed on six games per block. Blood Sun 2HG d5 had no win-turn changes.
The secondary d3 Blood Sun block had a **seed2002/index26 T5→T6 delay**;
that is a quality limitation of this arm at depth 3, distinct from the
ordinary depth-5 admission result. Twelve saved first-winning-turn
references had passed before the gate. All bottoming settings remained
full-play. The simultaneous load changed both decks' CPU totals and some
Hinata digests, so the ratio is the completed same-run measurement, not a
causal estimate from separate sequential batches. Raw output and per-job
wins/units: `autonomous_worker/sun_bounce_tutorfix_fullgate.*` and
`sun_bounce_tutorfix_fullgate/`.

The combined arm stays default off. No mulligan generation has started and
the pass marker is absent. A read-only i7/i26 base-collision census is
running with the three flags to measure remaining duplication after the
bounce fan cut. Prior same-action/land exact collisions were 72,403, with
60,508 differing in bounce choice and 43,591 in `bp_wave0` (overlapping).
The census will bound remaining base/continuation headroom before another
lever; it does not change branch behavior.

The two-hand read-only census completed with the combined arm: i7/i26 kept
their T5 wins, with **1,128,035 + 2,476,744 = 3,604,779** charged units.
This differs from the earlier nondiagnostic locked total because the current
runner's T1 tutor refinement and full gate flags are included; it is a
same-configuration census, not an A/B saving. Same-action/land exact
base-to-base collisions dropped from the prior **72,403 to 15,974**. Among
these, 4,670 differed in `bounce_choice`, 5,761 in `land_slot`, and 4,943 in
`bp_wave0` (overlap). The active-Sun Karoo fan remaining after both bounce
cuts was only **3,689** emissions, none land-first or no-action. Thus
extending the bounce rule to deferred casts has little remaining reach on
these expensive hands and would require a more complex timing proof. The
remaining identical-action/land collision family is smaller than the
already removed family; focus next on higher-reach base cast/land/pass or
breakpoint continuation semantics, rather than a general exact-state memo
or a wider bounce exception. Raw capture:
`autonomous_worker/sun_bounce_remaining_census_i7_i26.*`.

A one-hand d3 index26 land-only replay is running to isolate the gate's
T5→T6 secondary quality regression from the wider land-first/T1 arm.

The d3 index26 isolation finished under the exact runner, seed2028 and
global index26. **Land-only** kept T5 (digest `942b9625528f079e`,
2,653,552 units). **Land-only + land-first**, without the T1 tutor flag,
also kept T5 (digest `341d4bd308e6a64d`, 2,319,348 units). The full-gate
combined arm with the T1 tutor flag had T6 (digest
`b37f44534f667124`), so the delay is caused by that flag or its
interaction with the bounce cuts, not by land-first alone. This is a
single-hand attribution, not a revised d3 population screen. Next trace
index26's T1 choices under both arms and refine the T1 predicate using a
visible hand/board condition that preserves index5's T4 rescue; avoid a
depth-specific exception. Raw captures:
`autonomous_worker/sun_bounce_i26_d3_{landonly,landfirst}.*`.

### Karoo gate quality under external 12-core contention (2026-11-28)

The user reports a second container occupying about **12 cores overnight**.
The 3.374x and 3.33078x full gates ran at different load; their ratio
difference is **not a causal speedup estimate**. The latter is a valid
same-run Blood Sun/Hinata observation and plainly fails the 3x bar.
Matched on/off comparisons use charged work, and any later narrow CPU pass
needs an interleaved same-run control or comparable-load repeat before
starting mulligan generation. Sequential CPU and wall time are not used as
admission evidence.

The corrected seed2007/global-index5 blind regression had **zero bottoms**
on both arms. Without the bounce cut, T1 was Copperline Gorge,
Exploration, Rakdos Carnarium and the game won T4; with land-first bounce
and no T1 tutor ordering, ordinary full-play T1 was only Copperline Gorge
and the game won T5, even at 80 ms. A diagnostic `force_mulligan="0:"`
replayed that identical seven-card hand under both arms. The bounce-off
control and bounce-on/no-T1 arm both chose the T1 Exploration+Rakdos route,
won T4, and had the **same digest `8f99358ee893f558` and 23,772 charged
units**. This is a direct same-hand T4 witness under the prune: the Karoo
cut did not remove the line. Forced replay bypasses expensive bottoming and
is diagnostic only; it cannot stand in for the full-play gate. Enabling the
T1 provider ordering in an unforced game had already restored the original
T4 line/digest. Raw captures: `autonomous_worker/forced_i5_base.*`,
`forced_i5_i26_{no_t1,t1}.*`, and the corrected i5 traces.

The d3 seed2028/global-index26 hand was initially misattributed to the T1
flag by comparing a one-game focus with the older full gate. Under the
current 12-core external load, **three matching 50-game d3 batches** found:

| Arm | Charged units / 50 | i26 bottom | i26 result |
| --- | ---: | --- | --- |
| no bounce cut, T1 off | 13,347,138 | Gorge + Exploration | unwon |
| land-only + land-first, T1 off | 13,870,535 | Gorge + Grim Tutor | T6 |
| land-only + land-first, T1 on | 13,710,058 | Gorge + Grim Tutor | T6 |

Both bounce arms had the **same 50 per-game winning turns and digests**;
versus the matching no-bounce batch, only i26 changed, from unwon to T6,
with no delays. The T1 flag therefore did **not** cause the d3 batch T6.
The one-game focus with T1 off and on bottomed Gorge+Exploration and won
T5 in both arms. This establishes a **batch-load-sensitive bottom choice**,
not a directly pruned T5 line. The old full gate's d3 T5 was measured at a
different load, so its comparison to the new full gate cannot attribute a
quality loss to the bounce cut.

Both bottom choices were locked under both T1 arms. `force_mulligan="2:17,41"`
(Gorge+Grim) gave the **same T6 digest `b37f44534f667124`** in both;
`force_mulligan="2:17,30"` (Gorge+Exploration) gave the **same unwon digest
`31fb93480ca91f4d`** in both. The forced Gorge+Exploration replay followed
the unforced T5 path through the first T5 extra turn, then missed the later
Revelation continuation; bottoming rollouts warm a shared solve table, so
forced play is not a proof that the unforced T5 route is illegal. Actual
unforced one-game traces showed that T5 route. The first T5/T6 fork in the
50-game batches is **bottom policy**, not a T1 action: both bottom choices
play Graven Cairns on T1. Raw captures: `autonomous_worker/d3_50_{base,no_t1,t1}.*`
and trace dirs, `forced_i26_grim_{no_t1,t1}.*`, `forced_i5_i26_{no_t1,t1}.*`.

A blind depth-3 one-game index26 check with no bounce cut versus the combined
arm bottomed Lotus Field+Dimir Machinations in both, followed the same
T1/T2 line, and was unwon with the **same digest `f9fdd2b537148a9c`**.
Charged units were 1,045,513 versus 1,044,409. This blind hand gives no
evidence of a nonclairvoyant first-win loss; it does not make the
clairvoyant bottom forecast reliable. Raw captures:
`autonomous_worker/i26_d3_blind_{base,trial}.*` and trace dirs.

The bounce/T1 arm remains default off because the full ordinary d5 gate is
3.33078x. The next cost work should target the much larger ordinary
base-cast/land/pass and breakpoint-continuation branches; the remaining
active-Sun bounce fan on i7/i26 is only 3,689. Preserve full-play bottoming
for all admission samples.

A read-only `MTG_NODE_KIND_ATTRIB=1` rerun of locked i7/i26 with the
combined arm preserved both T5 wins/digests and **3,604,779** charged
units, matching the prior combined-arm census. In bottoming trials,
ordinary base casts/lands/pass charged **1,423,646 units (40.7%)**,
breakpoint continuation variants **953,685 (27.3%)**, extra-turn casts
**483,223 (13.8%)**, tutor casts without Revelation packages **314,296
(9.0%)**, breakpoint children **202,562 (5.8%)**, and Revelation packages
**111,288 (3.2%)**. These overlapping attributed scopes reinforce the
next target: instrument the ordinary-base plan list by visible land/cast
context and charged reach, then seek a provider-owned semantic order or
condemnation rule with a same-first-win sibling. The remaining bounce fan
and chain-empty overlap are too small on these hands. Raw capture:
`autonomous_worker/sun_bounce_nodekind_i7_i26.*`.

### Ordinary-base charged-reach shape and composition audit (2026-11-28)

The current `run_rev_cont_pair.sh` gate runner already exports the three
guarded active-Sun land-hold flags: `MTG_BLOODSUN_ACTIVE_SUN_USE_DROP=1`,
`MTG_BLOODSUN_ACTIVE_SUN_DROP_BROAD_BOTTOM_TRIAL=1`, and
`MTG_BLOODSUN_ACTIVE_SUN_DROP_KEEP_BOTTOMED_TUTOR=1`. Thus the bounce+T1
blind/nonblind screens, reference check, and 630-game 3.33078x gate already
measure their composition. The earlier 1.4% blind land-hold saving cannot be
added again to the combined arm's result. The bottomed-tutor guard was active
in these samples.

I extended the **read-only**, default-off `MTG_BASE_CAND_CENSUS` at the actual
lookahead candidate charge. It now cross-tabulates real versus bottom trial,
Sun active/held/absent, open land drop, plan land choice, and cast count. It
uses `SearchBudget::ExhaustedQuiet()`; the diagnostic does not call the
side-effecting `Exhausted()`. A targeted `./build.sh release -- --target mtg`
passed. The combined-arm locked i7/i26 replay exactly reproduced both T5
outcomes, both play digests, and **1,128,035 + 2,476,744 = 3,604,779** charged
units. The probe therefore did not change this search path.

Of **415,970** reached ordinary base candidates, **400,466** arose during
full-play bottoming trials. Their visible-state concentration was:

| Bottom-trial class at candidate entry | Charged candidate count |
| --- | ---: |
| Sun active, play land, cast no spell | 179,304 |
| Sun active, play land, cast one spell | 77,955 |
| Sun active, play land, cast two or more spells | 4,272 |
| Sun active, hold land, any cast count | 35,903 |
| Sun held, all land/cast shapes | 55,790 |
| Sun absent, all land/cast shapes | 47,242 |

All recorded candidates had an open land drop **at entry**, so this field
alone cannot distinguish useful land condemnation. These are candidate counts,
not inclusive charged units or removable branches. The active-Sun land-only
class is **43.1%** of reached ordinary bases, but land choice is still real:
different mana production, Fastbond life, and tutor/Sun timing prevent a
generic collapse. The exact-state post-apply census still found only
15,974 same-action-and-land base collisions, including 4,670 differing
bounce choices and 5,761 differing land slots. The bounce trial already
removed the larger proven fan, leaving 3,689 active-Sun bounce fans, none
land-first/no-action.

Next measure active-Sun land-only candidates by *which* land is chosen and
whether a same-turn sibling has at least the same payable casts, with
pre-apply versus post-apply cost separated. Only then try a provider-owned
semantic order/cut. Named tutor-site held-land condemnation remains a
separate candidate; its actual branch cuts were measured, but the broad
rank-5 arm has not passed quality. No new gate ran here. The latest gate
remains **3.33078x Hinata**, with no mulligan launch or pass marker.

### Active-Sun land-only sibling composition (2026-11-28)

The next read-only `MTG_BASE_CAND_CENSUS` extension split each reached
bottom-trial active-Sun land/no-cast candidate by land **name**, whether it
has any other actions, and the genuine land-name alternatives in its
enumerated list. The same list scan also counts repeated variants of the
*same* land name, land-slot variation, and breakpoint metadata. It remains
default off and does not decide or remove a branch. The targeted Release
`mtg` build passed. A locked i7/i26 replay with the combined bounce+T1 arm
again preserved both T5 results, both exact digests, and **3,604,779** charged
units. These counts are reached candidates annotated with their generated
list's sibling set; they are not estimated removable units.

| Land named in reached no-cast candidate | Count | Clean land-only count |
| --- | ---: | ---: |
| Blooming Marsh | 51,285 | 51,133 |
| Scorched Ruins | 34,360 | 34,269 |
| Golgari Rot Farm | 32,532 | 32,312 |
| Graven Cairns | 25,128 | 25,103 |
| Lotus Vale | 16,551 | 16,535 |
| Copperline Gorge | 7,938 | 7,920 |
| Rakdos Carnarium | 7,645 | 7,645 |
| Lotus Field | 2,858 | 2,835 |
| City of Brass | 1,007 | 1,007 |
| **Total** | **179,304** | **178,759** |

For the **178,759** clean land-only reached candidates, **15,879** came
from lists offering only one distinct land name; **68,401** from lists
offering two; **94,479** from lists offering three or more. Thus 91.1% of
these reached candidates have at least one *different* land name as a
sibling. But **161,075** also come from lists with three or more variants
of the *same* named land, and **85,752** carry breakpoint metadata. All
clean land-only candidates use land slot 0. At the list level, 45,466
generated lists had a clean land candidate: 14,722 offered one land name,
16,618 two, 10,687 three, 3,250 four, and 189 five. The name-level
"large-land sibling" count is 84,447 and "small-land sibling" 114,658;
these overlap and say only that an alternative was *offered*, not that it
dominated or was searched.

The concentration is therefore a mix of real land choices and repeated
plan/breakpoint variants; a simple "pick the highest-producing land"
rule would be unjustified. Scorched Ruins, Lotus Vale/Field, one-mana
colored lands, and Karoos have different colored outputs or timing even
under active Sun. Before a provider prune, the next measurement should
partition same-name variants by breakpoint arm and actual post-apply
key/reached continuation, and partition different-name siblings by visible
mana/color requirements and first-win route. Existing post-apply twin
folds must be subtracted from any claimed headroom. Raw capture:
`autonomous_worker/base_land_siblings_i7_i26.{out,err}`. No new full gate;
the last same-run ratio remains **3.33078x** and no mulligan is launched.

The provider already contains a default-off `MTG_BLOODSUN_SUN_LOTUS_OVER_SMALL`
trial that removes one-mana land choices when an active-Sun hand holds Lotus
Vale/Field. It is **not new headroom to claim**: older
`future_cast_no_tutor/lotus_dom_v2_blind30_{control,prune}.out` measured
19,728,581→19,485,459 units (-1.23%) but average win turn
6.8000→6.8333 and changed the digest under that older runner. Its source
comment also records a pre-Sun Grim Tutor choice disturbed by a speculative
future-turn use in seed 7615. That trial's result does not establish the
current combined arm's quality or cost, but it is a concrete reason to
trace first forks and forecast/executor agreement before reusing any broad
"higher mana" dominance rule. Next work should distinguish same-name
metadata variants from actual different-land alternatives, then target a
visible state where the earlier failed fork cannot recur.

### Scorched Ruins versus smaller-land same-list reach (2026-11-28)

The user proposed comparing active-Sun Scorched Ruins (four generic mana,
no sacrifice under Sun) to one-mana lands **when the board already covers
the colored costs**. I instrumented this comparison read-only, requiring a
*clean* Scorched plan and a clean smaller-land plan in the **same generated
list**, and counted the candidates that actually reached charge. An RAII
scope measured each reached candidate's inclusive charged work. These
inclusive subtree units overlap when one candidate opens another nested
candidate; the sums are upper bounds on unique work removable by any cut,
not A/B savings. The targeted `./build.sh release -- --target mtg` passed.
The combined-arm locked i7/i26 replay again preserved both T5 wins, both
exact digests, and **3,604,779** units, establishing diagnostic neutrality
for this pair.

**14,697** generated lists offered both clean Scorched and at least one
clean land from Blooming Marsh, Copperline Gorge, Graven Cairns, City of
Brass, or Overgrown Tomb. Reached candidates in those lists were:

| Land branch | Reached | Inclusive charged units | Breakpoint metadata present |
| --- | ---: | ---: | ---: |
| Scorched Ruins | 29,917 | 83,667 | 15,298 |
| Blooming Marsh | 21,568 | 75,296 | 10,943 |
| Copperline Gorge | 2,103 | 3,296 | 1,288 |
| Graven Cairns | 14,672 | 71,638 | 7,122 |
| City of Brass | 763 | 932 | 467 |

The Blooming+Copperline subtree total is **78,592 inclusive units**, at
most **2.18%** of the locked pair's 3,604,779 units even if every such
subtree were removable; overlap and post-apply folds reduce the realizable
gain. Graven Cairns is a filter land and City makes any color, so neither
is an interchangeable one-mana colored land. The observation has not yet
been generalized to a representative ordinary population.

A second read-only subdivision counted paired candidates whose current
hand had **no usable nonland card**. It found **zero** for every land branch
above. Thus a conservative no-held-spell dominance guard has no reach in
these expensive hands, and every reached comparison may depend on color
requirements of held spells. I did not adopt a Scorched land prune. To
refine this candidate further would require a visible colored-payment
sufficiency proof and a broader population reach census, then paired
quality/bottoming checks. The older Lotus-over-small T7→T8 result began
with a **bottom-policy reversal** (control retained Lotus Vale; trial
bottomed it), so both fixed bottom versions must be replayed under both
arms before deriving a guard from it. The current trial has not enabled
that flag. Next cost work moves to same-name plan/breakpoint variants,
which are more numerous and may admit exact pre-apply folding.

### Rank-zero breakpoint variants inside the ordinary-base census (2026-11-28)

`nodekind::KindOf` classifies `bp_choice >= 1` as a breakpoint variant but
leaves rank-zero (`bp_choice == 0`) in `kOther` when the plan has at most one
land and no tutor/turn cast. A default-off `MTG_BASE_CAND_CENSUS` extension
now records negative, zero, and positive `bp_choice` separately, also splitting
`bp_all`. The corrected **nonblind**, combined bounce+T1 locked i7/i26 replay
preserved both T5 results, the exact digests `b2f522a4576bacc1` and
`ca69d21c78aca0b9`, and **3,604,779** charged units. Build:
`./build.sh release -- --target mtg`; raw capture:
`autonomous_worker/bpclass_nonblind_i7_i26.*`.

| Reached `kOther` candidate class | Negative choice | Rank zero, `bp_all=0` | Rank zero, `bp_all=1` | Positive choice |
| --- | ---: | ---: | ---: | ---: |
| All charged candidates | 221,945 | 146,431 | 47,594 | 0 |
| Clean active-Sun land-only, bottoming | 93,007 | 75,086 | 10,666 | 0 |

Thus **194,025/415,970 (46.6%)** of the charged “ordinary” family are
actually rank-zero breakpoint variants; **85,752/178,759 (48.0%)** of clean
active-Sun land-only candidates are rank-zero. This exactly accounts for the
prior `bpmeta=yes` count in that slice. Their `bp_all` 10,666 subgroup can
settle later sites differently from a one-site variant. Same-name plan
multiplicity is therefore largely breakpoint metadata, not duplicate land
choices. A pre-apply fold must compare the `bp_choice`, `bp_all`, site/return
semantics and exact post-apply key, not merely land name, action list, or
`nodekind::kOther`. Remaining negative-choice candidates are the more
plausible base-plan scope, but their same-name multiplicity and charged cost
still need direct measurement.

Two first runs accidentally set `RUN_BLIND=1`; their T9/unwon outcomes and
~2.2m charged units describe a different blind search and **are not the
locked nonblind baseline**. They are kept as `bpclass_{i7_i26,arm1_i7_i26}.*`
for audit, not used to infer a regression or saving. No behavior prune was
adopted and the last full same-run gate remains **3.33078x Hinata**.

### Inclusive charged work by actual breakpoint class (2026-11-28)

The rank-zero split above counted candidates, not their cost. I extended the
same default-off census with an RAII scope from each charged `kOther` candidate
through its subtree, including the one-unit candidate charge. The scope is
read-only; a targeted `./build.sh release -- --target mtg` passed, and the
**same nonblind** locked i7/i26 pair again kept T5/T5, the exact digests, and
**3,604,779** charged units. Raw capture:
`autonomous_worker/bpclass_work_i7_i26.*`.

| `kOther` candidate scope | Negative choice inclusive units | Rank-zero, `bp_all=0` | Rank-zero, `bp_all=1` | Rank-zero share of these scopes |
| --- | ---: | ---: | ---: | ---: |
| All charged, real + bottom trials | 2,771,530 | 710,193 | 157,303 | 23.8% |
| Clean active-Sun land-only, bottom trials | 485,996 | 263,970 | 16,709 | 36.6% |

These are **inclusive** subtree units. Nested candidate scopes credit units
again, and the all-`kOther` sum 3,639,026 even exceeds the pair's total
3,604,779. The clean-land scopes are a subset and must not be added to the
all-candidate row. They cannot be compared directly to the old node-kind
**exclusive** 40.7% share or used as a savings estimate. They do show that
rank-zero plans carry substantial downstream work, especially in the clean
active-Sun land slice, and that calling the whole node-kind row plain base
cost is incorrect. A precise revision of the 40.7% exclusive share would
require splitting node-kind's innermost-credit stack by `bp_choice`. The next
prune search should measure charged work and same-name multiplicity among
true negative-choice bases separately, while continuing to treat rank-zero
`bp_all`/site/return semantics as distinct. No behavior rule was enabled;
full same-run gate remains 3.33078x.

### True-base same-name land multiplicity closes a proposed fold (2026-11-28)

The prior 161,075 clean active-Sun land-only candidates with three or more
same-name variants mixed true bases with rank-zero breakpoint variants. I
extended the default-off census to count **only `bp_choice<0` clean land
plans** of the same name in the same generated list. It also records which
reached negative-choice candidates actually invoke `ApplyPlanDirect`, the
charged units during that apply, and inclusive subtree units. The targeted
Release `mtg` build passed. The nonblind combined-arm locked i7/i26 replay
preserved both T5 wins, exact digests, and **3,604,779** charged units.
Raw capture: `autonomous_worker/neg_same_i7_i26.*`.

| Same-name true-base plans in list | Reached | Applied | Charged apply units | Inclusive subtree units |
| --- | ---: | ---: | ---: | ---: |
| One | 93,007 | 93,007 | 88 | 485,996 |
| Two | 0 | 0 | 0 | 0 |
| Three or more | 0 | 0 | 0 | 0 |

Thus the **93,007** negative-choice clean active-Sun land-only candidates
have no same-name true-base sibling to fold on these two hands. The earlier
same-name multiplicity is entirely in the rank-zero metadata variants for
this reached population. `ApplyPlanDirect` charged only **88** units across
the 93,007 applies; that is a charged-unit observation, **not** a CPU timing
of apply, which may perform uncharged work. Inclusive subtree units overlap
and cannot be claimed as removable savings. A same-name pre-apply base fold
has zero measured reach here, so the next work should target semantically
prunable **different-land** base choices or broader breakpoint continuation
families, with the return/site semantics and first-win quality preserved.
The full same-run gate remains **3.33078x Hinata**; no behavior cut, profile,
or pass marker.

### Rank-zero continuation reach and existing folds (2026-11-28)

A further default-off `MTG_BASE_CAND_CENSUS` extension counts generated
`nodekind::kOther` rank-zero variants (`bp_choice==0`), their apply reach by
**enabled-class breakpoint count**, and post-apply exact/land-twin key
collisions. The site count uses the existing per-apply
`g_bp_classon_last - classon_before` delta; it does not attribute a named
site or prove a particular continuation is redundant. The targeted Release
`mtg` build passed. The corrected nonblind combined-arm locked i7/i26 replay
again kept T5/T5, exact digests, and **3,604,779** charged units. Raw capture:
`autonomous_worker/rank0_reach_i7_i26.*`.

| `bp_all` | Generated list entries | Reached charge/apply | Enabled sites 0 / 1 / 2+ | Post-apply unique / exact dup / land twin | Post-apply cuts |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 161,155 | 146,431 | 0 / 98,837 / 47,594 | 79,084 / 14,451 / 52,896 | 67,347 |
| 1 | 161,155 | 47,594 | 0 / 0 / 47,594 | 25,301 / 10,781 / 11,512 | 22,293 |

The **113,561** generated uniform (`bp_all=1`) entries that did not reach
charge are consistent with the existing one-site uniform collapse; all
surviving uniform variants reached two or more enabled sites. The single-site
arm also lost **14,724** entries before charge. All charged rank-zero
variants applied and reached at least one breakpoint. For both arms combined,
**89,640** candidates were already cut after apply: **25,232** exact-key
duplicates (14,451+10,781) and **64,408** land twins (52,896+11,512).
Moving **every** current post-apply cut before charge could avoid at most
89,640 one-unit candidate charges on this locked pair, **2.49%** of
3,604,779 units, plus uncharged apply/copy CPU. This is a loose ceiling,
not a measured A/B saving: many land twins require the clean cut-watermark
proof and the 25,301 surviving uniform branches may carry distinct second
site effects. The next read-only step is to classify the exact-key collision
predecessor (base, rank-zero single-site, or other) and its site/return
semantics, but a narrow rank-zero pre-apply fold alone is unlikely to close
the approximately 10% CPU gate gap. Broader base/continuation search geometry
remains the priority. No behavior rule was enabled; same-run gate remains
3.33078x.

### Measured thread CPU before rank-zero post-apply cuts (2026-11-28)

The previous 2.49% candidate-charge ceiling omitted uncharged state-copy, apply, and key work. A default-off `MTG_BASE_CAND_CENSUS` probe now times `CLOCK_THREAD_CPUTIME_ID` from the `GameState` copy to the post-apply `LandTwinDup` outcome, with `ApplyPlanDirect` separately timed. This is direct thread CPU under the reported external ~12-core contention. It is a **loose upper bound** on avoidable work: a sound pre-apply fold may need its own checks; the timed span includes bookkeeping and diagnostic overhead; and some uniform variants have 2+ enabled breakpoint sites with distinct provenance/return behavior. It is not an A/B speedup.

The targeted Release `mtg` build passed. In the same nonblind locked i7/i26 combined-arm replay, both wins remained T5, digests remained `b2f522a4576bacc1` / `ca69d21c78aca0b9`, and charged work remained **1,128,035 + 2,476,744 = 3,604,779**. Raw capture: `autonomous_worker/rank0_cpu_i7_i26.*`.

| `bp_all` | Post-apply outcome | Candidates | Copy-to-key thread CPU | Apply thread CPU |
| --- | --- | ---: | ---: | ---: |
| 0 | unique | 79,084 | 2.740 s | 2.115 s |
| 0 | exact duplicate | 14,451 | 0.531 s | 0.460 s |
| 0 | land twin | 52,896 | 1.320 s | 0.921 s |
| 1 | unique | 25,301 | 2.763 s | 2.534 s |
| 1 | exact duplicate | 10,781 | 0.680 s | 0.633 s |
| 1 | land twin | 11,512 | 1.023 s | 0.929 s |

The **89,640 already-cut** candidates spent **3.555 s copy-to-key**, including **2.944 s apply**, in a diagnostic pair whose summed game CPU was **137.186 s**. Even full pre-apply removal of that timed span is **2.59%** of this pair's observed CPU; actual gain would be lower unless it also avoids work outside the timed span. The uniform arm is expensive per apply because all its reached candidates saw multiple enabled sites; site count cannot establish equivalence. This measures the earlier uncharged-CPU caveat and ranks a narrow rank-zero pre-apply fold below broader provider/continuation semantic cuts for the remaining roughly 10% same-run gate gap. No behavior prune or mulligan profile was launched; full gate remains **3.33078x**.

### True-base post-apply CPU separates duplicates from semantic choices (2026-11-28)

I extended the default-off rank-zero thread-CPU probe to `nodekind::kOther` plans with `bp_choice<0` (true bases), at the same candidate host and post-apply `LandTwinDup` check. The targeted Release `mtg` build passed. Under the current combined arm and **nonblind** locked seed2002/i7+i26 full-play settings, both T5 wins, digests `b2f522a4576bacc1` / `ca69d21c78aca0b9`, and **3,604,779** charged units remained exact. Raw capture: `autonomous_worker/base_cpu_i7_i26.*`.

| True-base post-apply outcome | Candidates reaching check | Copy-to-key thread CPU | `ApplyPlanDirect` thread CPU |
| --- | ---: | ---: | ---: |
| Unique state | 181,047 | 13.290 s | 12.214 s |
| Exact duplicate | 12,625 | 0.310 s | 0.259 s |
| Land twin | 8 | 0.0004 s | 0.0004 s |

These 193,680 reached post-apply checks are a **subset** of the earlier 221,945 charged negative-choice `kOther` candidates; early exits and other paths do not reach this particular check. The timing uses `CLOCK_THREAD_CPUTIME_ID` and includes diagnostic/bookkeeping overhead, so it is measured local CPU reach, not an A/B saving. This pair's summed diagnostic game CPU was **139.236 s**. Even removing the entire observed copy-to-key span of the 12,633 already-cut true bases would save only about **0.223%** of that CPU, before replacement-check cost or exactness restrictions. The rank-zero cut span was again about 3.556 s, consistent with the preceding run. A narrow exact-duplicate pre-apply fold cannot plausibly close the gate.

The 181,047 **unique** true bases used 13.290 s in copy/apply/key work (9.54% of this diagnostic pair's CPU) and can also carry downstream search. Their land and cast choices are real and require a visible semantic dominance argument; this is the wider target. The previously measured 93,007 clean active-Sun land-only true bases had no same-name true-base sibling and carried 485,996 overlapping inclusive units. Next split those unique true bases by land name and actual same-list **different-name** alternatives, with color/ETB timing and first-win routes retained, before attempting a broad provider cut. The existing Lotus-over-small flag had an older blind bottom-policy regression and is not presumed safe or additive. The last full same-run gate remains **3.33078x Hinata**; no behavior prune, mulligan generation, or pass marker.

### Current Lotus and broad Ulamog target-width screen (2026-11-28)

I retested the existing default-off `MTG_BLOODSUN_SUN_LOTUS_OVER_SMALL=1` against the current combined arm. On locked nonblind seed2002/i7+i26 it retained T5/T5 and exact digests, but i26 charged work **rose** from 2,476,744 to 2,510,063 (+1.35%); i7 stayed at 1,128,035. In the old blind seed7608/i8 sentinel, the current control and trial both won T8 with exact digest and the trial saved only 8,854 of 2,101,910 units (0.42%). The old T7-to-T8 result belonged to an earlier runner and is not the current control. Raw captures: `autonomous_worker/lotus_current_i7_i26.*` and `lotus_current_i8_{base,trial}.*`. The flag remains default off.

To reach unique downstream continuation branches, I added default-off `MTG_BLOODSUN_ULAMOG_OPP_BROAD_FUTURE=1` to `BloodSunProvider::CastTriggerTargetsOpponentOnly`. It removes the root-Sun/held-Sun/no-tutor restriction on the existing opponent-only Ulamog target heuristic, while retaining its controller, human-play, tutor-unpruned, effect, and legal-two-opposing-target checks. This is a **quality-screened deck heuristic**, not a generic exact-equivalence proof. The current paired seed2002/i42 and seed2002/i49 blind sentinels both retained their current T7 first win and exact digest; the trial saved 64,612/3,096,674 units (2.09%). These corrected indexed controls supersede old baseline notes. Targeted `./build.sh release -- --target mtg` passed.

The paired full-play depth-5 screens used the same Release binary and the existing guarded active-Sun land-hold/rank-5 condemnation arm plus active-Sun Karoo bounce and T1 Exploration-with-tutor flags. `MTG_BLOODSUN_ULAMOG_OPP_BROAD_FUTURE` was explicitly 0 versus 1, so the gain is incremental to the current gate configuration. Bottoming depth/budget and first-win policy were unchanged.

| Screen | Control charged units | Trial charged units | Reduction | First wins and digests |
| --- | ---: | ---: | ---: | --- |
| Blind 100, seed2002+3003 | 37,654,861 | 36,805,601 | 849,260 (2.26%) | 99 exact; seed3003/i20 improved unwon to T6; no delays |
| Nonblind 100, seed2002+3003 | 32,385,077 | 31,079,078 | 1,305,999 (4.03%) | 100/100 exact |

Saved first-winning-turn references remained **12/12 MATCH** under the trial. Raw captures: `autonomous_worker/ulamog_broad_current_blind100_{base,trial}.*`, `ulamog_broad_current_nonblind100_{base,trial}.*`, and `ulamog_broad_current_refs12.*`. The sequential blind summed CPU fell from 3,628,927 to 3,421,449 ms, while sequential nonblind summed CPU rose from 2,535,259 to 2,555,986 ms. Another container is using roughly 12 cores; neither sequential difference is a causal CPU estimate. The deterministic charged-work reduction and preserved quality justify carrying the lever as a candidate, but **no full same-run 630-game admission gate has been rerun**. The last verified ratio remains **3.33078x Hinata**; no mulligan generation or pass marker.

### Broad Ulamog full same-run CPU gate (2026-11-28)

The 630-game, eight-job same-run manifest completed with the broad target flag and all prior combined-arm flags, `nproc=24`, unchanged full-play bottoming and ordinary depth-5 budgets (Blood Sun 20 ms, Hinata 30 ms). Blood Sun's worst ordinary block was seed2002: **1,294,145 core ms / 50 = 25,882.90 core ms/game**. The paired ordinary Hinata depth-5 blocks used **986,577 + 1,478,414 core ms / 300 = 8,216.64 core ms/game**. The admission ratio is **3.15006x**, still above 3x. At that Hinata denominator another **4.76%** Blood Sun CPU reduction is required. This is the actual same-run ratio under the reported external ~12-core load. Its improvement from 3.33078x cannot be assigned entirely to the Ulamog flag because the competing load changed; paired charged work, not sequential CPU, establishes the A/B effect.

All **630/630 per-game first-winning turns and decision digests** matched the prior full gate, including both ordinary Blood Sun blocks and the secondary depth-3 and 2HG blocks. The ordinary Blood Sun seed2002/3003 charged units changed from **16,853,834/15,531,243** to **15,922,115/15,156,963**; Hinata units were unchanged. The saved first-winning-turn references had passed **12/12** before launch. Raw output and per-game files: `autonomous_worker/ulamog_broad_fullgate.{out,err}` and `ulamog_broad_fullgate/`. The candidate remains default off until the gate genuinely passes; no mulligan generation or pass marker.

The earlier `lotus_current_i8_manifest.json` trial was **not** the historical Lotus sentinel because it used ordinary life/heads; the historical trace used seed7608, 30 life, and two opponent heads. `BatchRunner.cpp` confirms a one-game job uses its literal seed, with `game_index` only setting the global index. The earlier claim that seed7608 plus index8 advanced the shuffle was mistaken. That sentinel's T7-to-T8 old difference began with a bottom choice (Lotus Vale versus Blooming Marsh). Corrected 30-life/two-head unforced and both fixed-bottom manifests were prepared for the current combined-arm replay. The provider comment's raw-mana rationale is insufficient: Lotus Vale taps for three mana of one color; a smaller land can supply a different color for an intervening Exploration/Fastbond or tutor cast, and land-drop count/timing also matters.

The corrected **blind** current-arm replay used effective seed7608, 30 life, two heads, depth5/budget20, and `max_turns=8`. With Lotus-over-small off/on, the unforced hand was unwon by T8 in both arms with exact digest; charged units changed **2,077,757→2,064,993** (-0.61%). Both fixed bottom versions were exact across arms: bottom Scorched Ruins/Golgari Rot Farm/Blooming Marsh (keep Vale) was unwon by T8 at 32,726 units; bottom Scorched Ruins/Golgari Rot Farm/Lotus Vale (keep Marsh) won T8 at 93,256 units. These fixed runs reproduce the same shuffled attempt-3 hand but do not recover the old T7 control under the current engine/flags. Thus the old bottom reversal does not establish a current fixed-hand play loss or a sound land dominance rule. Raw `autonomous_worker/lotus_seed7608_{base,trial}.*`. Keep the flag default off, and preserve intermediate colored payments and land-drop sequencing in any future Lotus rule.

### Fail-closed Revelation continuation composition with broad Ulamog (2026-11-28)

After the 3.15006x gate, I combined the previously audited default-off `MTG_BLOODSUN_REV_CONT_PENDING_BASE_ONLY=1` with the route-specific `MTG_BLOODSUN_REV_PRESUN_FB_HELD_LANDS=1` plus `MTG_BLOODSUN_REV_PRESUN_FB_ROUTE=1`, on top of the broad Ulamog and full current combined arm. The filter includes all unobserved bases and unbound reports; the Fastbond package order is keyed to visible held lands, Revelations, missing Sun, and land-drop need. The paired same-binary control is `ulamog_broad_current_*_trial`, with identical full-play bottoming and no change in budget/depth.

| Paired 100-game screen | Broad Ulamog control units | Revelation composition units | Extra reduction | First-win quality |
| --- | ---: | ---: | ---: | --- |
| Nonblind ordinary depth 5 | 31,079,078 | 30,768,542 | 310,536 (1.00%) | 100/100 first turns; two same-turn digest changes |
| Blind full-play depth 5 | 36,805,601 | 36,612,197 | 193,404 (0.53%) | 100/100 first turns and digests exact |

The combined arm passed **12/12 saved first-winning-turn references** with the explicit production runner flags. Raw captures: `autonomous_worker/revcont_ulabroad_{nonblind100_trial,blind100_trial,refs12}.*`. These are deterministic A/B charged units, not a new same-run CPU gate. Under the last Hinata denominator the broad-Ulamog gate still needs 4.76% Blood Sun CPU reduction; the continuation composition may contribute, but sequential CPU cannot establish how much under the external ~12-core load. All three composition flags remain default off. The next high-value measurement is a read-only inclusive charged-work split of *unique* true-base and breakpoint-continuation plan shapes, then a visible-state semantic prune with enough population reach to justify another full gate. No mulligan generation or pass marker.

### Reached true-base shape cost and pre-Sun safe-drop test (2026-11-28)

I extended the default-off `MTG_BASE_CAND_CENSUS` to record inclusive charged work for each reached shape, split by negative (`bp_choice<0`) versus rank-zero breakpoint provenance. It uses the existing candidate scope and adds no budget query or decision. The targeted `./build.sh release -- --target mtg` passed. On the correctly indexed **nonblind** seed2002/i7+i26 pair (single-game batch seeds 2009 and 2028, `game_index` 7 and 26), both T5 wins, digests `b2f522a4576bacc1` and `ca69d21c78aca0b9`, and **1,128,035 + 2,476,744 = 3,604,779** charged units matched the census-off broad-Ulamog arm. The first diagnostic manifest accidentally supplied seed2002 to both one-game jobs and produced two identical T3 games; it is superseded by `shape_work_correct_i7_i26.*`. `BatchRunner.cpp` documents that a one-game job uses its literal seed; its global `game_index` does not change the shuffle seed.

Top **bottoming-trial** inclusive charged-work shapes among negative-choice true bases were:

| Sun state at candidate | Land played | Casts | Inclusive units |
| --- | --- | ---: | ---: |
| absent and not held | yes | 0 | 664,490 |
| active | yes | 0 | 486,547 |
| absent and not held | no | 0 | 358,113 |
| absent and not held | yes | 1 | 201,492 |
| active | yes | 1 | 161,335 |

These subtrees overlap nested candidates and **are not removable-unit estimates**. They show that the ordinary pre-Sun land/pass family still has substantial reach even after the broad Ulamog cut. Negative-choice true-base scopes summed 2,627,482 overlapping inclusive units; rank-zero scopes summed 833,607. The classification is by plan entry state and does not assert a same-list land dominance proof.

I tested the existing default-off `MTG_BLOODSUN_PRE_SUN_USE_SAFE_DROP=1` on the same locked pair with all other current broad-Ulamog flags held fixed. It suppresses holding a pre-Sun ordinary land only with no held Sun/tutor and no active Fastbond. Both first wins and digests stayed exact, but i7 charged work **1,128,035→1,936,315** (+808,280, +71.7%); i26 **2,476,744→2,474,155** (-2,589). The net pair increased **805,691 units (+22.35%)**. This is changed downstream search geometry, not the direct cost of the predicate. The flag remains default off; a broad ordinary-land pass cut is a poor route to the remaining CPU goal on these hands. Raw `autonomous_worker/presun_safe_i7_i26.*`. Next look for same-list semantic branches within the larger pre-Sun land family or a wider per-node hotspot, preserving colors, ETB/sacrifice, casts between land drops, and bottoming quality.

### Pre-Sun safe-drop cost reversal and Exploration guard (2026-11-28)

The corrected indexed seed2009/i7 control and broad safe-drop arm were rerun with `MTG_TURN_CENSUS` and executable traces at ordinary depth5/budget20, full-play bottoming, and the same broad-Ulamog/Revelation-composition flags. Both rejected mulligan attempt 0, kept attempt 1, bottomed **Overgrown Tomb**, then executed the same T1–T5 line and T5 win. Thus the +808,280 units are neither a bottom-policy reversal nor a different actual route. The census attributes **1,026,695→1,811,882** units to bottoming probes and **100,716→123,809** to real-play decisions; T1 hypothetical decisions grew 554,543→1,008,635, and T4 hypothetical decisions grew 173,084→574,150. One *identical* T4 decision state with held Sun, two Scorched Ruins, Lotus Vale, and two Time Warps grew **23,231→450,023** units. Its lookahead candidates grew 3,805→170,668, emitted plans 1,486→37,548, rollout calls 4,274→137,046, and enum-memo clears 0→3. This is downstream bounded-search geometry after the hold cut, not classification overhead or an observed win loss. Raw `presun_i7_{base,trial}_census.tsv` and traces.

I added default-off `MTG_BLOODSUN_PRE_SUN_SAFE_DROP_KEEP_EXPLORATION=1`, which retains land-hold when an Exploration is active while allowing the original safe-drop rule in other states. The targeted Release `mtg` build passed. On the exact locked pair under the **same Revelation-composition flags**, both still won T5 with exact control per-game and job digests; i7 **1,127,411→1,076,903** (-50,508, -4.48%) and i26 **2,437,295→2,437,284** (-11), a combined **50,519/3,564,706 = 1.417%** charged saving. The earlier 90,592-unit/2.51% figure mixed the broad-Ulamog-only control with the Revelation-composition trial and is invalid. Saved first-winning-turn references **12/12 MATCH**. The full-play blind100 trial matched all 100 per-game first-win turns and digests against `revcont_ulabroad_blind100_trial`; charged units **36,612,197→36,367,132** (-245,065, **-0.669%**). Seed2002 block saved 62,217 units, seed3003 block 182,848; four seed2002 hands individually rose, but there were no quality losses. The matching nonblind100 trial also matched **all 100 first-win turns and digests**, with charged units **30,768,542→30,604,536** (-164,006, **-0.533%**). The two flags remain default off. These quality-clean work savings are too small to explain the ~4.76% Blood Sun CPU reduction still needed; an uncharged CPU effect is possible but unmeasured. No full gate was run for this arm. The subsequent same-list Carnarium/Rot Farm census appears below; preserve color payment and casts between drops in any land-choice rule.

### Safe-drop digest correction and exact-root localization (2026-11-28)

A prior sentence incorrectly called the guarded i7/i26 T5 digests changed. It compared different digest fields. Direct `.wins` comparison across `shape_work_correct_i7_i26`, `presun_safe_i7_i26`, and guarded logs gives **identical per-game digests** (`d633a230663b225a`, `341d4bd308e6a64d`); the job digests also match (`b2f522a4576bacc1`, `ca69d21c78aca0b9`). The fair paired saving is 50,519 units, as corrected above. The blind/nonblind 100-game exact-digest checks remain valid.

The unguarded i7 census row for bottoming T4 has the same `skey=217627309044634922`, hand and battlefield, and row order under both arms. Hybrid root 2 at that key is **18,081→18,101** units; the immediately following normal root 1 is **23,231→450,023**. Root 1's enum hits/misses are 3,941/958→178,680/23,788, lookahead candidates 3,805→170,668, rollout steps 9,287→144,791. The T4 root holds Blood Sun, so the pre-Sun safe-drop predicate returns before filtering at that state; a direct T4 hold cut is ruled out. A deeper child cut, cache context, or path order remains to be isolated. T1 bottom-trial rows after Exploration on Copperline Gorge with Blooming Marsh/Overgrown Tomb account for two other large matched increases (+234,104 and +144,120 units). The 64-bit fold of `BuildDedupKey` matches at T4 (a strong engine-state identity check), while the census board string alone is not an identity proof; cache contents and prior search history are outside this key. Root 1 is `SolveWithLookahead`, root 2 is `FullSearchLineHybrid` per their census construction sites. Do not infer a semantic win loss from the changed work: the actual bottom and played route remain exact.

### Pre-Sun Carnarium/Rot Farm same-list reach (2026-11-28)

I extended the existing default-off `MTG_BASE_CAND_CENSUS` with a read-only same-list probe for actionless Rakdos Carnarium and Golgari Rot Farm alternatives before Sun. It separates real decisions from bottom trials, true bases from rank-zero breakpoint plans, held Sun, the existing early-bounce guard shape, cast-bearing siblings, and a coarse current-board color mask. The mask describes named untapped sources only; it does **not** prove that a spell can be paid before or after a land drop. The targeted `./build.sh release -- --target mtg` passed. On the exact locked singleton seeds 2009/i7 and 2028/i26 with broad Ulamog **and Revelation composition**, census on/off both gave T5/T5, exact per-game and job digests, and **1,127,411 + 2,437,295** charged units. Thus this probe is behavior-neutral. These controls differ from the earlier broad-Ulamog-only shape controls (1,128,035 + 2,476,744) because the Revelation-composition flags differ, not because of the census.

Outside the existing early-bounce guard, the bottom trials contained **82 paired lists**, 57 with cast-bearing siblings. They reached 118 true-base candidates for each land, at **896 inclusive units per land**, plus 107 rank-zero candidates for each land (619 and 403 units). Real play contained only four paired lists, two with cast siblings: seven true-base candidates per land at 59 units each, plus four rank-zero candidates per land at 14/20 units. No paired lists met the early-bounce guard shape. Bottom-trial board masks were 0/5/7 in 6/74/2 lists; this is a diagnostic split, not a color-dominance proof. The paired **actionless true-base** candidates account for **1,792 overlapping inclusive units**, only **0.273%** of the measured 656,999-unit Sun-absent land-only true-base scope on these hands, even before preserving green access and intervening casts. This exact pair is too narrow to plausibly close the remaining CPU gap. Raw captures: `autonomous_worker/presun_pair_census_i7_i26.{out,err}`, `presun_pair_noprobe_i7_i26.{out,err}` and their log directories. No behavior prune or full gate was launched for this census.

### Wider pre-Sun land/hold choice reach (2026-11-28)

I widened the same default-off `MTG_BASE_CAND_CENSUS` probe from Carnarium/Rot Farm to all distinct actionless pre-Sun land names plus hold within each generated candidate list. It records list co-occurrence separately from charged candidate reach and overlapping inclusive subtree work, split by bottom trial, held Sun, and negative/rank-zero/rank-one-plus breakpoint provenance. It does not alter admissions, budgets, or decisions. The targeted `./build.sh release -- --target mtg` passed. On the exact singleton seed2009/i7 and seed2028/i26 pair with explicit broad Ulamog and Revelation-composition flags, census **on and off** each gave T5/T5, exact job digests `b2f522a4576bacc1`/`ca69d21c78aca0b9`, and **1,172,291 + 2,389,186** charged units. This differs from the preceding pair capture's 1,127,411 + 2,437,295; the cause of that cross-capture difference has not been established. The same-binary, same-command on/off check establishes only that the new probe is behavior-neutral. Raw `autonomous_worker/presun_choice_{census,noprobe}_i7_i26.*`.

In bottom trials with Sun absent and not held, **10,960 charged true-base actionless choices** had another distinct land/hold choice in their generated list. Their **712,335 inclusive units overlap nested subtrees** and cannot be added into a removable-cost estimate. The largest name slices were hold 4,084 reached / 253,190 units, Overgrown Tomb 150 / 148,515, Graven Cairns 1,034 / 130,659, Copperline Gorge 1,881 / 94,466, Blooming Marsh 2,098 / 59,418, and Golgari Rot Farm 1,343 / 19,966. Rank-zero alternatives added 7,363 reached candidates but only 31,879 overlapping units. Real-play no-held-Sun true-base alternatives were 107 reached and 67,263 overlapping units; ten Blooming Marsh candidates accounted for 65,081 of those units. Generated bottom-trial pair counts were Blooming Marsh/hold 4,536, Copperline Gorge/hold 2,359, Blooming Marsh/Copperline Gorge 1,226, Graven Cairns/hold 1,270, and Golgari Rot Farm/hold 1,099. Carnarium/Rot Farm appeared in only 81 bottom-trial lists, consistent with the earlier narrow-pair result.

These data put the broad land-versus-hold family ahead of Carnarium-versus-Rot Farm for further work, but no pair count proves dominance. `LandPlayOffered` already has a default-on turn-one second-drop Blooming-over-Tomb rule; the broader first-drop trial increased work. The next diagnostic should assign *pair-specific reached work* to Tomb/Marsh and fastland/hold alternatives, split by current board colors, available drops, and whether the land enables an intervening spell. The safe-drop i7 counterexample warns that removing hold can greatly expand bounded bottoming work even when actual play is unchanged. No new behavior prune or full admission gate was run here.

### Early-Exploration dominance and focused pre-Sun pair work (2026-11-28)

The existing default-off `MTG_BLOODSUN_EARLY_EXPLORATION_DOMINANCE=1` invokes the generic cast-dominance fold only before Sun with Exploration held, estimated mana <=2, no held Fastbond/Burgeoning, and only ordinary lands. Its class is `kCastDomAdd | kCastDomOpensBp`, not `kCastDomLandOk`, so it can remove a subset *cast* plan when the same list contains the otherwise identical plan plus Exploration, but it does not directly fold land/hold alternatives. I ran a same-binary A/B with explicit broad-Ulamog and Revelation-composition flags, `MTG_CAST_DOM_STATS=1` in both arms, and full-play settings. Locked nonblind seed2009/i7 stayed T5 with exact digest and **1,172,291→1,172,291** units; seed2028/i26 stayed T5 with exact digest but **2,389,186→2,417,134** (+27,948) units. The trial removed **1,707 cast plans and zero land plans** across those hands. In a paired blind 30-game seed2002/3003 sample, all **30 first-win turns and digests matched**, charged units **11,353,243→11,312,123** (-41,120, **-0.362%**), and the trial reported **1,338 cast drops, zero land drops**, plus 9,100 plan-pin mismatches. Sequential CPU changed under external contention and is not used as a causal result. The flag remains default off; this is a small possible component, not a direct answer to land/hold width. Raw `autonomous_worker/exploration_dom_pair_{base,trial}.*`, `exploration_dom_blind30_{base,trial}.*`, and `exploration_dom_ab_manifest.json` pin the commands, binary, and runner hashes.

I then added pair-specific counters to the default-off `MTG_BASE_CAND_CENSUS` and built with `./build.sh release -- --target mtg`. The exact locked i7/i26 probe-on/off replay retained T5/T5, per-game/job digests, and **1,172,291 + 2,389,186** charged units; the focused probe is behavior-neutral. For **bottom-trial, Sun-absent/unheld, true-base actionless** candidates, the pair-specific reached/inclusive work was:

| Same-list pair | First choice reached / inclusive units | Second choice reached / inclusive units |
| --- | ---: | ---: |
| Blooming Marsh / hold | 2,096 / 57,357 | 2,095 / 32,338 |
| Copperline Gorge / hold | 1,863 / 75,903 | 1,863 / 170,890 |
| Graven Cairns / hold | 1,018 / 116,982 | 1,016 / 40,230 |
| Overgrown Tomb / Blooming Marsh | **32 / 8,336** | 16 / 2,135 |
| Overgrown Tomb / hold | **146 / 144,457** | 72 / 3,504 |

The Tomb/Marsh pair accounts for only 8,336 of Tomb's 148,515 previously aggregated inclusive units with any alternative; most comes from Tomb/hold. The pair counts are reached candidates, not list counts, and inclusive work overlaps nested scopes. None proves that dropping either branch saves that work. Raw `autonomous_worker/presun_focus_{i7_i26,noprobe_i7_i26}.*` and `presun_focus_ab_manifest.json` pin the same-binary diagnostic.

After these measurements, I launched a **full 630-game eight-job same-run admission gate** with broad Ulamog, the fail-closed Revelation continuation and route-specific X1 Fastbond composition, and the guarded pre-Sun safe-drop rule. Early-Exploration dominance and all censuses are off. The eight-job manifest was copied from the original full-gate manifest, and `revguard_fullgate_flags.json` pins the binary and runner hashes, exact explicit flags, and 24 workers. This is the first full CPU measurement of the newly screened Revelation-plus-guard composition; its verdict must be read from the completed same-run Blood Sun/Hinata core CPU ratio and all per-game first-win checks, not sequential CPU or charged work alone. Output: `autonomous_worker/revguard_fullgate.{out,err}` and `revguard_fullgate/`. No pass marker or mulligan generation at launch.

Read-only row-order comparison of the existing `presun_i7_{base,trial}_census.tsv` further localizes the broad safe-drop reversal. The **first large matched-root expansion** is already bottoming T1 after Copperline Gorge and Exploration: exact `skey=17909051089846055253`, hand Blooming Marsh/Lotus Vale/Overgrown Tomb/Scorched Ruins/Time Warp, **9,471→243,575** charged units with enum-memo clears **0→2**. A second T1 post-Exploration key `14374378017862126435` grows **4,700→148,820**, clears **0→1**. At these no-Sun/no-tutor states the unguarded safe-drop predicate can directly remove land hold, while the Exploration guard restores it. The previously observed T4 held-Sun key `217627309044634922` then grows **23,231→450,023**, clears **0→3**; the predicate cannot directly remove hold there. This ordering supports an earlier T1 branch/enum-memo geometry change propagating into the T4 search, rather than a T4 classification cost. It does not by itself prove which specific earlier branch first reached the T4 state or a unique cache-causality mechanism. The actual bottom and T1–T5 played line remain identical.

### Revelation plus guarded pre-Sun full-gate verdict (2026-11-28)

The 630-game eight-job same-run gate completed with all full-play bottoming settings unchanged. Ordinary depth-5 Blood Sun's worse block used **1,321,052 core CPU ms / 50 = 26,421.04 ms/game**. The two same-run ordinary depth-5 Hinata blocks used **(841,102 + 1,281,648) / 300 = 7,075.833 ms/game**, giving **3.733983x**, above the 3x admission threshold. External approximately 12-core load changed the Hinata denominator since the previous 3.15006x gate, so the ratio difference is not a causal A/B speed estimate. The trial's Blood Sun ordinary charged units were 16,355,718 and 15,434,810, versus 15,922,115 and 15,156,963 in the preceding broad-Ulamog gate; that cross-capture change is also not a matched same-binary A/B. No mulligan generation or pass marker was started.

Against the preceding broad-Ulamog full gate, the new gate retained all 50 seed2002 ordinary first-win turns, all 50 depth-3 first-win turns, and all 30 Blood Sun 2HG first-win turns. Ordinary seed3003 **index1 changed T6 to T7**. Several same-turn decision digests also changed, so the gate does not pass the previous full-game quality screen. An exact indexed singleton at effective seed3004/index1 with the current binary and trial flags reproduced **T7, digest `ec0b138fe5ae0179`, 771,733 charged units**. The same-binary control with the new Revelation-composition and guarded safe-drop flags off also produced the **identical entire executable trace**, T7, and digest, using 779,053 units. Both kept mulligan attempt 1 and bottomed one Grim Tutor. Thus the T6→T7 historical difference is not caused by those new flags in the current binary; the older T6 run used an earlier binary/configuration and the precise source of its changed search choice is unresolved. Raw `autonomous_worker/revguard_fullgate.*`, `revguard_fullgate/`, `revguard_fullgate_flags.json`, `revguard_i1_{base,trial}.*`, and their traces. The gate remains failed while a higher-budget same-hand replay investigates T6 reachability.

The current trial at diagnostic budget 80 found **T6**, but bottomed **Lotus Field** instead of the ordinary-budget **Grim Tutor**; it used 2,038,131 units. I then fixed each of those bottoms at ordinary depth5/budget20 under both current-binary arms. With Grim Tutor bottomed, both control and trial found the same **T5** line and digest `e3c23ff2a96d02a7` (158,754 and 173,217 units); with Lotus Field bottomed, both found the same **T6** line and digest `e093f8d64dd1b44f` (60,539 and 59,769 units). These forced runs skip the ordinary bottom-choice search context, so the unforced Grim-bottom T7 does **not** prove its T5 route was semantically removed. The first executed difference between unforced and forced-Grim is T2: unforced casts Burgeoning and plays Rot Farm twice; forced-Grim plays Blooming Marsh before Burgeoning and Rot Farm. The ordinary-budget miss is a bounded search scheduling/context problem, with a same-hand earlier-win sibling visible. A same-binary run through the older `run_cast_order_base.sh` flag set also gave T7/digest `ec0b138fe5ae0179` (784,281 units), so that runner's extra flag composition does not recover the historical T6. Raw `revguard_i1_b80.*`, `revguard_i1_fixed_{base,trial}.*`, their traces, and `revguard_i1_castbase.*`. Next trace the bottoming-to-T2 search context and prioritize the Blooming→Burgeoning setup route by a visible-state ordering rule, while continuing to seek wider branch savings.

### Cached depth-1 gate-price trial and blind quality fork (2026-11-28)

On exact effective seed3004/index1, the T2 state with Blooming Marsh, Burgeoning, Golgari Rot Farm, Grim Tutor, Lotus Field and active Exploration had the same folded state key in unforced and fixed-Grim replays. The Blooming Marsh→Burgeoning plan was already base candidate #2 of 44, so a simple candidate-order claim was wrong. Under unforced bottoming, the actual T2 root scored 24,718 candidates and used 73,363 charged units; the fixed-Grim singleton root scored 1,808 and used 14,414. Turning off the game-line cache, breakpoint-enum epoch reuse, or breakpoint-enum memo did not change the unforced root, T7, or digest. Increasing the enum count cap to 16,384 also left the same candidate count and work. A print-only hybrid pass trace showed the mechanism: unforced bottoming had warmed depth 1, which cost only 62 units; the ladder then admitted depth 2, which cost roughly 80,000 units in that diagnostic run. Fixed-Grim depth 1 cost roughly 15,800 units and the ladder stopped. The trace diagnostic itself changed total work by about 1,000–8,000 units, so its pass values identify the mechanism rather than an exact A/B cost. MTG_P17_ISOLATE=1 shrank the unforced T2 root to 16,337 units and found T6, but broadly clears decision caches and is a diagnostic, not adopted behavior.

I added default-off numeric MTG_BLOODSUN_CACHED_D1_GATE_FLOOR, initially pricing a near-zero depth-1 pass from a 4,000-unit floor before admitting depth 2. On the nonblind indexed hand it recovered the forced-Grim T5 route and cut work 771,733→544,261 units. Both saved-reference checks passed: 12/12 full-play reference games and 12/12 first-winning-turn handoffs. But a same-binary blind30 pair exposed seed2002/index1 T6→T8 despite lower aggregate charged work. That hand had the same bottom and plays through T3; at T4 with Blood Sun already active, control cast Exploration while the trial cast Grim Tutor. I therefore narrowed the same default-off flag to pre-Sun states (!LandNonManaAbilitiesSuppressed(state)). On the two indexed sentinels this retained the nonblind T5/digest at 542,703 units and restored the blind T6/control digest at 701,744 units. A rebuilt same-binary blind30 pair preserved all 30 first-win turns and saved 11,296,691→9,312,023 units (-17.57%), with two same-turn digest changes.

The wider same-binary blind100 pair found a blocker despite 37,279,991→29,692,775 units (-20.35%): seed2002/index34 changed T7→unwon; seed3003/index23 improved T5→T4; all other first-win turns matched. Index34's unforced bottom switched from Golgari Rot Farm (control) to Lotus Field (trial), then draws diverged. Both bottom choices were forced under both arms as requested. With Rot Farm bottomed, control still won T7 (72,280 units) but the trial was unwon (37,562 units); with Field bottomed both were unwon (111,403 and 485,135 units). Thus there is a same-hand play-search loss as well as the bottom-policy reversal. On the locked Rot-Farm hand, both arms play identically through T3; the first fork is T4 with Sun absent and Grim Tutor newly drawn/payable: control passes, trial casts Grim. This changes the draw stream and loses the T7 line. A next visible-state refinement is to preserve the ordinary gate when a held tutor is payable at the decision root, while retaining the cached-pass floor where the tutor is not yet payable. Verify whether this keeps the seed3004/index1 T5 rescue, then rerun both forced index34 bottoms, blind100, nonblind100, first-turn references, and only then a full 630 same-run CPU gate. Current flag is default off and not quality-cleared. Full-play bottoming depth/budget were unchanged throughout. Raw captures are autonomous_worker/i1_*t2* and gatefloor_*; the full admission gate remains 3.733983x Hinata and no mulligan generation/pass marker exists.

### Breakpoint-cache diagnosis and structural depth-1 price screen (2026-11-28)

The exact effective seed3004/index1 one-worker replay separated breakpoint-enum clear reasons with the default-off `MTG_BP_ENUM_CLEAR_WHY` diagnostic. All **9 clears** hit the **8,192-entry count cap**; none hit shared byte-pool exhaustion (13–46 MB used against 2,516,582,400 bytes). There was no clear at the actual T2 state; a T2-root census clear came from a deeper future branch. A default-off `MTG_POST_BOTTOM_CLEAR_BP_DIAG=1` invokes only `ClearBreakpointCachesForDiagnostic()` after normal `BottomCards`; with it off/on the same T7 digest `bb018f3eb69a5a81`, **771,733 charged units**, and actual T2 **73,363 units / 21,453 rollout steps** matched exactly. This rejects inherited breakpoint-cache contents and byte-pool pressure as the cause of this indexed T2 overrun. The diagnostic never calls `ClearPerGameCaches()` after bottoming because that would reset charged work. `FSLineEntry` stores no original compute-cost field; the warmed depth-1 cost provenance remains unresolved. Raw `autonomous_worker/i1_bpclear_{base,trial}.*`.

I refined the default-off 4,000-unit `MTG_BLOODSUN_CACHED_D1_GATE_FLOOR` with default-off `MTG_BLOODSUN_CACHED_D1_KEEP_PAYABLE_TUTOR=1`: a held payable Grim Tutor or Diabolic Revelation preserves ordinary pass admission. On locked blind seed2036/index34, Rot-Farm-bottom trial recovered **T7** (from unwon under the unguarded floor); Field-bottom remained unwon. Unforced index34 also recovered T7. Nonblind seed3004/index1 still won T5, 603,049 units. The full-play blind100 same-binary screen preserved all 100 control first-win turns and improved seed3003/index23 T5→T4; units **37,279,991→29,724,692 (-20.26%)**. However nonblind100 had real first-win losses: seed2002/index15 T8→unwon, index24 T6→T8, index31 T7→T8, and seed3003/index33 T8→unwon, despite index1 T6→T5. Thus this broad floor remains unacceptable. The i33 unforced bottom switched Burgeoning→Scorched Ruins, but locking both choices under both arms showed a same-hand loss too: Burgeoning-bottom T8→unwon, Scorched-bottom unwon in both. Indexed i15/i24/i31 had no bottom reversal. Their first changed actions were respectively T1 Rot Farm→Blooming Marsh plus Exploration, T5 Lotus Vale/Sun versus waiting, and T1 pass→Exploration. These are bounded search scheduling effects, not semantic branch deletion. Raw `gatefloor_tutorguard_*`, `gatefloor_i33_*`, `gatefloor_losers_*`.

I then tried default-off `MTG_BLOODSUN_CACHED_D1_TWO_DROP_MAKERS=1`, requiring active Exploration plus held Burgeoning before applying the floor. This visible fan exists in the rescued i1 T2 state and is absent at the sampled losing forks. Targeted Release `mtg` build passed. Indexed nonblind i1 won T5 at 624,452 units, i33 returned to exact control T8/digest, and blind i34 returned to T7. The first nonblind100 screen was mistakenly compared with an older binary: its 30,604,536-unit control and T6 index1 are invalid for causal attribution. A subsequent **same-binary, same-runner, same-manifest** floor-off control gives nonblind100 **31,790,528→31,909,937 (+0.376%)** units; all control first-win turns are preserved and index1 improves **T7→T5**. The blind100 same-binary control gives **37,279,991→37,165,425 (-0.307%)** units with all 100 first-win turns **and digests exact**. This narrower predictor is quality promising but too small in blind play and slightly cost-adverse in nonblind play to justify a new full CPU gate. It is not a branch prune and remains default off. The last full same-run admission result remains **3.733983x** (worse Blood Sun d5 block 1,321,052/50 core CPU ms versus pooled Hinata d5 2,122,750/300); no mulligan generation or pass marker. Next prioritize a visible-state prune with larger reached base/continuation work or measure uncached depth-1 cost provenance before further gate-price tuning.

### Current-binary two-maker control and continuation cost (2026-11-28)

The main-session audit caught that the initial two-maker nonblind100 comparison used an older `presun_guard_nonblind100` binary. I reran floor-off controls with the **current binary, same runner, same manifest, and otherwise identical flags**. Nonblind100 control/trial is now **31,790,528→31,909,937 units (+0.376%)**; all first-win turns match or improve, with seed3003/index1 **T7→T5**. Four same-turn digests in seed2002 and two in seed3003 change. The older 30,604,536→31,909,937 (+4.27%) claim and T6→T5 attribution are invalid. Blind100 confirms **37,279,991→37,165,425 (-0.307%)** with all first-win turns and digests exact. Both floor-off controls used the same Release binary that produced the two-maker trials. The floor and both guards remain default off. A payable Dimir Machinations **transmute** cost would be relevant if the payable-tutor guard were ever finalized; because this gate-price arm has inadequate reach and the broad form lost same-hand wins, I did not widen it with another exception. The user's general Machinations→Sun priority remains intact under the default-off trial.

A new read-only current-composition census on correctly indexed nonblind seed2009/i7 and seed2028/i26 (`MTG_NODE_KIND_ATTRIB=1 MTG_ROLLOUT_STATS=1`) reproduced both T5 wins, exact digests, and **1,119,879 + 2,389,181 = 3,509,060** units against the current 100-game floor-off control. Of **3,379,286 bottom-trial attributed units**, base-shaped candidates account for **1,320,785 (39.1%)**, breakpoint continuation variants **942,345 (27.9%)**, extra-turn casts **504,875 (14.9%)**, tutor casts without packages **296,854 (8.8%)**, and Revelation packages **102,828 (3.0%)**. The `other` node kind still includes rank-zero breakpoint provenance, so its 39.1% is *not* all plain base plans. The scopes are attribution, not removable-work estimates.

A second read-only `MTG_BP_USE_CENSUS=1 MTG_BP_DERIVE_STATS=1` replay was behavior-neutral on the pair. It found **1,300,889 breakpoint-enum lookups**, **233,263 derivations** yielding **862,631 plans** (mean 3.7/list), and **11.951 s** cumulative derivation timing versus approximately **75.3 s** paired game CPU (~15.9% loose ceiling). The 218,643 distinct full derivation keys leave little room for a simple duplicate memo; `enum-memo` had **zero clears** in this pair. Of lists derived for a branching eligible consumer, **110,079/110,079** were read by one; of those derived by other consumers, **105,571/113,922** were eventually read by a branching consumer. A broad skip of nonbranching derivations therefore has limited reach. The existing probe does not split derivation time or charged continuation candidates by **breakpoint site**. Next instrument site identity at derivation and at charged continuation consumption, with null-site rearm kept separate from Sun/Grim/Revelation; use a one-worker indexed replay to avoid process-global counter ambiguity. Only then propose a provider-owned semantic prune with substantial reached work and same-turn sibling proof. Raw `autonomous_worker/gatefloor_twomaker_control_{nonblind100,blind100}.*`, `nodekind_currentcomp_i7_i26.*`, `bp_sites_currentcomp_i7_i26.*`. Last full same-run gate still **3.733983x**; no mulligan generation or pass marker.

### Breakpoint site-10 population reach and arming source (2026-11-28)

Before another prune, I used existing default-off `MTG_BP_CANDS_PROBE=1` on the correct current composition and manifests. The locked nonblind i7/i26 pair reproduced T5/T5, exact digests, and **1,119,879 + 2,389,181** units. Site 10 (put-in-hand class, including extra-drop rearm) had **254,880** nonempty rank-zero list observations and **438,179** candidates inside search width; site 3 had 51,268 lists/81,588 in width. The same-binary nonblind100 population reproduced **all 100 win records and every per-game charged unit** against floor-off control, 16,355,718 + 15,434,810 = **31,790,528** units. Its site 10 had **3,473,510** nonempty list observations, **6,119,183** candidates inside width, and 7,290,980 ranks outside width. Site 3 had 755,776 lists/1,261,170 in width. The pair's site-10 candidate density was therefore not a reliable population ceiling. These are repeated breakpoint-list observations and indexable candidate counts, **not unique states, charged branches, or removable work**.

I extended that diagnostic to split site 10 by `g_bp_site_def` (no behavior flag). The targeted `./build.sh release -- --target mtg` passed. A one-worker effective seed2009/i7 replay retained its T5 digest and **1,119,879** units; of 102,136 nonempty site-10 lists, 100,898 had a null site definition, 1,126 Blood Sun, 112 Grim Tutor, and **zero Revelation**. The rebuilt nonblind100 replay also matched all 100 control win records and all charged units. Of its 3,473,510 nonempty site-10 observations, **3,053,968 (87.9%)** had a null site definition, **396,880 (11.4%)** Blood Sun, **16,267 (0.47%)** Grim Tutor, and **6,395 (0.18%)** Diabolic Revelation. Their in-width candidate counts were respectively **5,364,444**, **712,506**, **29,920**, and **12,313**. The null bucket includes the known site-10 extra-land-drop rearm, but `g_bp_site_def == nullptr` alone does not prove every observation came from that route. This explains why named Revelation-site spell condemnation has little reach in earlier samples; it does not by itself validate a null-site prune or measure downstream charged cost. Next split null-site observations by the actual arming route and attribute charged candidate work, then test a visible same-turn sibling rule for the broad extra-drop family without weakening the land→Exploration/Fastbond→land sequence. Raw `autonomous_worker/bpcands_current_i7_i26.*`, `bpcands_current_nonblind100.*`, `bpcands_site10_i7.*`, and `bpcands_site10_nonblind100.*`. Last full gate remains **3.733983x**; no profile or pass marker.

The two-drop-maker cached-depth-1 floor remains a separate **quality candidate**, not part of a cost-gate arm: properly paired nonblind seed3003/index1 improved **T7→T5**, while blind100 work changed **-0.307%** and nonblind100 **+0.376%**. Adoption needs an explicit later decision after a semantic cost solution; it remains default off.

### Site-10 arming provenance, with full-play bottoming (2026-11-28)

The previous `g_bp_site_def == nullptr` label was ambiguous. A default-off diagnostic now snapshots the **arming event** through `BpPrefixSnap`, before the deferred loop clears its local flags. `ApplyPlanDirect` binds a named cast when a card enters hand from a cast, separately arms site 10 when a section opens a new land drop or gains a card, and explicitly arms site 10 with a null cast after a continuation plays a land while another drop remains available. That last rearm is required for Land→Exploration/Fastbond→Land and post-Revelation land chains; it is not an actionless branch. The probe additionally records pure section-arm reasons: hand gained, top land newly playable, equipment returned, and newly open land drop. It does not alter search or bottoming.

| Full-play population | Null section arm, nonempty lists / in-width ranks | Null continuation-drop rearm | Named Sun / Grim / Revelation nonempty lists | Exact control check |
| --- | ---: | ---: | ---: | --- |
| Locked effective seed2009/index7 | 93,733 / 172,160 | 7,165 / 9,877 | 1,126 / 112 / 0 | T5, digest and 1,119,879 units exact |
| Nonblind 100, seed2002+3003 | 1,348,253 / 2,411,701 | 1,705,715 / 2,952,743 | 396,880 / 16,267 / 6,395 | All 100 `.wins` and every `.units` exact; 31,790,528 units |
| Blind 100, seed2002+3003 | 1,300,306 / 2,286,699 | 1,257,605 / 2,054,262 | 358,057 / 15,661 / 12,955 | All 100 `.wins` and every `.units` exact; 37,279,991 units |

There were **zero untagged null-site lists** in all three replays. Nonblind section arms split into 497 hand-only, 1,109,483 newly-open-drop-only, and 238,273 hand-plus-drop nonempty lists. Blind split into 1,030 / 1,110,154 / 189,122. The other section reasons were zero. Thus almost all null-site observations are associated with an extra land drop, but a null site still must not be interpreted as a declined spell or a removable action. These are repeated rank-zero breakpoint-list observations and in-width ranks, **not unique states, reached charged candidates, or realizable savings**. The i7 route mix (mostly section-arm) is atypical of nonblind100. The next measurement must tag reached outer candidate applies and inclusive charged work by arming route, then inspect same-list land alternatives and casts between drops before testing any provider-owned land-choice prune. Preserve named Revelation/Sun/tutor site counts separately and avoid disabling the rearm. Raw captures: `autonomous_worker/bpcands_route_i7.*`, `bpcands_section_i7.*`, `bpcands_section_nonblind100.*`, and `bpcands_section_blind100.*`. Two targeted Release builds passed. Last 630-game same-run admission remains **3.733983x**, failing; no mulligan generation or pass marker.

### Reached candidate work versus rearm-list observations (2026-11-28)

The existing land condemnation **cannot** cover the large null-site rearm family: `BpLandDropSlotPassed` returns false when `g_bp_site_def == nullptr`, and the call in `EnumeratePlansWithLand` also requires `lands_played_this_turn == 0`. I added default-off `MTG_BP_ROUTE_WORK_PROBE=1`, which tags a charged lookahead candidate's first actually targeted breakpoint occurrence during its apply, then counts whether it reaches `SimulateToEnd` and its inclusive charged work. It is a diagnostic, not a new prune or a change to bottoming. The targeted Release build passed. A same-binary, same-runner locked effective seed2009/index7 off/on pair retained T5, identical win/job digests and **1,119,879** units. A same-binary nonblind100 off/on pair matched **all 100 `.wins` and every per-game `.units`** exactly, totaling **31,790,528** units.

| First targeted route in nonblind100 outer lookahead candidate loop | Apply-only count / inclusive units | Reached rollout count / inclusive units |
| --- | ---: | ---: |
| Other breakpoint sites | 95,530 / 58,116 | 167,920 / 2,824,973 |
| Site 10, Blood Sun cast | 300,827 / 47,141 | 410,351 / 4,402,083 |
| Site 10, Grim Tutor cast | 6,837 / 2,139 | 13,211 / 22,745 |
| Site 10, Diabolic Revelation cast | 1,314 / 0 | 1,826 / 6,450 |
| Site 10, null section arm | 1,135,789 / 7,186 | 1,209,246 / 6,152,409 |
| Site 10, null continuation-drop rearm | **0 / 0** | **0 / 0** |

The zero in the last row is scoped to this **outer lookahead candidate loop**. It does not price the rearm in other applies. A second, default-off `MTG_BP_CANDS_PROBE` context split found, across nonblind100, **1,653,771 of 1,807,473** continuation-rearm list observations inside rollout (`g_rollout_nest > 0`), with the other 153,702 outside rollout; none had `g_bp_enum_depth > 0` at observation. Null section arms split **1,287,706 of 1,377,255** inside rollout and 89,549 outside. The correctly indexed i7 replay showed the same pattern: continuation rearm **7,128 of 7,195** observations inside rollout and 67 outside. Its route-work and per-game units/digest remained exact. These context counts include empty lists. The candidate work figures are inclusive and may overlap with nested solves; they are **not removable-work estimates**. The high list frequency mostly measures rollout activity, explaining why list counts did not identify a charged outer candidate target. Next instrument the rollout-side application/derivation point and same-list land alternatives, with cast order, colors, Blood Sun boundary, and Karoo/Lotus/Ruins ETB effects preserved. Any potential fold must prove equivalent or same-first-turn sibling routes; it cannot simply disable site-10 rearm. Raw `autonomous_worker/bproute_work_i7_{off,on}.*`, `bproute_work_nonblind100{,_off}.*`, `bproute_context_{i7,nonblind100}.*`. Last full gate still **3.733983x** and fails; no mulligan generation or pass marker.
### Consecutive land-order semantic fold, corrected composition (2026-11-28)

I tested the existing default-off `MTG_FOLD_LAND_ORDER=1` as a concrete narrow prune against `=0` in the **same Release binary and runner**, with full-play bottoming unchanged. The first invocation accidentally omitted `TRIAL_PRE_SUN_SAFE_DROP=1`, which the runner uses to set the guarded safe-drop arm; it is an internally valid A/B but **not the current gate composition**. It also omitted explicit Ulamog/Revelation flags. A second invocation set all of `MTG_BLOODSUN_ULAMOG_OPP_BROAD_FUTURE=1`, `MTG_BLOODSUN_REV_PRESUN_FB_HELD_LANDS=1`, `MTG_BLOODSUN_REV_PRESUN_FB_ROUTE=1`, `TRIAL_PRE_SUN_SAFE_DROP=1`, `MTG_BLOODSUN_PRE_SUN_SAFE_DROP_KEEP_EXPLORATION=1`, and `MTG_BLOODSUN_CACHED_D1_GATE_FLOOR=0`, matching the established current-composition pair and blind100 controls. The rule removes a land-first extra-drop plan only after a turn with no spells cast, no floating mana, all played lands in one provider commutation class, and no intervening cast slot. `BloodSunProvider::LandEntryOrderClass` returns -1 before Sun is active, and `spells_cast_this_turn==0` excludes Revelation-led chains. It does **not** act inside rollout (`g_rollout_nest > 0`); the rollout does not branch over the first land, so an earlier-order sibling is not assured there. It cannot replace the null-site rearm, which must offer post-land Exploration/Fastbond and newly available land choices.

The **corrected current-composition** locked effective seed2009/index7 and seed2028/index26 pair retained both T5 wins and exact play digests: **3,509,060→3,507,430** charged units (-1,630, **-0.046%**) after **264 actual plan cuts in 152 lists**. Its off control reproduces the prior current-composition 1,119,879+2,389,181 baseline. The corrected representative **blind 100** seed2002+3003 pair retained **all 100 first winning turns**. Four seed3003 play digests changed at the same win turn; seed2002 digests were exact. Work was **37,279,991→37,135,771** units (-144,220, **-0.387%**) with **15,455 actual plan cuts in 5,076 lists**. Its off control reproduces the prior current-composition blind100 units. Sequential summed CPU was 2,697,649→2,737,822 ms; this is **not causal** under reported external ~12-core contention. The deterministic charged saving and actual cut count show limited gate reach; the rule remains default off. No code changed for this trial. Corrected raw captures: `autonomous_worker/landfold_gatepair_{0,1}.*`, `landfold_gateblind100_{0,1}.*`. The earlier incomplete-composition captures remain `landfold_pair_{0,1}.*` and `landfold_blind100_{0,1}.*` (3,561,477→3,559,847 and 38,348,551→38,192,942 units respectively); do not use them as the current gate baseline.

The next semantic trial should work at the **rollout-side scored continuation**, where 91.5% of null-site extra-drop list observations occur. First locate the charged candidate/land action there, then fold only a pair with an actually present equivalent sibling and identical post-apply state, cast sequence, colors, Blood Sun segment, and Karoo/Lotus/Ruins effects. A simple `LandPlayOffered` filter in rollout is not an exact substitute: the first land is selected by policy, so filtering the next land can delete the only route. Preserve both full-play bottoming and executor replay. The last full same-run gate remains **3.733983x** and fails; no profile or pass marker.

### Provider semantic trials after the rollout-wave audit (2026-11-28)

I inspected the rollout-side deferred wave at `SolveWithLookahead` around line 135806. Its `BpWaveWalker` variants already pass through `ApplyPlanDirect`, `LaWaveDup`, and the default-on uncut land-twin watermark. A second post-apply exact-key comparison would duplicate existing work; a **pre-apply** skip still needs a positive sibling proof rather than just a matching key discovered after applying. I therefore tested three provider choices with explicit current-composition flags, full-play bottoming, the same Release binary per A/B, and the representative blind seed2002+3003 100-game manifest. These are distinct from the previous search-only land-order fold.

| Default-off candidate | Locked i7/i26 | Blind100 units, off→on | Blind first wins / digests | Decision |
| --- | --- | ---: | --- | --- |
| New City of Brass over **Overgrown Tomb only**, active Sun/current decision turn | Exact T5/T5 and 3,509,060 units | 37,279,991→37,278,977 (-1,014; **0.003%**) | 100/100 first wins and digests exact | Draft removed after trial |
| Existing `MTG_BLOODSUN_SUN_CITY_OVER_SMALL=1`, active Sun/current turn | Exact T5/T5 and 3,509,060 units | 37,279,991→37,234,554 (-45,437; **0.122%**) | 100/100 first wins; 8 same-turn digest changes | Remains off |
| Existing `MTG_BLOODSUN_EARLY_EXPLORATION_DOMINANCE=1`, pre-Sun <=2 mana, no held Fastbond/Burgeoning | Exact T5/T5; i26 work 2,389,181→2,417,129 | 37,279,991→37,187,428 (-92,563; **0.248%**) | 100/100 first wins and digests exact | Remains off |

The broad City comparison is plausible under the engine's mana-only land projection: Blood Sun suppresses the fastland entry restriction and City's tap damage, and City supplies all their colors. Its measured reach is still tiny. The Exploration rule uses the generic `CastDominanceFold` only when an actual plus-Exploration plan sibling exists with matching noncast fields; `MTG_CAST_DOM_STATS=1` recorded **3,938 cast-plan cuts, zero land-plan cuts, in 5,901 lists / 33,094 plans** in a blind100 replay. That diagnostic replay matched every trial win and charged unit exactly. The generic fold kept 13,813 plans for off-main mana considerations. The i26 cost reversal is downstream bounded-search geometry, not a loss of its T5 route. Raw `autonomous_worker/citytomb_{pair,blind100}_{0,1}.*`, `citysmall_{pair,blind100}_1.*`, and `earlyexplore_{pair,blind100}_1.*`, `earlyexplore_stats100.*`.

I also tested a narrower **Exploration active** exception to the existing pre-Sun safe-drop prune: keep the no-land option only when a Lotus, Scorched Ruins, or Karoo is held, instead of whenever Exploration is active. This protected the earlier i7 big-land cost reversal and kept locked i7/i26 exact T5 digests and **3,509,060** units. Same-binary blind100 retained all 100 exact win records and digests but changed **37,279,991→37,228,331** units (-51,660; **0.139%**), with seed2002 work rising by 3,605. Its default-off draft was removed after the trial. Raw `autonomous_worker/safeexplore_big_{pair,blind100}_{0,1}.*`.

All trials used `MTG_BLOODSUN_ULAMOG_OPP_BROAD_FUTURE=1`, `MTG_BLOODSUN_REV_PRESUN_FB_HELD_LANDS=1`, `MTG_BLOODSUN_REV_PRESUN_FB_ROUTE=1`, `TRIAL_PRE_SUN_SAFE_DROP=1`, `MTG_BLOODSUN_PRE_SUN_SAFE_DROP_KEEP_EXPLORATION=1`, and `MTG_BLOODSUN_CACHED_D1_GATE_FLOOR=0`; `RUN_BLIND=1` for the 100-game rows. The off arms reproduced the 3,509,060-unit locked baseline and 37,279,991-unit blind baseline. CPU differences from sequential runs are not causal under external contention. These cuts do not approach the roughly 20% Blood Sun CPU reduction still needed from the 3.733983x gate. The ineffective new levers were removed, and the final `./build.sh release -- --target mtg` restored the binary to the pre-trial source. Next prioritize a broad unique ordinary-base / breakpoint-continuation family using existing shape captures, checking representative reach before another rule; avoid repeating the exact land-order and City families.

### Wrap audit after low-reach semantic screens (2026-11-28)

The user now prefers a reviewable wrap over another succession of small trials and may explicitly authorize an exception to the 3x admission rule. No exception has yet been granted. The last measured **full-play** 630-game same-run ordinary depth-5 ratio is **3.733983x**: the worse Blood Sun block is 1,321,052/50 = 26,421.04 core CPU ms/game, against pooled same-run Hinata (841,102 + 1,281,648)/300 = 7,075.833 ms/game. At that denominator, reaching 3x requires about **19.66%** less Blood Sun CPU. External ~12-core load affected the run; this same-run ratio is an admission observation, not a causal before/after speedup claim. No later sub-percent charged-work trial warrants a repeat 630-game gate.

The last attempted mulligan generation was stopped at **120,480/754,112** size-seven floor rollouts, before smaller-hand batches and refinement. Its earlier **2.04x** gate used reduced fallback bottoming and was withdrawn. The first full-bottoming suite measurement then failed at **6.65x**, but used a different worst-case shape (two-head Blood Sun against depth-5 Hinata), so it is not a like-for-like speed comparison with today's ordinary depth-5 3.733983x. The current full-play gate is below 4x but still above the pinned 3x ceiling. The old generator journal must be checked for play-identity compatibility before any restart.

Quality remains a separate unresolved condition. The last saved-reference screen passed **12/12 full-play games and 12/12 first-winning-turn handoffs** under the measured composition. The 630-game gate itself had a historical ordinary seed3003/index1 **T6→T7** change relative to an earlier binary/configuration, plus same-turn digest changes; it must not be described as first-win exact. Same-current-binary off/on replay gave T7 in both arms, while a fixed Grim Tutor bottom found a legal T5 sibling; the unforced miss is a bounded search scheduling/context issue, not evidence that the route was removed. A narrower default-off cached-depth-1 price arm later improved this index T7→T5, but cost changed only -0.307% in paired blind100 and +0.376% in paired nonblind100, so it was not included in the gate composition.

Bottoming is visibly expensive, but no representative **CPU** share has been established. In the current-composition blind100 control, `BottomCards` recorded **48 decisions, 539 rollouts, and 2,163.391 s of summed thread steady-clock duration**, versus **2,697.649 s** summed job `cpu=` (nominal 80.2%). The timer uses `steady_clock`, so external descheduling can inflate that ratio; its diagnostic label `cpu=` does not make it per-thread CPU. In an atypically heavy locked i7+i26 pair, bottom-trial attributed charged work was **3,379,286/3,509,060 = 96.3%**. Neither number is a suite-wide CPU attribution. Full-play bottoming depth and budget remain unchanged.

**Decision needed before generation:** explicit user authorization to waive the 3x cost gate for the measured 3.733983x composition, and a separate decision on whether to accept the unresolved historical seed3003/index1 first-win discrepancy or require a new same-binary quality gate. Until then, no mulligan profile generation and no `VERIFIED_GATE_PASS` marker. If an exception is approved, record it as an exception rather than creating a marker reserved for a verified below-3x gate; verify journal compatibility before starting a fresh or resumed profile.

### Profile restart readiness audit (2026-11-28)

A read-only inspection found the stopped journal in the older `/workspaces/MagicDeckTester2/.claude/worktrees/bloodsun/decks/Blood Sun/` deck folder, **not** in this optimization worktree or the current main checkout. It is 3.0 MB (61,459 lines); its header records `play_digest=a4b426b213f42f76`, `commit=31adb0252+dirty`, `K=19`, `R=30`, `depth=1`, `budget_ms=1`, `max_turns=8`, and seed base 1,000,000. Its SHA-256 is `0535e56e405d93d9a9837f5b3d242b8dde002f86dadecba0ea471c6b4ce32825`; two rotated backups remain beside it. The current worktree is at `58bd91f41` with dirty Blood Sun source, and the current play digest has **not** been computed at the generation settings. Therefore journal compatibility is **unverified**; do not move or resume it by assumption. The generator's `PlayIdentityAllows` compares play digests when available and refuses a mismatch. A deliberately mixed-provenance retain override exists but requires explicit user permission and verification, and is not part of the current plan.

A read-only `python3 scripts/suite_gate.py --require 'decks/Blood Sun'` returned exit 3: Blood Sun is **not in the regression suite**. The mulligan-profile workflow makes suite membership a hard precondition, and its driver checks it before starting rollouts. Thus a possible user cost exception alone is insufficient operationally: suite admission/ground truth must also be explicitly authorized despite the failed 3x rule, then established before generation. No suite file or journal was changed in this audit; no generation was started. The below-3x `VERIFIED_GATE_PASS` marker remains reserved for an actual verified pass plus profile launch.

### Route-cost feasibility check after wrap request (2026-11-28)

No new main-session inbox guidance or cost exception arrived. I reread the existing current-composition nonblind100 `bproute_work_nonblind100.err` and the source of `MTG_FOLD_LAND_ORDER`, without running another batch. The outer lookahead's **site-10 section arm** logged 1,209,246 scored candidates and **6,152,409 inclusive charged units**; named Sun site logged 410,351 scored and 4,402,083 inclusive units, while named Grim and Revelation were only 22,745 and 6,450 inclusive units. Continuation-drop rearm logged **zero at that particular outer scoring host**, even though the earlier context probe counted 1,653,771 rearm-list observations inside rollouts. These buckets cannot be added into a removable-work forecast: child work may overlap, and the land→dropmaker→land rearm is required for legal lines.

The existing search-only land-order fold requires active Sun's single land-entry class, no spells cast this turn, no floating mana, and a previously played held land. It also requires `g_rollout_nest==0`. Its ordering proof begins at the searched decision root and relies on a matching earlier land choice being offered. Inside a rollout, the first land has already been chosen by policy; the same sibling is **not guaranteed**. Extending that fold to rollouts would need a new proof or a recorded alternate first-land route, plus cast/color/ETB and Blood Sun boundary equivalence. The corrected current-composition blind100 A/B already measured the search-only rule at just **0.387%** charged saving. Therefore current captures do not justify a rollout-fold implementation or another large gate run. A fresh semantic candidate would have to show representative *reached* and removable work with a same-first-win sibling before implementation. With the user moving toward wrap, the concrete pending decisions remain cost/suite exception and first-win quality acceptance; no profile or pass marker was created.

### Measured rollout land-order eligibility, no sibling proof (2026-11-28)

I added a temporary, default-off **read-only** probe to the existing `MTG_FOLD_LAND_ORDER` guard. With the search-only fold enabled in both arms and all current-composition flags explicit, it evaluated the same predicate inside rollouts but did not remove any rollout plan. The Release `mtg` build passed. Locked full-play effective seed2009/index7 and seed2028/index26 retained exact T5/T5 first wins, digests `d633a230663b225a` / `341d4bd308e6a64d`, and charged work **1,119,145 + 2,388,285 = 3,507,430** with probe off and on. The probe therefore did not alter this search path. Raw captures: `autonomous_worker/rollout_land_probe_{0,1}.*`.

The probe found **35,662 rollout candidate lists** with **75,442 plans** satisfying the searched fold's current land-order predicate. The first six samples were on turns 4–5, `g_rollout_nest=2–3`, one land already played, and zero spells cast this turn; individual lists had 1–3 lower-signature land-first plans. These are eligible list entries, not unique states, post-apply exact twins, or proof that the alternate first-land order was scored earlier in the same rollout. Even the optimistic direct one-charge-per-plan ceiling is **75,442/3,507,430 = 2.15%** on this atypical heavy pair, before any sibling restriction; search geometry and uncharged enumeration CPU could differ. The paired sequential CPU numbers under external ~12-core contention are not causal.

The temporary probe was removed after the measurement, restoring the original search-only fold source. No rollout pruning rule was adopted: its critical earlier-order sibling is still unproven, and the direct-charge ceiling on this heavy pair is small relative to the ~19.66% Blood Sun CPU reduction needed at the last full gate's Hinata denominator. A further land-order trial would need a *reached*, same-state sibling witness and representative cost reach, not these eligibility counts alone. Full-play bottoming settings were unchanged; last full same-run gate remains 3.733983x and no profile or pass marker exists.

The post-probe `./build.sh release -- --target mtg` restore build passed. `rg` found no remaining `MTG_FOLD_LAND_ORDER_ROLLOUT_PROBE` source, and `git diff --check` passed. The raw probe outputs remain under `build/scratch/bloodsun/autonomous_worker/`; no behavior trial or 100-game screen was launched from these eligibility counts.

### Representative current-composition node-kind reach (2026-11-28)

I ran the existing **read-only** `MTG_NODE_KIND_ATTRIB=1 MTG_ROLLOUT_STATS=1` counters on the first 15 nonblind games of each ordinary depth-5 Blood Sun gate block, with the pinned current Ulamog, Revelation, guarded pre-Sun safe-drop, condemnation, and full-play bottoming flags. The `nodekind_representative30_manifest.json` retains seeds 2002/3003 and 20 virtual-ms budgets; only each block's game count was reduced from 50 to 15. No source or search behavior changed. Every per-game win turn, digest, and charged-unit count matched the first 15 games in the prior current-composition `gatefloor_twomaker_control_nonblind100` capture (30/30 exact). Raw output: `autonomous_worker/nodekind_representative30.{out,err}` and its per-game files.

The 30 games charged **9,330,374 units** in total. The node-kind scopes attributed **7,788,888 units to bottoming trials (83.5%)** and **1,541,428 to real play (16.5%)**; the 58-unit difference from the job total is outside these diagnostic scopes. This is a representative *indexed prefix*, not a suite-wide CPU percentage. In bottom trials, `other(base casts/lands/pass)` took **2,569,271 units (33.0%)**, breakpoint continuation variants **2,153,348 (27.6%)**, extra-turn casts **1,054,898 (13.5%)**, tutor casts without packages **709,619 (9.1%)**, Revelation packages **699,795 (9.0%)**, and breakpoint child nodes **562,142 (7.2%)**. `other` includes rank-zero breakpoint variants (`bp_choice==0`), so 33.0% is not removable true-base work. The categories attribute inner charges and do not prove branch equivalence or potential savings. The diagnostic's thread-summed steady-clock timings were not used as CPU attribution under external contention.

This broader slice confirms that bottoming is a large part of charged search while preserving the mandated full-play settings. It does **not** reveal a single sound, reached branch cut plausibly worth the approximately **19.66% Blood Sun core-CPU** reduction needed at the last gate denominator. The previously measured City, Exploration, and searched land-order rules each saved under 0.4% blind charged work, and the rollout land-order eligibility probe lacked a same-state scored sibling proof. In view of the user's wrap preference, no new speculative rule or 630-game gate was launched. Last full same-run admission remains **3.733983x Hinata**, saved references last passed 12/12, and mulligan generation awaits an actual <3x pass or explicit cost/suite exception plus quality and journal-identity decisions. `VERIFIED_GATE_PASS` remains absent.

### Stopped mulligan journal play-identity preflight (2026-11-28)

I completed the previously pending **read-only play-identity check** before any profile restart. `./build.sh release -- --target mtg-analyze` passed, then a copy of the current Blood Sun deck/profile/buckets was placed only under `autonomous_worker/play_identity_probe/`. I ran the current `mtg-analyze` on that isolated copy with the exact current gate runner's Blood Sun flags, `--gen-mulligan fast` (R30), and `MTG_KEEP_DISCOVERY_ONLY=1`. The 64-game digest battery used **d1/b1, max-turns 8, seed base 1,000,000**, matching the stopped journal's play settings. It reported current play digest **`450ef47de4003941`**. I stopped the process immediately after the digest, before equivalence discovery completed; no mulligan cells were generated. The diagnostic script and output are `autonomous_worker/play_identity_current.sh`, `.out`, and `.err`.

The untouched stopped journal records **`a4b426b213f42f76`** at d1/b1, max-turns 8, R30. Its SHA-256 remains `0535e56e405d93d9a9837f5b3d242b8dde002f86dadecba0ea471c6b4ce32825`. `PlayIdentityAllows` in `src/analyzer/ExhaustiveKeep.cpp` refuses a normal journal resume when both play digests exist and differ. Thus the saved 120,480 size-seven rollouts **cannot be reused as an ordinary same-play resume** under the current composition. The mixed-provenance `MTG_KEEP_RETAIN_FOREIGN` path is explicitly user-permission only and has not been authorized; no override was set. An authorized profile generation would need a fresh journal for current play, unless the user separately authorizes and validates a mixed-provenance run. The prior no-flags digest probe also yielded a different digest (`6bd9a13c0ce85976`), which confirms flags matter and is **not** the current gate identity.

This preflight does not change the cost verdict or first-win status: the last full same-run ordinary d5 gate still fails at **3.733983x Hinata**; saved references last passed **12/12**, with the historical seed3003/index1 discrepancy still unresolved. Blood Sun is still outside the regression suite. No suite admission, generation, or `VERIFIED_GATE_PASS` marker occurred; no engine, build, or analyzer process remains running.

### Current configuration and remaining branch reach audit (2026-11-28)

With no new inbox guidance or cost exception, I reviewed the current representative node-kind attribution against the already measured semantic levers, without starting another engine run or changing source. The 30 nonblind gate-prefix games attributed 33.0% of bottoming trial charges to `other` (including rank-zero breakpoint variants), 27.6% to breakpoint variants, 13.5% to extra-turn casts, 9.1% to nonpackage tutor casts, and 9.0% to Revelation packages. These categories describe **inner charged work**, not exclusive removable branches or CPU time; a category's full percentage is an impossible optimistic bound for a narrow rule. The existing pending-Warp deferral changed only **961/3,932,890 units (0.0244%)** on the earlier locked i7/i26 pair and has a real semantic caveat (banking another turn with spare mana now). The true-base post-apply duplicate audit measured a **0.23% loose CPU ceiling** for the exact duplicate pre-apply fold on its pair, and the rollout land-order eligibility probe had only a 2.15% direct-charge ceiling on its atypical pair without a scored sibling proof. The current-composition blind100 City, Exploration and searched land-order trials each saved <0.4% charged work. These samples are not additive, but they do not support another full gate or a new low-reach rule.

The measured configuration is pinned by `autonomous_worker/revguard_fullgate_flags.json` and `run_rev_cont_pair_safe.sh`/`run_active_drop_condemn_safe.sh`. Its explicit composition flags are broad future opponent-only Ulamog targets, the two pre-Sun Revelation/Fastbond route flags, guarded pre-Sun safe-drop, and cached-depth-1 floor **off**; the runner also enables the adopted active-Sun land-hold, cast/land order, condemnation, and pending-base Revelation continuation options. `git diff --name-only` reports intentional worktree changes in `scripts/turn_census.py`, `src/ai/{AIEngine.cpp,DecisionProvider.h,DecisionProviders.cpp,DecisionProviders.h,TurnSolver.cpp,TurnSolver.h}`, `src/core/GameEngine.h`, two Blood Sun unit tests, and this ledger. All were already dirty Blood Sun work; this audit changed only the ledger. The current Release `mtg` binary hash is `ff1e3efd594588b6b5628fdb86acb0db2e278422a2132b81b2b2fec005576077`; the historical full-gate manifest pins an older binary, so its **3.733983x** remains the last actual same-run admission result, not a new current-binary gate measurement. The 30-game diagnostic did reproduce per-game wins, digests, and units against its prior current-composition control.

The next optimization attempt, if the 3x rule remains mandatory, must target **unique** base/continuation choices with representative charged reach and a visible same-first-turn sibling, then pass paired 100-game quality/cost screens before another 630-game CPU gate. The high-volume null-site extra-land-drop rearm remains a possible family, but its first-land sibling is not guaranteed inside rollouts; disabling it would break required land→dropmaker→land lines. In view of the user's wrap preference, no speculative source cut was made here. A cost/suite exception and the separate historical first-win quality decision remain the only available path to profile generation without a new verified <3x gate; the fresh-play digest mismatch means a new journal would be required. No mulligan generation or pass marker occurred.

I also checked whether the 83.5% bottom-trial charged share exposed a simple exact duplicate rollout cut. `AIEngine::BottomCards` already enables `MTG_BOTTOM_NAME_DEDUPE` by default and canonicalizes same-name bottom subsets/candidates before `bottom_rollout`; its default-on `MTG_BOTTOM_TURN_CUT` stops trials once they cannot beat the best known win turn. This rules out treating duplicate physical copies or fully explored losing suffixes as an unimplemented broad cut. Any further bottoming gain must come from the underlying unique play-search branches while keeping the same depth and budget.

### Current-composition pending-Warp reach screen (2026-11-28)

The representative nonblind 30-game node-kind run attributed 13.5% of bottoming trial charged units to extra-turn casts, whereas the old two-hand `MTG_BLOODSUN_DEFER_WARP_WHEN_PENDING` trial saved only 0.0244%. To test whether that discrepancy reflected broader population reach after the current Ulamog/Revelation/guarded-safe-drop composition, I ran the existing default-off pending-Warp lever on the same Release binary, runner, 2×15 manifest, diagnostic counters, and full-play settings as `nodekind_representative30`, changing only `TRIAL_DEFER_WARP=1`. No source change or new bottoming restriction was made. Raw: `autonomous_worker/warp_pending_current30.{out,err}` and its per-game files.

All **30/30 first winning turns** matched the control. Eleven per-game play digests changed at the same win turn (eight in seed2002, three in seed3003), so the arm was not inert. Charged work was **4,271,501→4,272,267** units in seed2002 and **5,058,873→5,066,005** in seed3003, total **9,330,374→9,338,272 (+7,898; +0.0846%)**. The largest one-game increase was seed3003/index11 **631,984→639,344** units (+7,360), with its T6 win unchanged. Sequential CPU under external contention is not used as a causal comparison. The extra-turn node-kind bucket counts *all* extra-turn casts, while this provider rule applies only to a held Time Warp with an already-pending own extra turn and hand size ≤7; its small work effect is therefore mechanically compatible with the broad bucket. A second Warp cast can bank an extra turn using spare mana now, so the rule is not an unconditional semantic dominance. It remains **off**; no blind100 or full gate is justified by this cost reversal. The last 630-game same-run gate remains **3.733983x Hinata** and fails, refs last passed 12/12, and no profile or marker was created.

### Rollout continuation sibling audit (2026-11-28, turn 76)

I reviewed the rollout deferred-wave path before treating the high null-site extra-drop list count as removable branches. `SolveWithLookahead` applies each `BpWaveWalker` variant, then `LaWaveDup` compares its post-apply `BuildDedupKey`/`EotHoldFoldKey` against states already reached in the pass. `LandTwinDup` additionally folds commuting land entries only after an earlier evaluation has a clean, uncut watermark. Exact and eligible land-order twins in this scored wave therefore already avoid downstream rollout. A new pre-apply skip could save copy, application, and key construction, but needs a proven earlier sibling for the particular plan and breakpoint return path. The prior true-base duplicate CPU audit bounds a different family and cannot be transferred to these variants.

The searched-only `MTG_FOLD_LAND_ORDER` proof depends on the first held-land position being an enumerated root choice. It explicitly requires `g_rollout_nest==0`, no spells cast this turn, no floating mana, and one provider commutation class. Inside rollouts the first land can instead be selected by policy; post-Revelation and Land→Exploration/Fastbond→Land chains also violate the no-cast premise. The site-10 rearm intentionally reopens choices after a continuation. These source facts explain why 1.65 million rollout rearm list observations and 75,442 eligible land-order plans on the atypical i7/i26 pair do **not** prove a safe pre-apply prune or a plausible ~20% CPU gain. No source change or engine run was made. A worthwhile next optimization measurement would be a representative, scored sibling-and-inclusive-work census for a unique continuation family, recording exact post-apply state, breakpoint site/return behavior, Sun segment, and clean evaluation. The user's wrap preference argues against a large exploratory run on this weak lead. The 3.733983x gate, 12/12 saved references, and profile/marker status are unchanged.

### Deferred-wave duplicate provenance from saved captures (2026-11-28, turn 77)

I parsed the already saved `bothguards_i26_waveprobe.err` and `bothguards_i49_waveprobe.err` to test whether the many post-apply duplicate deferred-wave states support a local same-slot rank fold. These are older locked-hand captures, **not** a current-composition representative population or CPU attribution. For i26, 103,238/245,062 scored variants (42.13%) reached a duplicate state: 7,394 same slot (7.16% of duplicates), 41,137 another slot/base, and 54,707 wave zero. For i49, 109,514/324,736 (33.72%) were duplicates: 11,878 same slot (10.85%), 83,526 another slot/base, and 14,110 wave zero. The probe's `dup_cross sameb=0` counter says the cross-slot matches in these captures all belong to a **different base plan**; the same-base cross-slot count is zero. Across both hands, only 19,272/212,752 duplicate variants (9.06%) are local same-slot repeats; 90.94% need cross-base or wave-zero knowledge.

This matters for a pre-apply proposal: a same-slot list-rank canonicalization can reach only the small local slice, and even there the resulting state may depend on breakpoint return behavior. Cross-base and wave-zero equivalence is established only by the *post-apply* state key, so the current dedup already avoids their downstream rollout but cannot omit their copy/apply by comparing list ranks alone. The duplicate count is a count of plans, not measured CPU cost or removable charged work. No new rule, test run, or gate was justified by these older two hands. Next, if the 3x gate remains mandatory, a representative current-composition **CPU cost attribution for cross-base/wave-zero duplicate applies** would be needed before a complex exact pre-apply mechanism; the user's wrap preference argues against starting it without a concrete proof route. The last same-run gate remains 3.733983x and fails, saved references last 12/12, and no profile or marker has been created.

### CPU hotspot cross-check and admission decision (2026-11-28, turn 78)

I re-read the saved `land_cost_perf.data` profile rather than launching another engine batch. `perf report --stdio -g none --no-children` found 8,458 task-clock samples, none lost, on a corrected full-play i7/i26 pair with both T5 wins and 3,932,890 charged units. The largest *self-time* symbols were `BuildSimKeyBase` **4.46%**, `CollectActions` **4.36%**, `operator new` **2.28%**, `ApplyPlanDirect` **2.12%**, `CollectActivationKeys` **2.09%**, and `GameState` copy construction **1.86%**. The earlier call-graph reading of this same capture gave `ApplyPlanDirect` about **17.0% inclusive**, `CollectActions` 9.8% inclusive, and `EnumeratePlansCore` 6.2% inclusive. Self and inclusive percentages answer different questions; inclusive stacks overlap. This profile is an older locked-pair composition, not representative gate CPU, but it rules out claiming that simply removing duplicate *applications* can by itself deliver the **19.66%** Blood Sun CPU reduction needed at the last same-run Hinata denominator: even the impossible elimination of every `ApplyPlanDirect` invocation reaches only ~17% inclusive on that pair. A broad search-width or general per-node improvement would still need quality and representative A/B proof.

The latest current-composition blind100 semantic screens each saved <0.4% charged units and all first-win turns; the pending-Warp current 30-game screen increased work. No high-reach, quality-safe branch cut is presently established, and another 630-game gate on these arms would spend substantial CPU without a plausible pass. The last actual full-play same-run gate remains **3.733983x**, saved references last passed **12/12**, with historical seed3003/index1 first-win scheduling and Blood Sun suite admission unresolved. The stopped profile journal's play digest differs from current play, so a fresh journal would be required. I requested an explicit **conditional Blood Sun-only cost-gate exception** from the user, with the first-win/suite decisions still to be resolved before any generation; no answer or exception is presumed. No source change, new engine run, mulligan generation, or VERIFIED_GATE_PASS marker occurred.

### i1 first-win audit and reviewable admission note (2026-11-28, turn 79)

I revisited the saved seed3003/index1 traces and current-binary controls before treating the historical gate T6→T7 as a new-arm regression. Both current-binary flag-off/on replays kept the same attempt-1 hand, bottomed Grim Tutor, and executed an identical T7 trace. Both fixed-Grim-bottom current-binary arms found the same executable T5 route; forced bottoming changes search/cache context, so this is a reachability witness rather than proof the ordinary policy will choose it. The first unforced/forced fork and the warmed-depth-1 overrun are already detailed in the preceding gate-price section. The preceding T6 full-gate trace was from an older binary/configuration; no current-binary flag attribution or clairvoyance claim is justified. This keeps **quality acceptance** separate from the failed cost gate.

I wrote `autonomous_worker/wrap_decision.md` to make the admission choice reviewable: 3.733983x same-run cost, 12/12 saved references, the i1 historical discrepancy and reachable sibling, suite exclusion, current-versus-stopped profile digest mismatch, exact measured flags and dirty files, and the actions required under either a verified 3x route or an explicitly granted exception. This is documentation only; no engine run, behavior change, suite admission, profile generation, or pass marker. The previously asked conditional exception has no answer yet and is not presumed granted.

### Cached-depth-1 price provenance feasibility (2026-11-28, turn 80)

I inspected the current `FSLineWin`/hybrid ladder source to test the main-session suggestion of pricing a warmed depth-1 pass from its memo entry's original compute work. The ladder's `c_prev` is the **root pass's** delta of `budget->Used()` around `FSLineWin`; the next-pass start gate multiplies that observed delta by its growth estimate. `FSLineEntry` carries a line, a no-win cutoff bound, a cut bit, and an order signature, but no compute-cost provenance. More fundamentally, the persistent `gamelc` reads and stores are restricted to `g_fsline_nest > 0` and `!bp_root`: they are **interior** answers, while the ladder's root cost includes an entire combination of interior hits, misses, enumeration, and rollout. The local `FSLineCache` is per `FullSearchLine` decision call and shares entries across its own passes, not an original-cost record across bottoming and later real play. Therefore adding a single cost field to an `FSLineEntry` would not reconstruct the uncached depth-1 root price that was 62 units in the unforced i1 warm context versus ~15,800 in the forced-bottom context.

A principled predictor would need a new root-state/context cost history or a structural breadth estimate, with cutoff, leaf kind, breakpoint suppression, hidden-library/blind context, and cache warmness handled explicitly; it would still change which deeper pass starts. The broad 4,000-unit floor saved 20.35% blind100 charged work but lost a same-hand first win, while narrow quality guards erased most of that gain. In view of the user's wrap priority, I did not implement a new floor surrogate or launch another large screen on this unproven mechanism. Full-play bottoming remains unchanged; last gate 3.733983x fails, saved references last 12/12, and no profile or marker exists.

### Suite and fresh-profile preflight (2026-11-28, turn 81)

I checked the actual suite/profile driver prerequisites without changing source or launching a game. `python3 scripts/suite_gate.py --require 'decks/Blood Sun'` exits **3** and names the missing Blood Sun deck/profile mappings and smoke/regression/overnight rows; `mullgen.sh run` enforces this before generation. The existing Blood Sun `.profile.json` has `mull_gen_depth=1`, `mull_gen_budget_ms=1`, and `expected_buckets=19`; those are generation settings, not the ordinary d5 full-play bottoming settings for the cost gate. The `fast` recipe is R30. The stopped journal is preserved and has a different current play digest, so a fresh journal would be required after authorization. `autonomous_worker/suite_profile_preflight.md` records the concrete conditional sequence, including per-game ground-truth audit and the unresolved seed3003/index1 first-win decision. No suite rows, GT, journal, profile, source, or search flags were changed. The last measured full same-run gate remains **3.733983x Hinata**, last saved references **12/12**; conditional cost exception remains unanswered. `VERIFIED_GATE_PASS` is absent.

### Highest self-CPU path and saved land-pair reach (2026-11-28, turn 82)

With no new inbox message, I revisited the saved corrected full-play perf capture and the current `BuildSimKeyBase`/`CollectActions` call sites for a general optimization with enough reach to justify development. `BuildSimKeyBase` contributes **4.46% self CPU** on that older locked i7/i26 capture and already reuses a thread-local sort buffer; it folds future-determining fields and bills `workctr::kSimKey`, so omitting folds or bypassing the work charge would change memo correctness or the virtual budget. `CollectActions` is **4.36% self CPU**. These self-time slices are not representative gate ceilings for all possible changes, but a local speedup in either body alone has no measured route to the **19.66%** Blood Sun core-CPU reduction needed at the last Hinata denominator. The saved current-composition pre-Sun same-list census found only **81** bottom-trial Carnarium/Rot Farm lists in the locked i7/i26 pair, with inclusive charges of 865/865 true-base units for the two names; a pair-specific land-order rule is similarly poor gate reach and would still need color/cast timing proof. The high-volume pre-Sun land-versus-hold family already exhibited a large downstream cost reversal under the broad safe-drop rule, while the guarded form saved only 0.669% blind100 charged work. I made no source or engine change and did not launch another gate on a low-reach hypothesis. The 3.733983x cost gate still fails, refs last 12/12, and the exception request remains unanswered.

### Null-site extra-drop continuation proof boundary (2026-11-28, turn 83)

I audited the concrete high-frequency site-10 route before turning its 1,653,771 rollout rearm-list observations into a branch prune. `LandDropNewlyOpen` requires a newly played/opened drop, an unused available land drop, and an actual unstaged land in hand. After a continuation land, `ApplyPlanDirect` deliberately sets `deferred_site10_origin=2`, `deferred_drop_rearm=true`, and `deferred_cantrip_site=nullptr` to expose the next legal drop. These are real reachable choice points, including Revelation→land and Land→Exploration/Fastbond→Land. They cannot be removed by treating the null cast site as redundant.

The existing `MTG_FOLD_LAND_ORDER` requires `g_rollout_nest==0`, no spells cast this turn, no floating mana, held-since-main-1 lands of one entry class, and land-first plans. Its proof needs the earlier first-land choice to have been enumerated at the searched root. A rollout can instead choose that first land by policy, so dropping its later second-land branch would lack the required earlier same-state sibling. `LandTwinDup` already checks exact/canonical **post-apply** state and skips only after an earlier clean, uncut evaluation; a pre-apply fold based only on the two land names would bypass that safeguard and can change breakpoint return/pins. The broad pre-Sun post-apply class was already measured on blind100: 104,943 additional clean twin skips but only **0.453%** charged saving, with copy/apply still paid. This source and prior A/B audit does not establish a gate-sized safe rollout fold. No new flag, code change, engine run, profile, or marker; last gate **3.733983x**, refs last **12/12**. The remaining optimization target is a representative unique base/continuation family, not the count of rearm lists.

### Representative 30-game base/continuation cost split (2026-11-28, turn 84)

I ran the existing read-only `MTG_BASE_CAND_CENSUS=1` with `MTG_NODE_KIND_ATTRIB=1 MTG_ROLLOUT_STATS=1` on the same **current-composition** nonblind ordinary d5 2×15 manifest and runner as `nodekind_representative30`, with full-play bottoming unchanged. The runner pinned broad Ulamog, both Revelation/Fastbond route flags, guarded pre-Sun safe-drop, fail-closed pending-base continuation, and cached-d1 floor=0. One batch with `nproc=24` ran at a time. **All 30 per-game win turns, play digests, and charged units matched the prior control exactly**; the two jobs remained 4,271,501 and 5,058,873 units, 9,330,374 total. Thus the diagnostic did not perturb charged search in this sample. Its CPU is inflated by per-candidate timing and external contention and is not a cost A/B.

At the lookahead host, **1,207,507** candidates reached a charge. Explicitly, bottom trials reached **655,902 true-negative base plans** with 3,566,692 overlapping inclusive units, **297,729 single-site rank-zero breakpoint variants** with 1,389,677, and **110,995 uniform rank-zero variants** with 390,496. Real play reached 83,799 / 41,968 / 17,114 respectively, with 485,152 / 229,660 / 77,796 overlapping inclusive units. The bottoming true-negative base group is **38.2% of total job units if taken as an impossible inclusive upper bound** (3,566,692/9,330,374), not a removable share; nested candidate scopes overlap. Its largest visible subshape is pre-Sun, actionless, land-played: 113,373 reached bottom-trial candidates and **986,972 overlapping inclusive units**. The previous broad safe-drop trial showed that removing nearby hold branches can *increase* downstream work, so this shape count is a target for proof, not an adoption case.

The CPU-timed post-apply duplicate slice explains why exact pre-apply folding is too narrow by itself. True-negative bases had 128,475 exact duplicates, costing **6.031 thread-CPU seconds** in copy-to-key plus apply; 30 land twins added 0.005 s. Single-site rank-zero variants had exact/land-twin copies and applies costing **4.154+5.816=9.970 s**; uniform rank-zero variants cost **8.920+9.366=18.286 s**. All measured duplicate copy/apply costs sum **34.291 s**, only **4.83%** of this diagnostic batch's **709.931 s** summed job core CPU. This is a loose ceiling for a fold that removes *only those duplicate copy/apply operations* on this particular measured sample; it does not price list generation or establish gate-wide CPU, and the diagnostic timers add overhead. Unique true-negative candidates numbered **507,804** and consumed **102.432 s** copy-to-key/apply, much larger than their exact duplicate slice. This supports targeting unique semantic branches rather than further exact duplicate folding. No new prune, full gate, source change, profile, or marker was made; last admission gate remains **3.733983x** and refs last **12/12**. Raw `autonomous_worker/basecand_representative30.{out,err}` and per-game files.

### Representative pre-Sun same-list land-pair reach (2026-11-28, turn 85)

I used the same current-composition 30-game census to bound two concrete pre-Sun land-order ideas before changing provider behavior. Carnarium and Rot Farm co-occurred in **4,445 bottom-trial generated lists** and 406 real-play lists. Across held-Sun and no-held-Sun strata and true-negative plus rank-zero candidates, the Rot Farm side reached **67,447 overlapping inclusive charged units**, at most **0.723%** of the 9,330,374-unit sample even if every such candidate could be removed. In the narrower Sun-not-held bottom-trial scope, its side was 43,466 true-negative plus 10,355 rank-zero units, **53,821 (0.577%)**. These numbers are an optimistic overlap-prone bound, not realizable A/B savings: the two Karoo colors, bounce choice, intermediate cast timing, and distinct breakpoint metadata still need proof. The old i7/i26-only census saw 81 lists; its low reach did not represent this wider sample, but the corrected representative reach still cannot plausibly supply the roughly 19.66% core-CPU gate reduction alone.

Blooming Marsh and Overgrown Tomb co-occurred in 1,389 bottom-trial lists. The no-held-Sun bottom-trial Tomb side reached only **7,161 true-negative + 2,158 rank-zero = 9,319 overlapping inclusive units (0.100% of sample)**. Tomb and Marsh also differ in land type, life, and future untapped entry, so this is no unconditional equivalence. I did not add a land-pair rule or run a broad A/B on these low-ceiling scopes. This turn changed only documentation/status. The last full same-run gate remains **3.733983x**, the saved references last passed **12/12**, and no profile or pass marker exists. The pending conditional cost exception has not been authorized; the next step is to act on new guidance or, if 3x remains mandatory, require representative gate-scale reach before implementing a semantic branch cut.

### Bottoming CPU interpretation and wrap limit (2026-11-28, turn 86)

I checked the `BottomCostScope` implementation in `AIEngine.cpp` before using its blind100 timing as a CPU percentage. It times `BottomCards` with `std::chrono::steady_clock`, then prints the summed duration as `cpu`; the name is misleading under the external roughly 12-core contention because thread descheduling can be included. The current-composition nonblind30 **charged-work** attribution is sound for its sample: 7,788,888 of 9,330,374 units (83.5%) inside bottoming trial games. That is neither a CPU share nor proof that bottoming settings can be reduced. A reliable per-thread CPU share would require new thread-CPU instrumentation and another run; the already measured charged share is sufficient for the present wrap decision, so I did not spend a new batch solely on that metric.

The last attempted mulligan run's provisional 2.04x used reduced fallback bottoming and was withdrawn; its subsequent full-bottoming 6.65x suite-shaped cost used a different workload. Neither is a like-for-like causal baseline for the ordinary d5 full-play 3.733983x gate. The latter remains below 4x, above 3x, with saved references last 12/12 and the historical seed3003/index1 first-win discrepancy unresolved. `autonomous_worker/wrap_decision.md` now states these limits and the representative land-pair ceiling. No source change, engine run, profile launch, or pass marker this turn. The conditional cost exception remains unanswered.

### No-Sun land-versus-hold reach bound (2026-11-28, turn 87)

I revisited the largest candidate family in the representative current-composition nonblind30 census with its exact provenance split. For bottoming true-negative bases with Sun neither active nor held, an open land drop, and no cast, **hold** reached 33,342 candidates / **490,873 overlapping inclusive units**, while **play a land** reached 113,373 / **986,972 overlapping inclusive units**. The land side is 10.58% of the 9,330,374 total as an optimistic charged-work upper bound; the hold side is 5.26%. These sides are not additive and are not a proven same-list equivalence: a candidate may have later casts, land colors and ETB timing differ, and nested scopes overlap. Rank-zero breakpoint variants are distinct and were not silently folded into this base-plan bound.

The broad pre-Sun safe-drop experiment already tested a nearby high-reach choice and raised locked i7 work from 1,128,035 to 1,936,315 units despite preserving its played digest; the exact expensive T4 root was affected indirectly through search/cache history. Its guarded version saved only 0.669% on blind100. Therefore raw land/hold reach does not justify reverting to the broad rule or another full gate. A new rule would need to show which visible states have a clean same-turn sibling and explain the earlier downstream cost reversal under full-play bottoming. No new branch rule, build, engine run, or quality result this turn. Last full same-run gate **3.733983x** fails; refs last **12/12**; conditional exception unanswered; no profile or marker.

### Safe-drop i7 first expansion site (2026-11-28, turn 88)

I compared the saved `presun_i7_{base,trial}_census.tsv` rows in order by exact `skey`, turn, root, probe, and site. The first 67 rows preserve that identity/order, so the T4 explosion is not the first observed fork. The earliest large matched expansion is **T1 after Exploration is on the battlefield**, with hand Blooming Marsh, Lotus Vale, Overgrown Tomb, Scorched Ruins, Time Warp and tapped Copperline Gorge: root-1 units **9,471→243,575**, lookahead candidates **2,405→126,613**, rollout calls **895→27,352**, enum misses **833→13,694**. Another T1 post-Exploration root with two Scorched Ruins grows **4,700→148,820**. The later T4 exact-key root grows **23,231→450,023** while its immediately preceding hybrid root remains about 18,000 units in both arms. Thus the observed cost reversal begins in active-Exploration lookahead, while the T4 expansion can involve changed downstream search/cache history. Enum clears appear after the expansion (0→2 at the first T1 root and 0→3 at T4), but the saved counters do not distinguish count-cap from byte-pool clears or prove that clears caused the initial expansion.

Source `BloodSunProvider::LandPlayOffered` confirms the broad safe-drop hold cut runs with active Exploration; `MTG_BLOODSUN_PRE_SUN_SAFE_DROP_KEEP_EXPLORATION=1` returns early in exactly that visible family. The guard was already measured at **-0.669% blind100 charged units, 100/100 exact first-win turns and digests**, and remains the measured configuration's guarded form. A narrower guard would need a new semantic reason and a representative saving, not merely the matching T1 hand. No new flag, build, engine run, profile, or marker this turn. The last full same-run gate remains **3.733983x**, saved references last **12/12**, conditional exception unanswered.

### Representative solve-memo capacity A/B (2026-11-28, turn 89)

The current 30-game representative batch reported 71 wholesale `SolveMemoized` clears. Source documents a previous depth-5 tail game where raising `MTG_SOLVE_MEMO_CAP` from 16,384 to 65,536 materially reduced misses and enumeration, so I ran an explicit same-binary, same-runner, same-manifest A/B with full-play bottoming. Both arms used the current Release `mtg` SHA-256 `ff1e3efd594588b6b5628fdb86acb0db2e278422a2132b81b2b2fec005576077`, `nodekind_representative30_manifest.json` (2×15 nonblind ordinary d5 games), `run_rev_cont_pair_safe.sh` arm 1, broad Ulamog, both Revelation/Fastbond route flags, guarded pre-Sun safe-drop, cached-d1 floor off, and `MTG_NODE_KIND_ATTRIB=1 MTG_ROLLOUT_STATS=1`. Only `MTG_SOLVE_MEMO_CAP=16384` versus `65536` changed. The explicit 16,384 control reproduced the earlier per-game `.wins`/`.units` exactly.

All **30 per-game winning turns, digests, and charged units** were byte-exact between arms. Both jobs stayed at 4,271,501 and 5,058,873 charged units (9,330,374 total). The larger cap changed solve-memo counters from **334,017 hits / 1,506,830 misses / 71 clears** to **338,452 hits / 1,502,395 misses / 12 clears**: 4,435 converted misses, only 0.294% of baseline misses. `enum-memo` stayed at 7,482 hits / 38,572 misses / zero clears. Sequential summed core CPU was **419,441→413,188 ms (-1.49%)**, but external roughly 12-core contention makes that difference noncausal; the 0.4G final heartbeat RSS is not a reliable peak-memory bound. A 262,144 cap has an even larger memory cost in prior source comments and no representative evidence for a gate-sized gain here. The cap remains 16,384; no broad 100-game or 630-game run is justified by this sample. Raw `autonomous_worker/solve_memo_cap{16384,65536}_current30.{out,err}`, per-game files, and `solve_memo_cap30.sh` pin the paired test. No source edit, profile, or marker. Last full same-run admission gate remains **3.733983x**; refs last **12/12** and the seed3003/index1 historical first-win caveat remain; cost exception unanswered.

### Tier-1 transposition-table allocation A/B (2026-11-29, turn 90)

The same representative current-composition nonblind30 run reported **98,147 tier-1 TT store refusals** under the default fixed 8 MB per thread. `src/core/Tier1Ledger.h` exposes `MTG_TIER1_TT_MB` as a per-thread allocation, and the TT store simply declines entries beyond it. I ran an exact same-binary, same-runner, same-manifest A/B at 8 versus 16 MB, with solve-memo cap fixed at 16,384, all current Blood Sun composition flags pinned, full-play bottoming unchanged, and `MTG_NODE_KIND_ATTRIB=1 MTG_ROLLOUT_STATS=1` on both arms. The explicit 8 MB control reproduced the previous 30 `.wins`/`.units` files exactly.

At 16 MB, **all 30 per-game winning turns and digests stayed exact**. Charged work fell **4,271,501→4,205,181** (seed2002) and **5,058,873→5,012,708** (seed3003), total **9,330,374→9,217,889 (-112,485; -1.206%)**. Only four games changed charge: seed2002 indices 2 and 7 saved 38,457 and 27,863; seed3003 indices 3 and 7 saved 42,458 and 3,707. All other 26 were byte-exact in `.units`. The 16 MB arm printed no tier-1 refusal line, meaning its sampled refused-store count was zero; its solve-memo counters shifted as search cost/cache history changed. Sequential summed core CPU was **412,722→406,869 ms (-1.42%)**, but this is not a causal estimate under external contention. The allocation ceiling rises by 8 MB per thread (192 MB at 24 threads); final heartbeat RSS 0.4G is not a measured peak-memory bound.

This is a real deterministic-work component with 30/30 exact quality in the sample, but a 1.206% work saving cannot alone close the last same-run ~19.66% CPU gap, and larger TT residency can change bounded-search choices on other hands. The default stays **8 MB** pending a broader paired first-win/reference screen if a later gate-scale composition justifies one; no 630-game gate or profile launch followed. Raw `autonomous_worker/tier1_tt{8,16}_current30.{out,err}`, per-game files, and `tier1_tt30.sh` pin the test. The last full same-run gate remains **3.733983x**; saved references last **12/12**; historical seed3003/index1 caveat and unanswered cost exception remain; no pass marker.

### Tier-1 TT blind100 and saved-reference quality (2026-11-29, turn 91)

I extended the 8-versus-16 MB tier-1 TT trial to the current-composition full-play **blind100** manifest (two 50-game seed blocks) on the same Release binary, runner arm 1, explicit flags, and unchanged depth-5/budget-20 bottoming. Both arms used solve-memo cap 16,384; only `MTG_TIER1_TT_MB` changed. The explicit 8 MB control reproduced the existing current-composition blind100 **37,279,991** charged-unit total. Both jobs' **100/100 per-game first-winning turns and play digests were byte-exact** under 16 MB, including the job digests.

Charged work fell **19,735,093→19,480,810** (seed2002) and **17,544,898→17,403,254** (seed3003), total **37,279,991→36,884,064 (-395,927; -1.062%)**. Only 13 games changed units: 12 saved work and seed2002/index1 increased by 8,442. Tier-1 TT store refusals fell **1,452,375→258,856**; the 16 MB cap still binds in the wider population. Sequential summed core CPU was **2,902,451→2,863,877 ms (-1.33%)** under external contention and is not a causal speedup. Raw `autonomous_worker/tier1_tt{8,16}_blind100.{out,err}`, per-game files, and `tier1_tt_blind100.sh` pin the result.

I then ran the 16 MB arm through the pooled saved-reference bench with the current nonblind composition flags. **12/12 reference first-winning-turn checks matched**, with 0 shortfalls and 0 faster; raw `tier1_tt16_refs12.{out,err}` and `tier1_tt_refs12.sh`. Together with the nonblind30 30/30 exact screen, the 16 MB allocation is a quality-screened **optional component**, but it is not adopted as the default or used to claim gate progress: nonblind100 is untested, peak memory is not measured, and 1.062% blind charged saving is far below the last full gate's ~19.66% same-denominator CPU gap. No full 630-game same-run admission test or mulligan generation followed. Last verified gate remains **3.733983x Hinata**, failing 3x; the historical seed3003/index1 first-win discrepancy and pending cost-exception decision remain. `VERIFIED_GATE_PASS` remains absent.
