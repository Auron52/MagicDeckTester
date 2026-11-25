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
The 2026-11-25 extension makes that boundary executable. At 30 opponent life,
the 11-mana fixture with one Time Warp cannot win the credited round: Warp
lets Emrakul enter, but only one attack follows. With 14 initial mana and two
Time Warps available, the depth-5/20-ms search does find the X=6 two-attack
win from the first main phase. Both cases passed in the focused Release unit
run (98 assertions across the two red-flag tests). Thus a 30-life red flag
needs enough extra turns and recurring mana as well as a fillable X.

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

### Exact City of Brass payment skip (2026-11-25)

Payment refinement cannot improve a Blood Sun payment when its newly tapped
lands' maximum possible mana exactly equals the payable bill, no mana floats
before or after, and City of Brass accounts for all life spent. Every land
tap is necessary; keeping those same taps cannot recover life or mana. The
guard checks the known land names, rejects land auras, mana untappers, hybrid,
two-brid, Phyrexian and snow costs, and external available pools. Chosen Revelation X
is already included in the bill's generic mana even though its X marker
remains set. The provider gate confines the rule to Blood Sun. It is default
on under `MTG_BLOODSUN_PAY_EXACT_CITY=1`, with
`MTG_LEGACY_BLOODSUN_PAY_EXACT_CITY=1` restoring the full refiner and
`MTG_BLOODSUN_PAY_EXACT_CITY_DIAG=1` recomputing candidates for verification.

Before adoption, the full-refiner diagnostic checked 252,470 eligible
payments across 30 proper blind true two-head games and found zero
improvements. The baseline, diagnostic, and skip arms matched all 30 win
turns, digest `12d708475018163e`, and 13,010,973 charged units. The
same-binary process CPU was 997.1/990.2/986.4 seconds; the direct diagnostic
clock attributed 10.0 seconds to eligible refinements. This is a modest
roughly one-percent row saving, not enough to close the 3× Hinata gate alone.
The blind heavy seed 2018/index 16 retained its T6 win, digest
`9a76e7594bea2a7c`, and 877,918 units while omitting 19,177 fruitless
refinements. Raw data: `build/scratch/bloodsun/pay_exact_city/`.

The final default-on Release build passed all 12 first-winning-turn Blood Sun
references, 4,131/4,131 unit cases, the 243-row smoke regression, and the
389-row full regression. The full per-game audit found zero searched-play
slowdowns or play changes.

### Machinations target prunes after the paired-tutor order (2026-11-25)

Two additional default-off scratch arms tested Machinations transmute targets:
remove Grim Tutor when Grim is already held alongside Machinations, and remove
Grim Tutor when no Grim is held so transmute finds a missing Blood Sun directly.
The latter must check **Blood Sun in hand**, not just Blood Sun on the board.
Without that check, a proper blind 100-game two-head holdout (seed 7200) saved
only 50,830 of 72,245,483 charged units (0.07%) and delayed indices 88 and
94 from turn 6 to turn 7, while improving index 39 from turn 6 to turn 5.
Full traces showed Blood Sun was already in hand in both delayed games: index
88 drew it on turn 2; index 94 held it from the mulligan. In index 94 the arm
even transmuted for a second Blood Sun while delaying the held copy's cast.
These were genuine setup losses, not clairvoyance cases.

The revised arm requires Blood Sun absent from hand. Replays of all three
changed seeds then matched the control's turn-6 win and exact play digest,
with and without a rollout-only guard. In a same-binary proper blind 30-game
two-head screen (seed 6400, depth 5/budget 20, full play-search bottoming),
all win turns and digest matched. The revised no-Grim arm used
12,981,992 versus 13,010,973 units (−0.22%); the broad paired-tutor arm used
12,996,625 units (−0.11%). Neither separate arm was adopted: the measured
branch reduction is too small for the 3× Hinata gate. Raw manifests, traces, and
results are under `build/scratch/bloodsun/mach_target_trial/`; experimental
source remains on the separate `bloodsun-mach-prune` worktree.

The two guarded cases were then combined into one direct-Sun target rule:
while Blood Sun is absent from both board and hand and remains in the library,
Machinations' autonomous transmute offers Blood Sun rather than the extra Grim
Tutor, whether or not Grim is held. If Sun is already held or active, or has
left the library, Grim stays available. Human and unpruned choices are
unchanged. The combined arm matched all 12 saved first-winning-turn references.
In a proper blind 30-game two-head screen it kept all win turns and
the exact play digest, with 13,010,973→12,890,699 units (−0.9%). A disjoint
100-game two-head blind holdout kept all 100 win turns and digest, with
72,245,483→72,436,846 units (+0.3%). A same-binary 100-game ordinary-life
blind pair had two earlier wins, indices 40 T8→T7 and 63 T7→T6, no delayed
wins, and 65,739,234→66,089,192 units (+0.5%). These cost changes are small
and mixed; the rule is a tutor-choice and quality improvement, not gate
headroom. It is adopted under `MTG_BLOODSUN_MACH_DIRECT_SUN` with a legacy-off
switch. Full-search bottoming was used in every pair. Raw runs are under
`build/scratch/bloodsun/mach_target_trial/`.

The committed direct-Sun rule passed the 243-row Release smoke regression:
243 passed, zero failures, and zero searched-play changes or slowdowns in the
per-game audit. `test/check_gt_logs.py --mode smoke` found all 243 accepted
per-game logs consistent. The 389-row full Release regression also passed
with zero searched-play changes or slowdowns. Its strict viewer-protocol sweep
reported 374 reproducible, 577 repaired, and one beaten reference, with no
play drift or enum gap; both require-beat references were beaten. The full
`test/check_gt_logs.py` found all 1,409 accepted per-game logs consistent.
Current direct-Sun and legacy-disabled singleton blind replays of seed
2044/index 42 both won on turn 7 with the same play digest, so this rule did
not cause that seed's difference from an older turn-6 baseline.

### Payment-refinement counter contention check (2026-11-25)

An exact scratch experiment disabled four process-wide payment-refinement
diagnostic atomics unless `MTG_PAY_REFINE_STATS` or `MTG_TURN_CENSUS` was set;
`MTG_LEGACY_PAY_REFINE_COUNTERS=1` restored unconditional counting. A
same-binary, known-respecting blind 30-game two-head pair matched every win,
the play digest, and 13,010,973 deterministic work units. The initial legacy
control overlapped the repository smoke run and used 958.7 process CPU seconds;
the following no-counter arm used 508.8 seconds after smoke ended. A second
legacy control under that same lighter load used **503.4 seconds**. The
apparent saving was host contention, not the counter gate. The scratch change
was removed; no main-branch change or cost-gate claim follows from it. Raw
outputs are under the scratch checkout's
`build/scratch/bloodsun/pay_counter_probe/`.

### Ulamog future targets when the root has no tutor (2026-11-25)

The existing Ulamog opponent-target-only rule kept future target fans complete
whenever the decision root lacked active Blood Sun. Its broad predecessor had
delayed two genuine blind ordinary wins: seed 2044/index 42 changed a turn-4
land choice, and seed 2051/index 49 skipped a turn-5 Fastbond. Both roots held
a tutor. The narrower scratch arm prunes those future self-targets only when
the no-Sun decision root holds no Grim Tutor, Dimir Machinations, or Diabolic
Revelation. The two sentinels retained their control win turns and exact play
digests under the arm. The current direct-Sun main binary and its legacy switch
both win seed 2044 on turn 7; its older turn-6 trace predates these changes.

Same-binary Release screens used known-respecting blind search, depth 5/budget
20, and full play-search bottoming. In 100 ordinary games (50 each at seeds
2002 and 3003), all 100 win turns and per-game digests matched; work fell
57,455,416→55,080,770 units (−4.1%). In 30 true two-head games at seed 6400,
all 30 win turns and digests matched, with 13,010,973→12,776,654 units
(−1.8%). A disjoint 100-game true two-head holdout at seed 6200 had one
earlier win (index 16 T7→T4), no later wins, and two changed same-turn lines;
work fell 67,217,271→65,571,374 units (−2.4%) and mean loss-penalized score
improved 6.40→6.37. The arm also matched all 12 saved first-winning-turn
references. Raw manifests, paired logs, and reference results are under the
scratch checkout's `build/scratch/bloodsun/ulamog_future_no_tutor/`.
With the direct-Sun Machinations scratch flags also enabled, a same-binary
30-game two-head pair kept every win turn and play digest and reduced work
12,890,699→12,654,356 units (−1.8%). This checks the two new tutor and
Ulamog target rules together before the main build.

The main-branch Release binary with direct-Sun Machinations and the scoped
Ulamog rule also matched all 12 first-winning-turn references. In a paired
100-game ordinary blind replay (50 each at seeds 2002 and 3003), every win
turn and per-game play digest matched the legacy control; charged work fell
56,682,751→54,304,066 units (−4.2%). A paired 30-game true two-head blind
replay likewise matched all turns and digests and fell
12,890,699→12,654,356 units (−1.8%). These are same-binary controls with
`MTG_LEGACY_BLOODSUN_ULAMOG_FUTURE_NO_TUTOR=1`; raw results are in the main
checkout's `build/scratch/bloodsun/ulamog_future_no_tutor_main/`.

An older `bloodsun-core-opt` cast-prune sentinel, proper blind seed
6266/index 66, won on T6 there but T7 on current main. Current main kept the
same T7 win and exact play digest with the direct-Sun and future Ulamog
target rules each disabled and both disabled, so neither recent rule caused
that difference. The old line spent Grim Tutor for Blood Sun on T2 and then
drew Dimir Machinations on T3 after the tutor shuffle; current main passed on
T2 and saw Exploration on T3. That older result is draw-order-sensitive and
is not evidence for rejecting the new target rule. Raw four singleton replays
and the current trace are in `ulamog_future_no_tutor_main/seed66_*`; the old
trace is in the core-opt scratch checkout's `ulamog_root_guard_probe/`.

The rule is adopted under `MTG_BLOODSUN_ULAMOG_FUTURE_NO_TUTOR` with a
`MTG_LEGACY_BLOODSUN_ULAMOG_FUTURE_NO_TUTOR=1` control. Human and unpruned
target choices remain complete. The measured 2–4% unit saving alone cannot
close the 3× Hinata gap. The updated Release test binary passed 4,131/4,131
unit cases and 3,667,120/3,667,120 assertions. The pooled Release smoke plus
regression run passed all 243 smoke and 389 regression rows with zero changed
play digests, slower searched games, or faster searched games. Its strict
viewer sweep returned 374 reproducible, 577 repaired, and one beaten reference
with no play drift, board divergence, or enumeration gap; all 675 scenarios
and both suboptimal require-beat checks passed. The last full-settings gate
ratio was 4.94×; this small unit saving cannot establish the 3× admission
bar, so mulligan generation remains stopped.

### Held Fastbond go-off bridge screen (2026-11-25)

A default-off ordering arm let the go-off rank recognize Fastbond already in
hand when a Revelation package supplied a replacement Revelation, two Lotuses,
and Time Warp. A separate switch promoted that missing-role bridge package to
the first wave. Both switches together preserved all 12 saved first-winning-
turn reference wins. In a same-binary proper blind 30-game two-head pair,
all win turns and the play digest matched; work changed
13,010,973→13,010,985 units. The known heavy seed 2018/index 16 also kept its
T6 win, digest, and 877,918 units. This ordering gap exists in the code, but
the measured cases do not gain from filling it. The switches remain scratch-
only under `MTG_BLOODSUN_HELD_FB_BRIDGE_{PRIORITY,RANK}`. Raw output is in
`build/scratch/bloodsun/mach_target_trial/heldfb_*`.

### Revelation priority inside bottoming trials (2026-11-25)

A scratch-only arm enabled current-turn Revelation package priority inside
full-search bottoming trials when the trial decision root already had Blood
Sun. A proper blind, true two-head 30-game pair (seed 6400, depth 5/budget
20) cut deterministic work 12,654,356→12,359,676 units (−2.3%), but delayed
index 6 from T5 to T8; mean loss-penalized score rose 5.9→6.0. Indices 6
and 11 supplied 293,706 of the 294,680 units saved, and only those two play
digests changed. Index 6 is a bottoming regression: with the same seven-card
mulligan hand, control bottomed Ulamog and Golgari Rot Farm, kept Blood
Sun/Revelation/Emrakul/Time Warp/City
of Brass, and won on T5. The priority arm bottomed Revelation and Emrakul,
kept Ulamog and the land, and won on T8. The draw sequence first diverged
after the different setup choices, so the changed keep is the actionable
cause. The trial arm remains off; package ordering during actual played turns
is unchanged. Paired logs and singleton game traces are in the separate
`bloodsun-mach-prune` checkout under
`build/scratch/bloodsun/future_cast_no_tutor/`.

### Speculative Ulamog cast guard (2026-11-25)

A default-off scratch arm omitted Ulamog casts on hypothetical later turns
when the decision root held no Grim Tutor, Dimir Machinations, or Diabolic
Revelation and the opponent remained above 20 life. It preserved all eight
earlier broad-cast-prune blind counterexamples. A proper blind 30-game
two-head pair matched all win turns
and cut work 12,654,356→12,373,764 units (−2.2%).

The wider full-search holdouts found the limit. In 100 ordinary games, every
win turn and digest matched, but work changed 54,303,958→54,304,617 units.
In 100 true two-head games, work fell 64,720,036→63,090,398 units (−2.5%),
with index 16 winning T4→T3 and index 61 delayed T6→T7. A correctly indexed
blind singleton reproduced index 61's T6→T7 result and play digests. Both
arms chose the same mulligan, setup, tutor searches, and draws through T6.
The control then cast Emrakul followed by Ulamog in the extra-turn chain and
won on T6; the arm cast Ulamog first, deferred Emrakul to T7, and won then.
That is a real go-off regression, so the guard is not adopted. Its 629,287
saved units in index 61 account for 39% of the total holdout saving, tying a
large part of the apparent gain to the lost line. Raw paired logs and traces
are under the separate `bloodsun-mach-prune` checkout's
`build/scratch/bloodsun/future_cast_no_tutor/`.
