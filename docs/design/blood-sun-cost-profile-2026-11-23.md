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

The refined default-off arm preserves every Ulamog cast within the decision
root's **credited round**, including its extra turns; it cuts only hypothetical
later credited turns from a root with no tutor. The solver stores the root's
nominal turn separately from its turn sequence to make that distinction.
Seed 6261/index 61 returned to the exact T6 control line while work fell
1,302,430→672,499 units. A new blind 30-game two-head pair matched all win
turns and cut work 12,654,356→12,374,000 units (−2.2%). In a disjoint
100-game true two-head pair, index 16 improved T4→T3, none moved later, and
work fell 64,720,036→63,061,074 units (−2.6%); index 61 kept its exact T6
digest and saved 629,931 units. A 100-game ordinary pair matched every win
turn and play digest, with essentially unchanged work
54,303,958→54,304,617 units. All 12 saved first-winning-turn reference
handoffs matched.

A separate expansion also omitted later-credited-round Ulamog casts when
Blood Sun was already active at the decision root, even if a tutor was held.
The revised no-tutor guard was enabled in both arms. Eight previously known
broad-prune failures and a fresh blind 30-game two-head screen had no delayed
wins. The disjoint 100-game two-head holdout kept all wins or improved them:
index 88 moved T6→T5, and work fell 63,061,074→62,010,584 units (−1.67%
incremental). A 100-game ordinary-life holdout matched every win turn and
play digest exactly, with 54,304,617 units on both arms. Both guards are now
default on in the main branch, each with a legacy switch, pending main-branch
validation. Combined two-head work versus the pre-cast-guard control fell
64,720,036→62,010,584 units (−4.19%). These are search-quality heuristics,
not dominance proofs; the current 4.94× full-settings cost gate remains open.
Raw arms are in the scratch checkout's `future_cast_no_tutor/` directory.
The rebuilt main Release binary also replayed the sensitive seed 6261/index
61 with both guards default on and both disabled by their legacy switches:
both won T6, while deterministic work fell 1,302,430→652,542 units (49.9%).
The full main-branch unit executable passed 4,132 test cases and 3,667,186
assertions. The pooled smoke/regression run completed all 632 batch rows and
reported 389 passed checks, zero failures, and `ALL PASS` (including its
reference and viewer protocol stages).

### Post-guard branch contexts in heavy games (2026-11-25)

The same-binary blind holdouts above give a cost distribution without relying
on host wall time. In 100 true two-head games the combined guard charged
62,010,584 units: median 162,660, 90th percentile 1,575,623, and the ten
heaviest games consumed **46.4%** of the total. In 100 ordinary-life games it
charged 54,304,617 units: median 257,740, 90th percentile 1,521,866, and
the ten heaviest consumed **36.5%**. Thus the tail, especially in two-head,
matters more than a modest saving spread across easy games.

Four of those heaviest games were replayed with a clean per-decision census
and node-kind attribution. Each replay exactly matched its holdout's work
units and win turn; instrumentation wall time is not used below. A card's
hand-context percentage is the share of that game's decision units whose
*root hand* contains it. It is an association, not the card's marginal cost:

Across their 1,027 uncontended decision rows, the slowest 10 decisions
(1%) spent 33.0% of all units; the slowest 102 (10%) spent 64.5%. The
median decision cost 3,345 units and the maximum 452,579. Within that
slowest decile, candidate scoring, rollout steps, and greedy fallback made
up 43.6%, 25.6%, and 21.3% of units respectively. Package emission itself
is only 0.2% of *charged* units across these games, though it still creates
CPU work and descendants. A useful prune must stop expensive continuations,
not just make the package enumerator cheaper.

| Shape / seed / index | Outcome, units | Expensive visible hand contexts | Charged-unit mix |
| --- | ---: | --- | --- |
| Two-head 6275/75 | Unwon, 4,288,849 | Grim Tutor 72.5%; Lotus Vale 63.3%; Scorched Ruins 54.1%; Revelation 35.4%; Fastbond 34.6%. Three roots alone cost 1.34m units, two at the ~450k decision cap. | Candidate scoring 42.7%, rollout 21.1%, greedy fallback 17.7%, breakpoint waves 9.1%. |
| Two-head 6287/87 | T5, 3,921,087 | Revelation 98.5%; Scorched Ruins 96.8%; Grim Tutor 62.4%; Burgeoning 46.7%; Emrakul 30.5%. Four early roots hit the ~450k cap before Blood Sun is active. | Candidate scoring 30.3%, rollout 29.4%, greedy fallback 26.5%, breakpoint waves 8.4%. |
| Ordinary 2044/42 | T7, 2,520,615 | Lotus Field 94.5%; Lotus Vale 85.0%; Revelation 66.7%; Grim Tutor 59.1%; Machinations 46.9%. A T5 root with Revelation, Grim, and three Lotuses cost 451k units. | Candidate scoring 37.7%, rollout 18.1%, greedy fallback 11.8%, breakpoint/group waves 22.0%. |
| Ordinary 3042/39 | Unwon, 2,374,640 | Time Warp 68.8%; Scorched Ruins 63.4%; Lotus Vale 37.5%; Burgeoning 29.8%. Revelation was in only 0.1% of root-hand cost. | Rollout 25.0%, greedy fallback 20.9%, candidate scoring 16.6%, breakpoint/group waves 24.1%. |

The first three contexts suggest a situational Revelation/tutor package prune
that asks which role is missing and whether enough mana or land drops remain
to use the fetched cards. The fourth is a counterexample to focusing only on
tutors: it spends most of its work on land-drop and Time Warp continuations
with no Revelation in the visible root hand. The four censuses still visited
1.05m–2.34m enumerated plans and 4.8m–6.0m payment calls each. Even the
no-Revelation root-hand game entered 283,459 speculative Revelation
nodes and emitted 1.12m Revelation packages inside its continuations; a
root-hand card filter alone therefore would miss its package cost. The T5
two-head game entered 746,186 speculative Ulamog nodes despite no Ulamog in
its expensive root hands. These node counts are branch exposure, not savings
estimates.

The visible root boards sharpen the next target. The slowest ten decisions all
held a Lotus or Scorched Ruins, seven held Revelation, seven held Grim Tutor,
and **none had Blood Sun active**. Across the slowest decile, only 2.2% of
charged units came from a board with active Blood Sun; 59.2% had Revelation in
hand, 61.4% had Grim Tutor, 88.2% had a large land, and 53.8% had active
Exploration or Fastbond. These categories overlap and describe four chosen
heavy games, not a population-wide causal attribution. The biggest current
opportunity is therefore the pre-Sun setup search where a big land and tutor
or Revelation coexist. The no-Revelation game also argues for measuring
land/Time Warp continuations separately before cutting them.

The large-land *hand* association does not mean a sacrifice-target fan. The
existing B4 land-menu rule excludes Scorched Ruins entirely before Blood Sun;
after Sun, its sacrifice replacement is suppressed. It admits Lotus Vale or
Field before Sun only when a held Sun needs the Lotus to become castable, and
B13 already reduces a legal Lotus sacrifice menu to one ranked pair in
autonomous play (retain Karoos, then red/green/two black sources, then tapped
victims). The early costly boards listed above mostly hold the large land
without offering that land as a play. The next census should isolate actual
Lotus-play and sacrifice-menu calls before assigning any of their cost to
these top-level correlations.

The user proposed a tighter pre-Sun Lotus land-menu rule on 2026-11-25:
never trade an existing Lotus, never sacrifice a pair producing over three
mana (including two bouncelands), and trade exactly three only if the Lotus
unlocks needed colour access. Golgari Rot Farm plus Blooming Marsh is the
equal-output red-unlock example; Blooming Marsh plus Rakdos Carnarium already
has red and should be cut. The user also identified a black-access case:
Copperline Gorge plus Golgari Rot Farm has only one black source, so a Lotus
can pay Grim Tutor or Dimir Machinations' `{1}{B}{B}` transmute to find Blood
Sun, then pay `{2}{R}` on a later turn. Existing B4 excludes this route because
it requires Blood Sun **in hand** before offering an early Lotus. The scratch
trial extends B4 only when a held tutor can find a Sun in the library and no
non-sacrificing land in hand supplies the same route at the same tempo. Lotus
Vale can enable the tutor immediately; Lotus Field must wait a turn. The
mana-three filter and this route are behind the default-off
`MTG_BLOODSUN_LOTUS_SAC_MANA3` trial, with targeted examples and quality/cost
screens pending before main-branch adoption. The scratch 30-game blind two-head
pair (seed 6400) found no delayed wins: index 10 changed from unwon by T8 to
T6 and index 27 from T6 to T5. Work rose 12,245,259→12,308,722 units
(+0.52%), so this is a quality result, not a broad cost saving. A correctly
indexed direct trace of index 10 reproduced the result: on T5 the control
played Blooming Marsh and never won by T8, while the arm cast the already
held Blood Sun and chained into a T6 win. That gain is visible setup play,
not a demonstrated tutor-route trigger. The held-Lotus/tutor/Revelation heavy
seed 6275/index 75 remained unwon in both arms but fell
4,288,849→3,317,578 units (−22.6%). A two-game smoke pair matched both
win turns and digests (164,462→164,464 units). The main checkout built with
the trial default off; all four focused Lotus test cases passed with the
switch both off and on (112/112 and 124/124 assertions). With the trial on,
all 12 saved reference handoffs starting at the **first main phase of each
recorded winning turn** matched the recorded win turn. The full unit
executable with the trial enabled passed 4,136 cases and 3,667,310
assertions, zero failures. A disjoint 100-game blind two-head holdout (seed
6500) **failed the quality screen**: three games won earlier, eight won
later (two of those changed from T7 to unwon by T8), and charged work rose
76,112,443→76,815,488 units (+0.92%). The trial remains default off. Its
two changes, the sacrifice-cost cutoff and the newly admitted tutor route,
need separate A/B arms and delayed-game traces before refinement. For example,
index 13 reproduced control T4 versus trial T5: the trial played a pre-Sun
Lotus Field on T2 to obtain the tutor/Sun colour route, while the control
kept its lands and drew a Rakdos Carnarium on T3. That red source was not in
the visible T2 hand, so this particular later result depends on the hidden
draw and is a clairvoyance candidate, not grounds to remove the tutor route.
Index 45 is a distinct, genuine quality concern: both arms kept the same
five-card mulligan attempt, but the full play-search bottomer selected
different cards. The control bottomed two Grim Tutors, retained Blood Sun
and Revelation, and won T4. The trial bottomed Blood Sun and Revelation,
retained two Grim Tutors, and won T6. This is a search-cost/continuation
effect on the **full-settings bottom decision**, not a reason to lower the
bottomer's search budget. The independent A/B arms must identify which
Lotus rule induces that preference and then correct it.
Forcing the control's bottom choice under the **trial** binary restored
index 45 to T4 (34,402 play units); forcing the trial's bottom choice stayed
T6 (53,502 play units). Thus this delay is entirely the pre-game choice,
not a lost in-game line once the good five-card hand is fixed.
Index 34 also begins with the same kept mulligan attempt but changes the
one-card bottom: control bottoms Copperline Gorge, keeps Exploration, and
wins T5; trial bottoms Exploration, keeps Copperline Gorge, and wins T7.
Index 90 repeats that pattern with another one-card mulligan: control
bottoms Copperline Gorge, keeps Exploration, and wins T7; trial bottoms
Exploration, keeps Copperline Gorge, and is unwon by T8.
Index 95 adds a related bottoming loss: control bottoms Scorched Ruins,
keeps Burgeoning, and wins T5; trial bottoms Burgeoning, keeps Scorched
Ruins, and wins T7. Five of the eight later two-head games traced so far
therefore split during bottoming rather than at an in-game Lotus play.
The combined trial appears to overvalue keeping a large land
relative to land-drop enablers in several pre-game rollouts.
Index 17 kept its opening seven in both arms. On T5 the control cast the
already-held Grim Tutor first, found Blood Sun, played Fastbond and Lotus
Vale, then cast Blood Sun, winning T6. The trial instead offered Lotus Vale
*before* the tutor, chose a Revelation line, and won T7. The early Lotus
tutor-route gate currently asks whether both tutor and Sun are payable from
the existing board on successive turns; this admits Vale whenever the
tutor is payable now but red for Sun is missing. A promising refinement is
to offer the early Lotus only when the tutor itself cannot be paid from the
current lands. If the tutor can be paid, it can be cast first, preserving the
lands before a subsequent Lotus play; Field can still be played after the
tutor with tapped sacrifice victims, while Vale can wait until the next turn
without delaying that turn's Sun. This needs held-out quality testing.
The scratch source now encodes this guard for the next rebuild; the running
split-arm binary and its recorded checksums still contain the unrefined
route, so its A/B evidence remains comparable.
The bottom-trial diagnostic explains the preference: for the legal subset
that bottoms Revelation plus Blood Sun, the control's full bottoming rollout
found no win by T4, while the combined trial's rollout reported T4. Yet the
same trial arm, with those exact bottoms forced into real blind play, won
T6. The new search branch therefore appears to make that bottoming rollout
optimistic about a future line that blind play cannot realize; identifying
the specific hidden dependency remains part of the route-isolation check.
Index 2 is another mulligan failure: both arms kept attempt 1, but the
control bottomed Scorched Ruins, kept Rakdos Carnarium, and won T7; the
trial bottomed Rakdos Carnarium, kept Scorched Ruins, and was unwon by T8.
This confirms that the combined trial can change which land the full
bottomer values, before any in-game Lotus play occurs.
Forcing the control bottom under the trial binary restored T7 (155,058 play
units); forcing the trial bottom stayed unwon (133,473 play units). As with
index 45, the harmful change is localized to bottom selection.
The ordinary-life 100-game holdout (seed 7500) finished with seven earlier
wins, five later wins, and mean loss-penalized win turn 6.72→6.68; charged
work fell 43,477,725→43,080,599 units (−0.91%). One later game went from
T7 to unwon by T8. This is a mixed result across the two populations, not
acceptance evidence for the combined trial. The default remains off pending
the split-arm and delayed-game diagnosis.
The strict-only two-head arm is still running, but its completed replays of
delayed indices 2, 34, and 45 restored the control win turns T7, T5, and
T4 respectively. That provisional isolation points to the newly admitted
tutor route, rather than the sacrifice-cost cutoff, as the cause of those
three bottoming changes.
The independent route-only targeted batch reproduced the combined trial's
seed 2 loss (unwon by T8) and seed 34 delay (T7), while the strict-only
arm retained their control turns T7 and T5. This makes the route, not the
mana-three cutoff, the demonstrated cause of those two regressions.
The completed route-only 100-game screen charged 77,777,458 units versus
76,112,443 control (+2.19%). It moved indices 11 and 50 earlier, but delayed
indices 2 (T7→unwon), 13 (T4→T6), 17 (T6→T7), 34 (T5→T7), 45 (T4→T6), and
59 (T5→T6). The loss-penalized mean score rose 6.39→6.45. The route adds
search work and remains default off. Its narrower next candidate refuses
the pre-Sun Lotus *before* a currently payable tutor, preserving the option
to cast the tutor first and then use the held-Sun Lotus gate.
In a direct route-only trace of index 59, the control kept its Lotus Field
in hand, used Grim Tutor for Time Warp on T3, and then drew Blood Sun at the
start of T4. The route arm played Field on T2 and used Grim for Revelation
on T3; both drew and cast Blood Sun on T4, but the route won T6 instead of
T5. The control's earlier line required the unseen T4 Sun draw after it had
spent Grim on Warp despite still lacking Sun, so its T5 advantage is a
clairvoyance candidate. The T2 Field branch itself is visible and deserves
further pruning if it has no near-term use.
The first narrower route build passed all 12 first-winning-turn reference
handoffs but failed the focused blind seed-17 screen badly: the arm passed
on T1 and remained unwon by T8, whereas the control won T6 and the broad
route won T7. The guard had also applied to hypothetical future turns in
the T1 search. Its next revision applies the payable-tutor check only in
the decision's current turn; this is still an experiment, not a default.
That current-turn check passed all 12 winning-turn reference handoffs and
restored focused seed 17 to the control's T6 and seed 13 to T4. It did not
restore the bottoming losses: focused seeds 2, 34, and 45 stayed unwon,
T7, and T6, respectively. Seed 59 remained T6 on the draw-sensitive line.
The next isolated candidate also limits the newly admitted tutor-Lotus
route to the current decision turn. A later real turn gets a fresh search
root, while speculative future setup searches no longer value that extra
branch before the player can use it.
That route-only current-turn arm passed all 12 saved winning-turn handoffs.
The eight-game focused blind batch restored seed 34 to T5 and retained seed
17 at T6 and seed 13 at T4. It still bottomed badly in seed 2 (T7→unwon by
T8) and seed 45 (T4→T6). Seed 59 stayed T6 versus the control's draw-sensitive
T5. Limiting speculative search branches was helpful but did not eliminate
the route's effect inside later turns of the full bottoming rollout, where
each turn opens a new search root. The route remains off by default; a full
100-game adoption screen would be premature while these known bottoming
losses persist.
The same route-only batch reproduced seed 45's T6, but seed 90 remained
T7 (its control turn) whereas the combined arm was unwon by T8. Seed 90
therefore needs an interaction diagnosis, not a single-lever attribution.
The strict-only arm also delayed index 42 from T5 to T6, so the sacrifice
cutoff is not fully lossless. A three-way direct trace (control, combined,
strict-only) kept the same mulligan and split on T1: the control played
Blooming Marsh and Fastbond, then held its remaining lands; strict-only
immediately played its other Blooming Marsh and Golgari Rot Farm and bounced
the first Marsh. The control found a red source on T3 and cast Blood Sun on
T4, winning T5. Strict-only could not cast Sun until T5 and won T6. This is
an upstream land-sequencing change induced by the later Lotus prune, not a
direct pruned Lotus play on T1.
The completed strict-only 100-game screen saved only 0.30% of charged units
(76,112,443→75,887,367). It won index 86 earlier (T7→T5), but delayed
index 42 (T5→T6), index 90 (T7→unwon by T8), and index 95 (T5→T7). Direct
strict-only traces of 90 and 95 reproduce the combined arm's bad bottom
choices: 90 bottoms Exploration instead of Copperline Gorge, while 95
bottoms Burgeoning instead of Scorched Ruins. Neither loss begins with an
in-game Lotus play. Route-only restored index 90 to T7; indices 2, 34, and
45 are attributable to the route alone. Both levers therefore disturb
different pre-game and setup decisions. No part of the combined trial is
ready to enable by default.
The full-settings bottom-trial trace for index 90 shows how the cutoff
flips the choice. The control predicts a T8 win when bottoming Copperline
Gorge and no win by T7 for the other non-duplicate bottoms. Strict-only
predicts no win by T8 for Copperline Gorge but a T8 win when bottoming
Exploration. In blind actual play, forcing Copperline Gorge under the
strict-only binary restores the control's T7 win. For index 95, forcing
its control bottom (Scorched Ruins card 56) under strict-only restores T5.
Thus these two delays come from the full-search bottomer's evaluation of
the candidate hands; the good hands still have their winning lines when
played. The cutoff changed future search inside those evaluations, rather
than removing a Lotus play needed by the final good hand.

An independent default-off trial now targets a different land branch:
`MTG_BLOODSUN_SUN_LOTUS_OVER_SMALL=1` removes a simple one-mana land play or
Burgeoning put when Blood Sun is active and a playable Lotus Vale/Field is
already in hand. The Lotus enters untapped without its sacrifice under Sun
and can make the same single colour plus two generic mana. Graven Cairns'
filter ability, the two-mana Karoos, and four-mana Scorched Ruins remain
available. This is a candidate dominance rule for this deck, not an adopted
optimization; it needs blind quality and deterministic-work screens.
The first same-binary, known-respecting blind 30-game true two-head screen
(seed 7600, depth 5/budget 20, full play-search bottoming) changed work from
19,728,581 to 18,244,727 charged units (−7.52%). The loss-penalized mean
score remained 6.80, but index 15 delayed T5→T6 while index 26 improved from
unwon by T8 to T8. Seven play digests changed. All 12 saved first-winning-turn
handoffs still matched. The index-15 direct trace kept the same opening hand;
the first divergence was on T2, before Sun was active: control held Grim
Tutor, then won T5, while the trial cast Grim on T2 and won T6. Thus the
active-Sun land rule in a speculative later turn affected an earlier setup
decision. A revised arm limits the rule to the decision's current turn and
was screened before adoption. It restored index 15's T5 but gave up index
26's T8 gain. Across the same-binary 30-game pair, work fell only
19,728,581→19,485,459 units (−1.23%), and index 8 delayed T7→T8; the
loss-penalized mean worsened 6.8000→6.8333. All 12 reference handoffs still
passed. The index-8 direct replay found the first divergence in bottoming:
both arms reached the same four-card keep, but the control bottomed Blooming
Marsh and kept Lotus Vale, then won T7, while the current-turn prune bottomed
Vale and kept Marsh, then won T8. The full-settings bottom-trial trace maps
the control bottom mask to id 12 and the trial's to id 68. Under the trial
binary, the former predicts a T7 win, while the latter predicts a T6 win;
the actual blind game after the latter wins T8. This is a concrete mismatch
between the trial rollout and kept-game play; its source (future draws or
search choices) is still being checked. Neither version is ready to adopt. Raw
data and traces are in the scratch checkout's `future_cast_no_tutor/lotus_dom_*`
files.

The original concern that the affordability probe examines a sacrifice pair
*before* B13 ranks the menu was mistaken. `LotusSacrificePicksImpl` invokes
the provider's B13 restriction before returning to the probe, so its first
pair is the selected pair. A targeted mixed-land test is still useful to
guard that ranking. If no pair survives the mana-three filter, B13 currently
falls back to its initial pair, but `LandPlayOffered` rejects that same
costly pair before autonomous play; the fallback should still be made
explicit when the trial is revised.

The node-kind probe across those four exact replays attributed 12.8% of units
to root-window nodes, 24.1% to leaf rollouts, and 63.1% to deeper speculative
nodes. By enclosing node kind, ordinary cast/land/pass nodes held 32.2% of
units, extra-turn casts 20.0%, breakpoint continuation variants 19.8%,
Revelation package casts 12.8%, and single-target tutor casts 11.2%. The
extra-turn category had only 146,272 visits yet averaged 17.9 charged units
per visit, versus 1.9 for a Revelation package cast. Those are inclusive
attributions, not independent savings estimates: cutting a package or tutor
branch would also remove its downstream ordinary and extra-turn work. They
confirm that the branch explosion mainly arises after entering speculative
continuations, so the next package rule should be screened by its effect on
*total* decision units and first-winning-turn quality.

A hard Revelation first-wave cut previously delayed real blind wins, so the next
candidate must preserve the early complete-package and current-round paths
while trimming only demonstrated redundant setup branches. Raw censuses are
in the scratch checkout's `future_cast_no_tutor/fresh_census/`.

### Fastbond-active Revelation X reservations (2026-11-25)

A default-off `MTG_BLOODSUN_X_NO_GREEN_RESERVE_WITH_FASTBOND` trial stops
admitting X values solely because they leave one or two mana for another
land-drop enabler after Fastbond is already on the battlefield. Max X, the
Sun, Time Warp, Emrakul, and X=5/6 allowances remain. The same-binary proper
blind 30-game true two-head screen (seed 7600, d5/b20, full bottoming) used
19,728,581→19,347,687 charged units (−1.93%). Index 26 improved from unwon
by T8 to T8; no game delayed. Eight play digests changed. The control binary
reproduced the earlier baseline's exact digest and unit count despite a
longer contested elapsed time. All 12 saved first-winning-turn reference
replays match. A fresh 100-game blind two-head holdout (seed 7700) used
57,471,868→56,386,537 units (−1.89%) and improved the mean 6.24→6.15.
It also delayed index 43/seed 7743 from T5 to T7, so the broad rule remains
off. The first divergence was on T3: control transmuted Dimir Machinations
for Blood Sun, while the trial cast Grim Tutor, reached Sun later, and won
two turns later. This occurred before an actual Revelation cast; the changed
future X options altered the tutor's setup valuation. A guarded revision
keeps those options in hypothetical later turns when a tutor was held at the
decision root. A focused blind replay restored seed 7743 to T5, and all 12
saved first-winning-turn handoffs still match. A same-binary 100-game blind
screen (seed 7700) completed: no win delayed, seed 7747/index 47 improved
T6→T5, and five play digests changed. Charged work fell only
57,471,868→57,369,308 units (−0.18%), with mean 6.24→6.23. The guard
restored quality but removed nearly all of the broad rule's cost saving,
so this is not a useful gate optimization and remains default off.
A narrower default-off scratch guard records whether Dimir Machinations was
in the decision-root hand and preserves the future X reservations only in
that case. Seed 7743's visible regression was Machinations → Sun being
replaced by Grim Tutor; the all-tutor guard also exempted roots with only
Grim Tutor or Revelation and gave up most of the saving. The narrower arm
needs a focused seed-7743 replay, saved winning-turn handoffs, and a fresh
blind screen before any cost claim. The Release binary restored seed 7743
to T5, kept seed 7747's T5, and passed all 12 saved first-winning-turn
handoffs. A fresh same-binary 30-game blind screen (seed 9400) is queued.
That archived blind30 screen did finish: seed 9418/index 18 changed T8 to
unwon by T8, and seed 9423/index 23 changed T4 to T5; seed 9417/index 17
improved from unwon to T7. The Machinations-only guard is therefore also
unsafe for quality and cannot be adopted as the X-reservation prune. The
recorded per-game files are `x_no_green_mach_guard_blind30_{control,prune}_logs/`.
The pending ordinary holdout was stopped after this known
quality regression to free the machine for other screens. Raw files and
traces are under the scratch checkout's `future_cast_no_tutor/x_no_green_fb_*`
paths.

### Exploration cast with Fastbond active (2026-11-25)

A default-off trial suppresses Exploration casts when Fastbond is already
active. Exploration adds no land plays in that state, but the changed search
can still alter earlier setup and bottoming choices. All 12 saved first-turn
reference handoffs matched. In a fresh same-binary 30-game blind two-head
screen (seed 7900), the prune increased charged work 19,222,260→19,818,048
(+3.10%) and delayed seed 7918/index 18 from T6 to T7. The loss-penalized
mean worsened 6.5000→6.5333. A direct seed-7918 trace kept the same opening
seven and drew the same cards through T4. Control cast Exploration after
Fastbond on T2; the trial omitted it, then chose fewer T3 land plays despite
Fastbond still allowing unlimited drops. Control paid for its held Blood Sun
on T4 and won T6; the trial cast another Grim Tutor on T4, Blood Sun on T5,
and won T7. The tutor targets were identical, and the delay came from changed
land sequencing, not hidden draw order. The prune remains off; because it
also raised work, further refinement is lower priority than the package and
tutor candidates.

### Grim Tutor targets before Blood Sun (2026-11-25)

The first default-off trial removes Grim Tutor → Scorched Ruins when Blood Sun
is neither active nor held. Autonomous land play already refuses pre-Sun
Scorched Ruins, so this target is only useful after a later Sun draw or tutor.
A separate broader trial removes Lotus Vale and Lotus Field in that same
state; the current pre-Sun land rule also refuses those lands without Sun in
hand. The broader binary passed all 12 saved first-winning-turn handoffs.
The narrow rule's fresh same-binary blind two-head 30-game pair (seed 8000,
full play-search bottomer) preserved all 30 win turns while work fell
25,343,805→23,478,660 charged units (−7.36%). Only two play digests changed.
The heavy seed 8027/index 27 stayed T8 and fell 8,305,295→7,643,468 units;
seed 8026/index 26 saved another 934,049 units. The fresh 100-game holdout
(seed 8400) completed: control/prune used 84,318,421/85,006,892 units
(+0.82%), while the loss-penalized mean improved 6.82→6.76. Five games
won earlier, but seed 8419/index 19 delayed T7→T8. Thirteen play digests
changed. The 30-game cost saving did not generalize; the unguarded rule
does not pass the quality or cost gate. The direct blind trace kept the same
opening seven and draws through T6. On T5,
control used Grim Tutor for Scorched Ruins, then on T6 used an opening-hand
Revelation for Blood Sun and Fastbond and won T7. The prune forced Grim to
fetch Lotus Vale, delayed Revelation to T7, and won T8. This is a visible
two-tutor setup, not clairvoyance. A guarded revision preserves Grim →
Scorched when Revelation is held and Blood Sun remains in the library. Its
focused blind replay restored seed 8419 to T7 with the same Grim → Scorched
and Revelation → Sun/Fastbond route, and all 12 saved winning-turn handoffs
match. Its fresh 30-game blind pair (seed 8700) matched all win turns,
changed three play digests, and fell 22,003,829→21,482,185 units (−2.37%).
Seeds 8729 and 8714 supplied most of the saved units, so a disjoint
100-game holdout is needed before adoption. The broader
version's blind 30-game pair (seed 8200) did not pass: seed 8213/index 13
improved T8→T6, but seed 8225/index 25
slipped T7→unwon by T8. Total work rose 28,154,884→28,225,913 units
(+0.25%), and the mean stayed 6.4333. A direct seed-8225 trace found
the first divergence in full-search bottoming: both arms reached the same
seven-card draw at a five-card mulligan, but control bottomed Lotus Field and
retained Grim Tutor, whereas the broad prune bottomed Grim and retained the
Field. The control then drew Blood Sun on T3, used the retained Grim for Scorched Ruins on T4,
and won T7; the trial cast Sun on T4 and stayed unwon by T8. The control's
advantage depends on that hidden T3 Sun draw, so this is a clairvoyance
candidate, not evidence of an indispensable Grim → Lotus target. Still, the
broader cut also increased total work, so it has no cost case for adoption.
The broad rule remains off;
the Scorched-only rule has the better cost and quality evidence so far.

The guarded Scorched-only rule's disjoint 100-game two-head holdout (seed
8800) failed both checks: work rose 57,293,688→57,808,141 charged units
(+0.90%), and the loss-penalized mean worsened 6.40→6.44. Seed 8812/index
12 moved T6→T8 and seed 8828/index 28 moved T7→unwon by T8; all other win
turns matched. A direct same-seed blind seed-8828
trace reproduced that result from the same opening seven. The first
divergence was on T1: control played Rakdos Carnarium after Copperline Gorge
and Exploration, while the prune played Golgari Rot Farm. The control then
drew Blood Sun on T2, used its visible black mana to cast Grim Tutor for
Scorched Ruins, and won T7; the prune cast Sun T2 but did not get Emrakul
onto the battlefield until T8. The T2 Sun draw is hidden at the T1 choice,
but Rakdos also gives the already-held Grim Tutor a second black source,
which is visible setup value. A second guard now preserves hypothetical
future Grim target branches when the decision root holds a tutor. It needs a
focused replay before another blind screen can be justified. The rule is
still default off; the 30-game saving did not generalize to the holdout.
The direct seed-8812 replay found a different failure mode: both arms kept
the same five-card mulligan attempt, but control bottomed Lotus Vale and
one Grim Tutor, retaining Scorched Ruins, whereas the prune bottomed Vale
and Scorched Ruins, retaining two Grim Tutors. The hands then made the same
plays through T2; control used Grim for Blood Sun on T3, assembled the
Scorched mana and won T6. The prune's first differing play was T3 and it
won T8. This is another full-search bottoming valuation change caused by
the tutor prune, not a direct need to search Scorched before Sun in the
played game.
The second tutor-root guard's focused blind replay restored seed 8828 to
T7 and kept seed 8419 at T7, but seed 8812 still won T8 instead of T6.
This guard addresses the T1 land-sequencing failure but not the five-card
bottoming valuation. The guarded Grim target prune stays off; the broader
missing-Sun Revelation package trial is a better next branch-cost candidate.

### Pre-Sun Revelation packages with large lands (2026-11-25)

A new default-off trial rejects a Revelation package that fetches a large
land without fetching Blood Sun when Sun is neither active nor held, no Grim
Tutor or Dimir Machinations is held, and Sun remains among the package
classes in the library. The autonomous pre-Sun land rule currently refuses
those large lands until Sun is held, so such a package depends on a later
Sun draw or tutor. The trial preserves the user's tutor-chain exception and
packages that actually fetch Sun. All 12 saved first-winning-turn reference
handoffs match. A fresh same-binary blind two-head 30-game screen (seed 8300)
preserved all win turns and changed only one play digest, but saved only
22,116,699→21,965,662 charged units (−0.68%). Reported process CPU work
rose 1,483,689→1,593,442 core-ms, so this form has no gate case. A broader
X≥2 variant will test requiring Sun in a package even when another tutor is
held, since those packages can fetch Sun and a large land together. The
initial rule remains default off.

The second default-off variant preserves a held tutor route only for X=1.
At X≥2 it requires a package containing a large land to include Sun when
Sun is missing and remains in the library, even if Grim or Machinations is
held. That implements the priority of retrieving Sun in the same package
when there is room for both cards. Its optimized binary and focused test
object built, and all 12 saved first-winning-turn handoffs match. A separate
same-binary blind 30-game screen (seed 8600) charged 18,055,406→17,085,669
units (−5.37%) at the same loss-penalized mean 6.5667. Seed 8603 moved
T8→T7, but seed 8613 moved T5→T6. The direct blind
seed-8613 trace kept the same opening hand and draws through T4. Its first
divergence was on T3, before a Revelation cast: control used Grim Tutor for
Blood Sun and won T5; the prune fetched Fastbond first, cast Sun a turn
later, and won T6. This is a visible tutor-setup regression. A guard for
hypothetical future package choices from a tutor root is the next candidate;
the saving warrants a focused seed-8613 replay and a new blind screen before
adoption. The unguarded X≥2 rule remains default off.

The revised default-off X≥2 arm preserves future package choices when the
decision root holds a tutor. Its focused blind replay restored seed 8613 to
T5, including the control's Grim Tutor → Blood Sun on T3. All 12 saved
first-winning-turn handoffs matched with the references' original draw order
and the normal default-off Lotus tutor-route setting; the unchanged control
also matched all 12. A disjoint same-binary 30-game blind screen (seed 9000)
completed: seed 9023/index 23 improved from unwon by T8 to T7, no game
delayed, and charged work fell 17,887,868→17,711,092 units (−0.99%).
Three play digests changed. The tutor-root guard restored quality but
reduced the unguarded 5.37% saving; a larger holdout is needed to assess
the remaining cost benefit. A disjoint same-binary 100-game blind holdout
(seed 9600) has found a quality regression while its prune arm is still
running: seed 9666/index 66 moved T7→T8. A direct blind trace kept the same
opening seven, draws, and plays through T5. On T6, control transmuted the
newly drawn Dimir Machinations for Blood Sun and cast Sun immediately,
winning T7; the prune spent seven mana on Revelation X=2 for Sun and
Scorched Ruins, could not cast Sun that turn, and won T8. This is a visible
resource and tutor-flexibility choice, not a hidden-draw setup. A narrow
follow-up would refuse the Sun-plus-big-land Revelation X=2 package when
held Machinations can fetch and cast Sun now but Revelation cannot cast Sun
afterward. The completed 100-game pair charged 74,709,507→74,948,689
units (+0.32%); seed 9695/index 95 improved from unwon by T8 to T8,
balancing the seed-9666 delay in the mean (6.46 in both arms). Only three
play digests changed. This guarded X≥2 rule has no gate case and remains
default off; the Machinations affordability pattern can still be checked
as an independent quality prune.
A standalone same-binary focused replay of seed 9666 with the current
baseline Revelation switches found no difference: both arms won T7 with
the same search counters. The seed-9666 delay required the separate
missing-Sun X2 package trial, which remains off and has no gate saving.
The Machinations affordability cut therefore has no demonstrated current
branch-cost benefit and remains default off.
Historical reference prefixes cannot be checked
with fresh-draw
salting, which changes their recorded draws; the batch screens use salting.

A separate default-off `MTG_BLOODSUN_REV_REQUIRE_SUN_ROLE_X3` trial applies
the missing-role priority more broadly. With no active or held Sun and one
available in the library, an X≥3 Revelation setup package must include Sun;
a package containing Time Warp or Emrakul remains available as a possible
extra-turn route without Sun. X=1/2, all packages once Sun is accessible,
and speculative future packages under a tutor-held decision root remain
available. This targets the large pre-Sun package fan beyond packages
containing a large land. It needs saved-win and disjoint blind checks before
any adoption. The Release binary passed all 12 saved first-winning-turn
handoffs with their original draws and the normal default-off Lotus route.
A same-binary 30-game blind screen (seed 9300) completed with all win turns
and play digests unchanged;
charged work fell only 26,923,695→26,895,737 units (−0.10%). This guarded
form has negligible gate leverage and remains default off. Most expensive
pre-Sun decisions hold Revelation at the root; the all-tutor future-state
guard exempts those branches along with Grim and Machinations roots. A
narrower guard for only the single-card tutor roots is the next hypothesis.
That guard preserves seed 8613 at T5 and seed 9023 at T7. An initial
saved-reference replay was invalid: the script removed the blind-draw
flags but accidentally left the fresh batch's 30-life, two-head environment
set. For example seed 11 reached the search handoff at 29 life without
Blood Sun, while the correct reference handoff was at 17 life with Sun.
The switch-on and switch-off arms of the same binary failed identically
under the wrong environment. The reference audit was rerun with all four
batch-only variables removed. The corrected single-card-tutor guard and
a variant that additionally
protects every tutor root within its credited extra-turn round each pass
all 12 saved first-winning-turn handoffs. Both preserve the focused seed
8613 T5 and seed 9023 T7. The single-card guard's fresh paired blind
screen is queued before the credited-round variant's screen.
The completed same-binary blind 30-game single-card-tutor screen (seed
9000) improved seed 9023/index 23 from unwon by T8 to T7, delayed none,
and reduced work 17,887,868→17,478,415 charged units (−2.29%). Four play
digests changed. This is more saving than the all-tutor guard's 0.99% on
the same seed set, but the prior 100-game holdout found a T7→T8 delay
under the all-tutor guard, so the narrower form needs a larger blind
quality check. The credited-round variant's 30-game screen is running.
The single-card guard combined with the focused Machinations affordability
rule also passed all 12 saved first-winning-turn handoffs under the correct
historical settings. Its disjoint 100-game blind two-head holdout (seed
9600) is queued after the 30-game screens; this tests whether the seed-9666
repair keeps the narrower guard's cost saving without delaying other wins.
The credited-round variant's same-binary 30-game screen matched the simpler
single-card guard exactly: the same seed-9023 earlier win, the same four
changed play digests, and 17,887,868→17,478,415 charged units. It has no
demonstrated incremental value on this set, so the larger holdout uses the
simpler guard.
The disjoint 100-game screen found a new delay at seed 9641/index 41:
control wins T6 while the guarded arm wins T8. A direct blind replay with
the same kept opening hand found the first difference on T1. Control played
only Blooming Marsh; the guarded arm cast Exploration and played Rakdos
Carnarium. The opening hand held Revelation, but neither Machinations nor
Grim Tutor. The single-card-tutor future guard therefore removed later-turn
package branches while evaluating that Revelation hand's T1 setup. The
guarded arm eventually cast Revelation on T6 and Blood Sun on T7; control
cast Blood Sun and Revelation on T5. This is a real delay in the searched
policy with the same opening hand and T1 draw. A narrower follow-up
default-off guard preserves future packages when the decision root holds
Revelation as its only tutor. Its focused replay and a new blind quality
screen are pending; the original 100-game arm remains rejected. The completed
100-game pair used 74,709,507→74,258,450 charged units (−0.60%), improved
seed 9622 T6→T5 and seed 9695 from unwon by T8 to T8, and delayed seed
9641 T6→T8. The narrowed follow-up restored seed 9641 to T6 while retaining
the previously repaired seed 9666 at T7 in focused blind replays. Its
remaining saved-reference checks and cost screen are pending.
The first follow-up used a boolean "Revelation but no Grim or Machinations"
guard. It passed all 12 saved handoffs, but it also restored seed 9622 from
the prune's T5 to the control's T6. That opening hand has three Revelations,
so the boolean guard exempted a state with redundant tutor access. The next
scratch revision protects a future Revelation package only when exactly one
Revelation, and no Grim or Machinations, was in the decision-root hand. The
earlier boolean-guard blind screen was canceled before it started; focused
checks and a fresh cost screen will use the single-copy condition.
The rebuilt single-copy guard restored seed 9641 to T6, retained seed 9666
at T7, and recovered seed 9622's earlier T5 in focused blind replays.
It also retained seed 9695's T8 win, which the control misses by T8, and
passed all 12 saved first-winning-turn handoffs. A fresh paired 30-game
blind two-head cost/quality screen (seed 9900) used the frozen
single-copy binary.
That 30-game pair finished with no delayed wins and seed 9929 T8→T6.
Charged work fell 17,448,890→17,415,906 units (−0.19%). A disjoint
100-game blind two-head holdout (seed 10100) checked quality;
this small cost saving alone cannot materially close the full-settings
Hinata gate.
The 100-game holdout found a real blind delay at seed 10100/index 0:
control wins T7, whereas the prune is unwon by T8. Both arms kept the same
opening seven and made identical plays through T3. On T4, with Exploration
active and Blood Sun missing, control held its Revelation for a larger
next-turn search; the prune cast Revelation X=2 for replacement Revelation
and Fastbond. Control drew Sun on T5, searched three Scorched Ruins, and
chained into a T7 win. The visible Exploration makes extra large-land drops
valuable once Sun is found, so the next default-off refinement preserves
pre-Sun X=2 large-land packages when Fastbond or Exploration is already
active. This must restore seed 10100 without losing the earlier wins before
it receives another blind cost screen. The original single-copy guard
remains off.
The completed 100-game pair charged 60,999,518→60,941,502 units (−0.10%).
All other win turns matched. Its largest control game, seed 10107/index 7,
used 6,741,348 units (11.1% of the set); the prune used 6,746,069 there.
This rule has no useful gate leverage even if its visible quality problem is
fixed.
The first active-enabler exception restored seed 10100 T7 and matched all
12 saved handoffs, but it also lost seed 9622's earlier T5: the focused arm
returned to T6. That seed has three Revelations and Exploration active, so
exempting all enabler roots is broader than the single-copy setup need.
The next scratch revision applies the enabler exception only when the
decision root holds exactly one Revelation. It was built for focused
checks before another blind screen.
The rebuilt single-copy-enabler arm restored seed 10100's T7 and its T4
hold-Revelation line, retained seed 9622's T5, seed 9641's T6, and seed
9666's T7, retained seed 9695's T8, and passed all 12 saved
first-winning-turn handoffs. A disjoint blind 30-game pair (seed 10200)
followed the held-Revelation land-cap screen; the arm remains default off
until a larger quality screen is complete.
The seed-10200 paired screen finished with no delayed wins: seed 10209
improved T7→T6 and seed 10212 improved from unwon by T8 to T6. Charged
work fell 20,785,217→20,391,622 units (−1.89%); seed 10217 was a heavy
counterweight, rising 3,680,367→3,817,816 units, while the two earlier
wins supplied much of the net saving. A disjoint 100-game blind two-head
holdout (seed 10300) is queued behind the seed-10107 heavy diagnostic before
adoption can be considered. The full-settings Hinata cost gate remains unmet.
The broader missing-Sun X≥3 role rule under the credited-round guard also
passed all 12 saved winning-turn handoffs. Its fresh blind 30-game screen
(seed 9300) left every win turn and play digest identical, while work fell
26,923,695→26,854,004 units (−0.26%). This is more than the prior
all-tutor-guard role screen's 0.10% but still negligible for the gate; the
rule remains default off.

The separate Fastbond green-reservation X trial with only Machinations-root
future states guarded passed all 12 saved first-winning-turn handoffs and
its focused seed 7743 and 7747 checks. Its fresh same-binary blind 30-game
screen (seed 9400) failed: work rose 21,985,425→22,234,582 charged units
(+1.13%). Seed 9417 improved from unwon by T8 to T7, but seed 9418 moved
T8→unwon and seed 9423 moved T4→T5. A direct seed-9418 replay kept the
same opening seven and plays through T2; the first difference was Grim
Tutor fetching Scorched Ruins in control versus Time Warp under the prune.
That changed the deck order, and the control later drew Dimir Machinations
to fetch Blood Sun while the prune drew Golgari Rot Farm. The seed-9423
trace kept the same five-card bottom and plays through T2. On T3 control
played Copperline Gorge and cast its second Blood Sun, drawing Exploration;
the prune cast Grim Tutor for Scorched Ruins first, then Exploration and
Sun, drawing Lotus Field instead. Control naturally drew Scorched Ruins on
T4 and won that turn; the prune's tutor shuffle changed its draw to another
Revelation, and it won T5. Both delays are draw-order-sensitive after a
different tutor choice, rather than a proof that every such choice is
inferior. The cost increase and observed earlier-win losses are enough to
reject this arm. The Machinations-only guard remains default off.

A separate current-decision-turn trial refuses Revelation X=2 fetching
Blood Sun plus one large land when a held Dimir Machinations can transmute
for Sun and cast it immediately, Revelation plus Sun is not payable from
the current mana, and no ordinary land drop in hand makes that combined
bill payable. It targets the visible seed-9666 route above. Under the
otherwise failed X≥2 package rule, a focused same-binary blind replay
restored seed 9666 from T8 to T7. The initial saved-reference run had the
incorrect two-head environment described above. With the historical
environment restored, all 12 saved first-winning-turn handoffs match.
A fresh same-binary blind 30-game screen (seed 9700) had identical win
turns, play digests, and 18,174,392 charged units in both arms. It has
no independent demonstrated cost or quality benefit, so it remains
default off. Its focused value is as a quality repair for a broader X≥2
package rule that did not pass its larger cost screen.

### Replacement Revelation with surplus large lands (2026-11-25)

A new default-off scratch trial refuses a package containing a replacement
Revelation and more than two large lands when Blood Sun is active,
Fastbond or Exploration is not active, and none of Fastbond,
Exploration, Time Warp, or Emrakul is held or fetched.
It also preserves the package when an extra turn has already been granted;
those turns supply additional land drops even without a held Warp.
Without a land-drop or extra-turn enabler, the third fetched large land
cannot be played before the next ordinary turn; choosing a smaller X
saves mana and keeps the replacement tutor for later needs. The earlier
four-land cap failed on a real five-land-plus-Time-Warp T3 win, so this
trial explicitly preserves any package with an extra-turn piece. It will
be checked against that prior counterexample, all 12 saved first-winning-
turn handoffs, and a fresh blind paired cost/quality screen before any
default-on decision. The optimized trial binary passes all 12 historical
first-winning-turn handoffs with their original settings. The prior
five-land-plus-Time-Warp sentinel seed 920025 wins T3 with the switch both
off and on. Its fresh blind 30-game pair (seed 9800) is queued behind the
other package screens.
After the already-queued-extra-turn guard was added, the rebuilt trial
binary again passed all 12 saved handoffs and kept the five-land sentinel
at T3 in both arms. The blind screen used this guarded binary.
The fresh same-binary blind 30-game two-head pair (seed 9800, full play
search bottoming) preserved every win turn. Charged work fell only
28,976,849→28,959,275 units (−0.06%). Its smallest number of affected
branches gives no useful cost-gate headroom, so the rule remains default off.
A follow-up default-off scratch trial extends that cap when a second
Revelation is already visible in hand. It requires two hand copies because
the package state may still contain the Revelation being cast, and it keeps
the same held/fetched/active land-drop and extra-turn exceptions. This
targets packages of surplus large lands that omit a replacement Revelation
because the hand already has one. Its build, saved-reference check, and
disjoint blind cost/quality screen use a separate frozen binary.
The built trial passed all 12 saved first-winning-turn handoffs and preserved
the earlier five-large-land-plus-Time-Warp seed 920025 T3 sentinel with the
flag both off and on. Its disjoint blind 30-game two-head screen (seed
10000) finished with all win turns unchanged and 14,722,807→14,689,968
charged units (−0.22%). The saving is too small for the cost gate, so the
rule remains default off.

### High-mana Revelation into fetched Emrakul (2026-11-25)

A diagnostic on the current main Release binary replayed the known heavy
blind seed 2018/index 16 (T6, 824,385 charged units) with the print-only
X≥6 flag. Among its first 60 unique wide Revelation contexts, 55 already
had Blood Sun active; 18 had max X≥17 and at least two Emrakuls still in
the library, and eight of those had no Time Warp remaining there. These
were speculative later-turn search states, not played-game root decisions.
The current smaller-X selector reserves 15 mana for Emrakul only when it
is already in hand. At max X≥17, Revelation X=2 plus one fetched Emrakul
could be payable in the same turn, so the missing X=2 front may hide a
go-off line and force later Revelation package waves.

A new default-off scratch ordering trial offers exactly the package of two
Emrakuls in such a state, both at the real decision and in its speculative
future, when Sun is active, no Warp is held
or remains searchable, no extra turn is already pending, the opponent is
at 30 or less life, the exact joint Revelation X=2 plus Emrakul bill is
payable, and recurring land mana is at least 15. It does not admit the
whole X=2 ordinary package fan or prune any ordinary package.
The focused same-binary heavy-game replay kept seed 2018/index 16 at T6,
but charged work rose slightly from 824,385 to 824,407 units. All 12 saved
first-winning-turn handoffs still match. The front has no measured cost or
quality gain in its targeted sentinel, so it remains default off; a 30-game
screen is not justified by this focused result.

The disjoint full-search, full-bottoming seed 10107/index 7 cost tail used
6,741,348 charged units and won T7. Its print-only first-60 wide-Revelation
diagnostic saw 57 speculative T8 and three T7 contexts; all had Blood Sun
active. Warp copies varied from zero to two (20 contexts each); Emrakul
copies varied from zero to two (two, 28, and 30 contexts respectively).
Ten sampled contexts had max X≥17 with both Warp and Emrakul searchable,
all on extra turns. They had enough nominal mana for Revelation X=2 plus
Emrakul, but the prior double-Emrakul front excludes them because Warp is
still searchable. A new default-off priority offers exactly Emrakul plus
Time Warp at X=2, after checking the joint Revelation/Emrakul bill, at
least five recurring land mana for Warp on Emrakul's extra turn, no already-held
piece or pending extra turn, and an opponent between 16 and 30 life. It is
an ordering-only attempt to find the two-attack win before enumerating wide
packages. The focused same-binary blind seed 10107/index 7 replay kept
the T7 result and changed work only 6,741,348→6,740,433 units (−0.014%).
That is not a useful cost result for the targeted tail, so this ordering
remains default off and does not warrant a larger blind screen. All 12 saved
first-winning-turn handoffs still match.

A follow-up default-off priority targets the cheaper X=1 fetched Emrakul
in speculative later turns. It requires active Sun, exact payable mana for
Revelation X=1 plus the cast, Emrakul still searchable and absent from hand,
and enough guaranteed extra-turn attacks to cover the opponent's life
(one attack at ≤15 life, or two when another extra turn is already queued).
The current priority already offers X=1 at the actual decision and in its
same-round extra turns, but not these later speculative states. The trial
is building for a focused heavy-game and saved-reference check.
The same-binary blind seed 10107/index 7 heavy replay kept its T7 win and
changed 6,741,348→6,740,563 charged units (−0.012%). This priority has
negligible effect on its targeted tail; it remains default off and does
not justify a larger blind screen. All 12 saved first-winning-turn
reference replays passed.

### Fetched-Fastbond X=5 go-off front (2026-11-25)

The existing go-off rank recognizes a Revelation package that fetches
Fastbond, a replacement Revelation, two Lotuses, and Time Warp, but the
priority front only offers the corresponding bridge when Fastbond is
already active or held. A new default-off priority offers that exact X=5
package when Sun is active, the five roles are missing and searchable, the
board has at least 11 recurring land mana, the combined Revelation X=5 plus
Fastbond bill is payable, and life remains above two for the Fastbond land
plays. The two Lotuses then fund Warp this turn; the replacement Revelation
can continue the chain on the extra turn. It is order only, with the
ordinary package fan still present. The optimized
Release trial is frozen at SHA-256 `0705c5f68e76a389c1173f422190ea61f57068febb5ed521d8484e6f9143ec91`;
all 12 saved first-winning-turn handoffs pass.
The focused heavy seed 10107/index 7 kept its T7 win but charged work
rose 6,741,348→6,797,363 units (+0.83%). The fetched-Fastbond front
has no gate case in the targeted tail, so it remains default off and does
not justify a disjoint blind batch. All 12 saved first-winning-turn
references passed.

### Single-copy Revelation root guard holdout (2026-11-25)

The single-copy Revelation root guard with an active land-drop exception
passed its first blind 30-game screen (seed 10200): 20,785,217→20,391,622
charged units (−1.89%), with seed 10209 T7→T6 and seed 10212 unwon→T6
and no later wins. In the disjoint blind 100-game holdout (seed 10300),
work changed 49,432,686→49,452,484 charged units (+0.04%) and mean score
6.15→6.14. Seed 10311 improved from unwon→T7, while seed 10381 slipped
T7→T8; all other wins matched. The rule has no cost-gate case and remains
default off. A correctly indexed direct blind trace of the delayed game is
complete. Both arms kept the same mulligan and draws through T4; the first
action difference was T4's land: control played Golgari Rot Farm, while
the prune played Copperline Gorge. Both drew the same hidden Blood Sun on
T5 and Grim Tutor from its trigger. On T6, control's Grim found Revelation
and chained to a T7 win; the prune's Grim found Scorched Ruins and won T8
through a hard-cast Emrakul. This is a future-chain valuation change at
the T4 root, not a direct need to fetch a pre-Sun land without Sun in the
played game. The T4 preference also benefits from the then-unknown T5 Sun
draw, so its non-clairvoyant ranking needs separate evidence. The first
direct attempt accidentally omitted the
batch's 30-life/two-head settings and returned T8 in both arms, so it is
excluded from the comparison.

### Idle-reserve Revelation package trial (2026-11-25)

A separate default-off package trial checks a smaller X that reserves only
one or two mana. It refuses that package only when neither its fetched cards
nor an already-held spell can spend the reserve this turn, and the same
package has a one-card extension allowed by class and group caps at a larger X.
Other package restrictions still need checking before calling this a
dominance prune. The current X selector
otherwise admits these values whenever Fastbond or Exploration is merely
searchable, even if the particular package fetches neither. The trial is
built as a frozen Release binary and all 12 saved first-winning-turn
handoffs match. A fresh disjoint 30-game blind two-head pair (seed 10400,
full play-search bottoming) finished at 32,317,458→30,646,958 charged
units (−5.17%), but the mean worsened 6.6333→6.7333. Four games
delayed: seed 10406 T8→unwon, 10407 T4→unwon, 10415 T4→T5,
10420 T6→T7. Two improved: 10418 unwon→T5, 10422 unwon→T8.
Process CPU also rose 2,920,389→3,085,392 ms despite fewer charged
units, so the per-package extension check may cost more than the branches
it skips. Correctly indexed direct blind replays reproduce the 10406 and
10415 delays.
Both kept identical opening hands. In seed 10406 the first action change is
T2 City of Brass plus Grim Tutor for Revelation instead of Rakdos Carnarium;
that tutor shuffle changes the hidden T3 draw. In seed 10415 both arms use
the same T2 Grim Tutor for Sun, but the trial adds a Copperline Gorge land
play; the first differing draw is T4 after the tutor shuffle. These are
draw-order-sensitive candidates, not yet evidence that an idle reserve
package is needed. Seed 10407's direct trace confirmed the serious
T4→unwon delay and located the first split in full-search bottoming of
the same five-card mulligan attempt: control bottomed two Lotus Vales and
kept Blooming Marsh; the prune bottomed one Vale and Marsh and kept the
other Vale. Control then played Marsh plus Burgeoning on T1, while the
prune played City of Brass plus Burgeoning. A later T4 draw diverged after
a tutor shuffle, but the keep and turn-one land decisions had already
changed. This is visible setup quality loss, not merely a post-shuffle
draw anomaly. Seed 10420's correctly indexed blind trace reproduced T6→T7
from the same opening, draws, and plays through T5. On T6 the control cast
Revelation X=2 for Lotus Field plus Scorched Ruins, played Ruins, then cast
its held Blood Sun and Time Warp and won that credited round. The prune
instead cast Warp and Sun first and won T7. This is a genuine continuation
the broad rule removed: the one or two mana saved by smaller X can combine
with mana from a fetched land played this turn to cast a more expensive
spell. A sound narrower version must preserve packages with a playable
fetched land and an open drop (and account for active extra-drop effects).
The rule remains default off; it fails both the quality and CPU screens.
A narrower scratch arm now applies the idle-reserve test only after all
currently available land drops have been used. This directly preserves the
seed-10420 Ruins continuation and avoids paying for the package-extension
check at states with an open drop. It is building for focused replays of
seeds 10407 and 10420, then a paired blind screen only if those pass.
The correctly indexed seed-10407 replay finished with the same T4→unwon
regression as the broad rule and more charged work, 2,504,170→2,720,964
units (+8.66%). The narrowed rule therefore fails its focused quality and
cost screen; it will not receive a blind batch or be adopted. Seed 10420's
direct replay confirms the land-drop exception fixes its local delay:
control and the narrow rule both win T6, with 702,597→699,000 charged
units. Seed 10407's bottoming regression still defeats this refinement.

### Separating the Lotus sacrifice and tutor-route trials (2026-11-25)

The earlier combined pre-Sun Lotus trial failed its blind 100-game quality
screen. The scratch code already has separate switches: the mana-three
sacrifice cutoff and the newly admitted Lotus-to-tutor-to-Sun route. A
targeted unit case confirms the route offers a Lotus Vale or Field from
Copperline Gorge plus Golgari Rot Farm with either Grim Tutor or Dimir
Machinations, and rejects it when an ordinary Swamp drop supplies the
missing black instead. Fresh same-binary, full-bottoming blind 30-game
pairs are now running with only the sacrifice cutoff (seed 10600), then
only the tutor route (seed 10700). Neither is adopted pending per-game
quality and charged-work results.

The sacrifice cutoff alone finished at 22,712,238→22,525,384 charged
units (−0.82%) and mean turn 6.1333→6.1667. Seed 10609/index 9 alone
delayed T5→T6. A correctly indexed direct replay reproduces it. Both arms
kept the same six-card mulligan attempt, but the full-search bottomer
changed its choice: control bottomed Dimir Machinations and retained Lotus
Vale; the cutoff bottomed Vale and retained Machinations. The control played
Graven Cairns on T1 and, with Exploration, played Vale and Field on T4;
the cutoff delayed Cairns to T2 and used its Field earlier. The first
changed decision precedes any tutor shuffle, so this is a visible
bottoming/search valuation regression. The cutoff remains default off.

The tutor-to-Sun Lotus route alone finished its fresh seed-10700 blind
30-game two-head pair at 19,694,578→19,827,761 charged units (+0.68%)
and mean turn 6.8667→6.7667. It improved seed 10703 T6→T5 and seed
10728 T8→T5, but seed 10706 changed T8→unwon by T8. A correctly indexed
direct replay of 10706 distinguishes setup choices from draw-order
dependence. The route remains default off pending a broader quality screen.
The direct replay reproduced T8→unwon with the same opening hand and draws
through T4. On T4 the route used Lotus Vale to cast Grim Tutor, but fetched
**Scorched Ruins**, not Blood Sun. Control cast Exploration and passed.
The Grim shuffle changed T5 and later draws; control naturally drew Sun
on T7 and won T8, while the route drew Dimir Machinations on T5,
transmuted it for Sun on T6, cast Sun on T7, and stayed unwon by T8.
The control's natural Sun topdeck is clairvoyant at the T4 choice, but the
route's Grim target is a visible error: with no Sun or other Sun tutor in
hand, fetching Ruins ahead of Sun does not realize the intended Lotus
rescue. A default-off trial now removes Grim→Ruins in the root's current
turn when a Lotus is on board, Sun is missing/searchable, and neither
Revelation nor Machinations provides another visible Sun route. It leaves
the previously necessary Grim→Ruins plus held-Revelation line available.
The two improved seeds and a disjoint holdout still need checking before
adopting the route.
The frozen Sun-first target guard built, but a same-binary seed-10706 replay
showed no effect: both arms still fetched Scorched Ruins with Grim on T4
and stayed unwon. Its present Lotus-on-board/current-root condition did
not match the tutor candidate state the search used; it is not a fix and
remains default off. An existing broader pre-Sun Ruins cut is being
checked on the new delayed seeds to locate the effective predicate.
Seed 10703's direct replay reproduced T6→T5 from the same opening hand.
The route played Lotus Vale and tutored Blood Sun on T2, cast Sun on T3,
and reached a T5 win; control waited until T4 to tutor Sun and won T6.
This is the intended visible setup gain before the tutor changed later
draws. Seed 10728's direct replay likewise reproduced T8→T5 from the
same opening hand and draws through T2. The route used its second land
play for Lotus Vale, transmuted Dimir Machinations for Blood Sun on T2,
cast Sun on T3, and won T5. Control deferred the Sun setup and won T8.
A fresh disjoint 100-game two-head holdout (seed 10800, d5/b20, full
play-search bottoming) is running on the same frozen binary with only the
tutor-route switch changed. All 12 saved first-winning-turn reference
replays passed with the route-only switch.
The holdout control finished at 73,456,579 charged units and mean turn
6.28. Among the first 36 completed route games, seed 10838 delayed
T7→T8 while seed 10846 improved from unwon to T6.
Seed 10838's correctly indexed direct replay kept the same opening seven
and first draw. The route played Lotus Field into Fastbond on T2, whereas
control held it. On T4, with Sun still missing, the route used Grim Tutor
for Time Warp despite lacking the mana to cast Warp that turn; it fetched
Sun only on T6 and won T8. Control fetched Sun with Grim on T4, cast it
T5, and won T7. A Ruins-only tutor-target guard does not cover this case.
An uncastable Warp target ahead of missing Sun is the next target-prune
candidate, with the existing same-turn Warp exception preserved.
Seed 10825's direct replay showed a different non-clairvoyant failure.
Both arms kept the same six-card opening and drew the same cards through
T3. Control cast Fastbond before Exploration on T1, tutored Sun with Grim
on T2, and won T7. The route arm cast Exploration before Fastbond on T1,
then used Grim for Scorched Ruins rather than Sun on T3 and stayed unwon
by T8. No Lotus was played on its visible line, so a guard requiring a
Lotus already on the battlefield cannot fix this; the added future Lotus
route changed the valuation of the first-turn drop-maker and tutor
target. This delay is not excluded as clairvoyance.
The existing broad pre-Sun Grim→Ruins cut was tested on the route-only
10825 line. It changed the T3 target from Scorched Ruins to Lotus Vale,
but the same T1 Exploration-before-Fastbond setup remained and the game
still stayed unwon by T8. Cutting only Ruins is insufficient; the missing
Sun must be preferred over both large-land targets in this context.
The route-only 100-game holdout finished at 73,456,579→74,112,368
charged units (+0.89%) and mean turn 6.28→6.23. Five games improved:
seed 10829 T8→T6, 10846 unwon→T6, 10860 unwon→T8, 10872 T7→T6,
and 10888 T6→T5. Two delayed: 10825 T7→unwon and 10838 T7→T8.
Thus the new route improves average quality but fails the per-seed quality
screen and does not help the cost gate. It remains default off while the
visible tutor/land-sequencing regressions are refined. A second Sun-first
target trial restricts Grim to Sun or a potentially same-turn Time Warp
when Fastbond or a Lotus is available, Sun is missing and searchable, and
no other visible Sun tutor is held. It was checked on 10706/10825/10838,
saved references, and a disjoint blind screen only if the focused cases
improve.
The V2 focused seed-10706 replay also left the Grim→Scorched Ruins
target and unwon result unchanged. The candidate list appears to be
constructed before the planned Lotus Vale enters, so checking only an
already-present Lotus misses this case. The held-Lotus predicate was the
next refinement.
V2's same-binary focused replay restored seed 10825 from unwon to a T6
win. It kept the same mulligan and early draws, chose Fastbond on T1,
fetched Blood Sun with Grim on T3, cast Sun on T4, and won T6. Route-only
control chose Exploration on T1, fetched Ruins on T3, and stayed unwon.
Seed 10838 remained T8 in both arms because Revelation was held, so the
current guard intentionally preserves other tutor targets there. Seed
10706 remained unwon with the same Grim→Ruins target. The two remaining
focused misses need separate predicate refinements; V2 has not earned a
blind screen yet.
V2 passed all 12 saved first-winning-turn reference handoffs.
V3 adds two focused extensions: count a Lotus still held for
the planned land play (seed 10706), and do not treat a held Revelation as
an alternate Sun route once Fastbond is already active (seed 10838).
Machinations and an already-held Sun still preserve other Grim targets;
the held-Revelation exception remains when Fastbond is absent, protecting
the earlier seed-8419 Ruins-plus-Revelation counterexample. A possible
same-turn Time Warp remains available at high mana. The three direct
delayed seeds and saved handoffs precede any blind batch.
V3's Release binary is frozen at SHA-256
`9c702c0473f9f40c428ce9c9638bbfe7deb74fa517fbcb1b44af234b5cd3ca78`.
All 12 saved first-winning-turn handoffs pass. Its seed-10706 direct replay
still stayed unwon by T8, but the actual Grim target changed from Scorched
Ruins to Blood Sun. The arm played its Lotus and Grim a turn later than
route-only control, then cast Sun on T6; the original no-route control's
advantage required naturally drawing Sun on T7 after a different library
order. The target error is corrected, while the result remains a
draw-order-sensitive case under the user's clairvoyance exclusion.
The V3 same-binary focused replays finished: seed 10825 improved from
unwon to T6 and seed 10838 improved T8→T6. In 10838, the arm kept
Fastbond-first setup, fetched Blood Sun with Grim on T3, used its second
Grim for Scorched Ruins on T4, and won T6; route-only control fetched an
uncastable Time Warp on T4 and won T8. These are visible setup gains.
Seed 10706 still did not win by T8 but its Grim target changed to Sun;
that case has the natural-Sun-topdeck and tutor-shuffle draw-order
dependence described above. A fresh disjoint 30-game two-head full-play-
bottoming paired screen (seed 10900) is now running to test new quality
regressions and charged work. V3 remains default off.
Focused same-binary replays of prior Grim-target sentinels seed
8419/index 19 (held Revelation needed Grim→Ruins) and seed 8812/index 12
(bottoming valuation changed under the broad Ruins cut) are also running
with the route enabled, guard off/on. These are additional checks before
any main-branch adoption.
Seed 8419's same-binary current-settings replay matched both arms at T6
with the same played tutor and Revelation line. It does not reproduce the
historical T7 line under today's baseline, but V3 caused no new change in
this sentinel. Seed 8812's direct replay reproduced a T6→T8 regression.
Both arms reached the same seven-card five-card mulligan attempt. Control
bottomed Lotus Vale and one Grim Tutor, kept Scorched Ruins, fetched Sun
with Grim on T3, and won T6. V3 bottomed Vale and Scorched Ruins, kept
two Grims, fetched Emrakul first, and won T8. The altered full-search
bottoming valuation is a visible quality failure, so V3 cannot be adopted
as-is even if the new blind batch shows a cost gain. A narrower guard must
preserve that bottom choice while keeping the 10825/10838 improvements.
V4 is building with a narrow exception for two Grim Tutors held while
Fastbond is not yet active. In that setup, one Grim can find Sun and the
other can find the next role, so forcing both searches to Sun distorts
the bottomer's comparison. Active Fastbond keeps the Sun-first restriction,
preserving seed 10838's corrected line. The focused checks are seed 8812,
10825, 10838, 10706, and 8419 before any new blind batch.

V3's fresh seed-10900 30-game full-bottoming two-head screen finished at
25,380,935→24,074,537 charged units (−5.15%) and mean win turn
6.5667→6.3333. Seed 10903 improved T7→T4 and seed 10925 improved from
unwon by T8 to T5; no game in this screen was delayed. This is promising
for the specific tutor target rule, but V3 still fails the older seed-8812
full-bottoming sentinel described above. A separate heavy seed-6275/index-75
replay stayed unwon in both arms and charged 2,807,122→2,998,954 units
(+6.83%). The rule's cost effect is heterogeneous, so the blind mean does
not establish suite admission.

V4 froze at SHA-256
`cfc3089ed6edaba317e2474eb67fb0ccd73ab3ccb5b0bb3590e5ab32fb53e14a`.
The focused same-binary full-bottoming checks restored seed 8812 from
V3's T8 to T6, matching the guard-off T6. It retained seed 10825's
unwon→T6 and 10838's T8→T6 gains; seed 10706 stayed unwon and the
held-Revelation sentinel 8419 stayed T6. Seed 8812 still changed its
bottom choice (Vale+Grim versus Ruins+Grim), but both choices won T6.
All 12 saved first-winning-turn reference handoffs passed. A disjoint
30-game blind screen at seed 11000 finished. With the Lotus route active in
both arms, V4's Sun-first guard improved seed 11000 from unwon by T8 to T6
and seed 11023 from T5 to T4, with no delayed win. Mean turn improved
6.2333→6.1000, but charged work rose 13,895,161→13,988,004 (+0.67%).
The guard is a quality candidate, not a cost-gate breakthrough. A separate
paired blind screen at seed 11200 will compare the **combined** Lotus route
and V4 guard against the shipped baseline (both disabled), because the
Sun-first-only screen does not establish the route's net effect.
On the seed-11113 heavy no-route baseline from the independent Exploration
screen, the V4 Sun-first guard alone preserved the unwon-by-T8 result and
reduced charged work 4,162,795→3,412,629 (−18.0%). A per-decision census
of the control confirms its leading T1 pre-Sun hand holds City,
Grim Tutor, Lotus Vale, Scorched Ruins, and Time Warp; that root spent
450,576 units, including 169,788 rollout steps, 164,113 greedy fallback
units, and 112,634 scored candidates. This focused saving confirms the
target is material in at least one heavy root, despite V4's slightly
higher total cost in its disjoint 30-game screen.
The seed-11113 baseline census completed at the same 4,162,795 units and
unwon-by-T8 result as the uninstrumented paired run, with 234 uncontended
decisions. Its two largest T1 roots each hit roughly 450,000 units and
together made 21.6% of the whole game. Across all decisions, candidate
scoring, rollout steps, and greedy fallback charged 25.3%, 26.2%, and
19.9% respectively. The second 450,002-unit T1 root held two Grim Tutors,
Time Warp, City of Brass, and Rakdos Carnarium, but no Blood Sun or big land;
it scored 263,306 candidates and emitted 400,603 speculative Revelation
packages. V4's held-Lotus/Fastbond Sun-first condition cannot cover this
case. A separate two-Grim/no-big-land Sun-first guard is the next branch
trial, with the seed-8812 big-land mulligan kept outside its condition.
The largest V4 blind cost increase, seed 11025/index 25, was replayed
directly on the same binary. Both arms kept the same mulligan, made the
same 18 logged action-bearing phase decisions, and remained unwon; the
played digest also matched. Yet Sun-first raised charged search work
1,215,166→1,377,246 (+13.3%). This is speculative search overhead rather
than a changed played line. It explains part of the blind screen's mixed
cost effect and motivates a more selective setup guard.
A separate trial will screen a simple
cast prune: skip Exploration when Fastbond is already active, as it adds
no land plays on this passive-opponent deck. That trial uses seed 11100
and keeps the Lotus tutor route and Sun-first guard disabled in both arms.

The independent Exploration cast screen at seed 11100 finished with one
earlier win (11106 T6→T5), no delayed wins, and charged work
22,983,701→22,936,665 (−0.20%). The Fastbond board makes Exploration's
extra land-play permission redundant, but this rule alone has negligible
admission-gate leverage. It remains scratch-only pending saved-reference
and larger holdout checks. The next default-off cast trial removes a second
Fastbond when one is already active: the duplicate grants no new land plays
and adds another damage trigger for each land past the first. A separate
default-off speculative Time Warp trial preserves root-held or tutor-found
Warp routes and every cast in the root's credited round.
The V5 Release trial binary froze at SHA-256
`e52ce7137c9210c24f588d960fbd8ae4d4f271ce8175b5d6a66611d01468b1be`.
The duplicate-Fastbond and speculative-future-Warp guards each passed all
12 saved first-winning-turn handoffs with the Lotus-route flags off. The
duplicate-Fastbond guard's independent seed-11300 blind 30-game screen
matched every win turn, play digest, and all 16,310,537 charged units.
It had no measured cost effect and remains default off; the speculative
Warp screen is queued separately. A new two-Grim/no-big-land Sun-first trial
froze at SHA-256
`959686fd60c7296705af0b85381a23bb6b725c93e018f19df739029d53c190bf`.
Its same-binary heavy seed and known counterexample checks are running.
The V6 guard passed all 12 saved first-winning-turn reference handoffs.
Its same-binary focused heavy seed 11113/index 13 replay improved from
unwon by T8 to a T8 win and reduced charged work 4,162,795→4,106,280
(−1.36%). The arm took a much longer elapsed run while other work shared
the host and also played a different final game; elapsed time is not a
controlled speed measurement. The known seed-8812 and seed-8419 sentinel
replays follow before any blind screen.
Both ordinary single-game sentinels preserved their control win turns and charged work exactly:
seed 8812 stayed T6 at 1,310,675 units, and seed 8419 stayed T7 at
114,493 units. A disjoint seed-11700 paired blind 30-game screen is queued
behind the independent future-Warp screen, with full bottoming settings.
That paired seed-11700 screen has now completed with identical win turns,
play digest, and 16,841,217 charged units in both arms. The narrow two-Grim
rule did not improve the fresh-set cost and remains scratch-only. Its
ordinary single-game seed-11113 improvement is insufficient evidence for
the 3× Hinata gate, especially because that replay used the single-game
20-life/one-head setup rather than the 30-life/two-head batch setup.
The disjoint seed-11200 combined Lotus-route plus V4 Sun-first blind screen
finished at 14,045,759→13,952,607 charged units (−0.66%) and mean turn
5.6000→5.5667. Seeds 11210 and 11227 improved T7→T5 and unwon→T6,
but seed 11218 delayed T5→unwon by T8. The combined arm is therefore
not qualified for adoption despite its aggregate gain. A correctly indexed
same-binary direct trace of 11218 identifies a visible tutor-target error,
described below.
The direct trace reproduced T5→unwon with the same opening hand,
bottoms, and draws through T2. Both cast Grim Tutor on T2; the shipped
baseline fetched Blood Sun, while the combined route fetched Fastbond.
The baseline already held two Diabolic Revelations and used one for
Scorched Ruins on T4, then the other for its T5 extra-turn bridge. Thus
the first changed decision is a visible tutor-target error before any
shuffle-dependent draw. V7 adds a default-off Sun-first Grim target guard
when at least two Revelations are held, red is visibly accessible, no big
land is held or active, and Fastbond is not already active. An exactly
castable same-turn Time Warp remains a candidate. The seed-8419 held-
Revelation/large-land and seed-8812 bottoming sentinels are focused checks.
The combined route still requires a repaired blind screen and an independent
holdout before any gate result is claimed.
The frozen V7 binary reproduced an unwon seed-11218 combined control and
restored a T5 win with the two-Revelation Sun-first guard. Charged work on
that ordinary single-game replay fell 2,009,874→1,612,957 units.
The focused seed-8419 held-Revelation/large-land control and guard arms both
won T6. The seed-8812 ordinary single-game bottoming sentinel remains in
progress. The focused runner ignored the attempted two-head and 30-life
environment settings, so these checks are not direct reproductions of the
two-head blind batch. A one-game **batch** replay with the correct settings
is required before claiming the seed-11218 two-head regression is repaired.
The V7 combined route plus guard passed all 12 saved first-winning-turn
handoffs under their historical setup. Its correct two-head one-game batch
control reproduced seed 11218's unwon result at 2,009,874 units and the
T2 Grim Tutor → Fastbond target. The guarded batch arm fetched Blood Sun on
T2 and restored the T5 win, at 1,612,957 units. Thus the visible target
error is repaired under the proper 30-life, two-head setup. A paired
seed-11200 30-game screen is queued to measure the combined route and V7
guard against shipped settings; a disjoint holdout will follow if it has
no nonclairvoyant delays.
The paired seed-11200 screen completed with no delayed wins. Seeds 11210
and 11227 improved T7→T5 and unwon→T6, while the previously delayed 11218
matched the control's T5. Mean turn improved 5.6000→5.4333 and charged work
fell 14,045,759→13,519,410 units (−3.75%). This is a meaningful gain on
one set but cannot close the last 4.94× Hinata admission ratio by itself.
A disjoint seed-11800 paired 30-game screen is now running; adoption awaits
its quality result and a larger holdout.
The disjoint seed-11800 screen completed with seed 11805 improving T7→T5,
no delayed win, mean turn 6.2333→6.1667, and charged work
21,809,715→20,795,382 units (−4.65%). Its heaviest seed 11824 cost
4,257,249→4,308,165 units, so the aggregate saving is not a blanket
improvement on every tail game. Two independent 30-game screens now show
earlier wins and less deterministic search work. A conditional seed-12500
100-game holdout is queued; it will run only because this disjoint pair
finished without a delayed win. The 3× Hinata gate still needs much more
headroom before mulligan generation can resume.

The first 29 completed games in the seed-11400 speculative-Time-Warp blind
screen include one earlier win (11428, unwon→T7) and one delayed win
(11429, T4→T7). A correctly configured one-game batch replay of 11429
reproduced T4→T7 and wrote both game traces. The first changed action is
visible on T2: control casts Exploration, then plays Rakdos Carnarium and
Copperline Gorge, while the prune plays only the Carnarium. The root already
holds Blood Sun, which draws a Time Warp when cast on control's T3. The
future-Warp cut undervalued Sun-plus-Exploration setup before the draw.
An ordinary single-game replay was misleading: despite exporting
`MTG_START_LIFE=30` and `MTG_OPPONENT_HEADS=2`, that runner still used 20
life and one opposing head, yielding T5 in both arms. One-game **batch**
jobs with `starting_life: 30`, `opponent_heads: 2`, `seed: 11429`, and
`game_index: 29` match the blind batch. V9 therefore preserves later
Warp casts whenever the decision root holds or has active Blood Sun;
the V9 guard remains default off pending references and blind measurements.
The V5 seed-11400 30-game pair completed. Work rose
31,761,040→31,983,180 charged units (+0.70%); the loss-penalized mean
worsened 6.5667→6.6000. Seed 11428 improved from unwon to T7 but added
280,208 units; seed 11429 delayed T4→T7 despite saving 90,745 units.
The rule as screened has neither a cost-gate case nor acceptable quality.
V9 is a targeted repair of that visible delay, not an adopted prune.
The frozen V9 binary passed all 12 saved first-winning-turn handoffs. A
correct one-game two-head batch replay of seed 11429 changed the older
Warp-prune arm's T7 back to the control's T4 at the control's 329,360
charged units, confirming the visible setup regression is repaired. Because
the unguarded 30-game rule increased charged work by 0.70%, V9 remains a
quality repair without a demonstrated cost-gate case; a fresh cost screen
would be required before adoption.

The separate V8 low-mana Grim trial broadens the missing-Sun/no-big-land
setup condition beyond two held Grims. It requires a visible red source,
no held Sun, Revelation, or Machinations, no active Fastbond, and a turn-mana
estimate below eight; higher-mana immediate Time Warp routes stay open.
The trial is default off. Its frozen Release binary passed all 12 saved
first-winning-turn handoffs, and a disjoint seed-11900 paired blind
30-game screen finished with full bottoming. All 30 win turns and the played
digest matched exactly; charged work fell only 28,682,782→28,611,545 units
(−0.25%). This rule alone has no useful admission-gate headroom and stays
scratch-only.

V10 is a separate default-off trial that removes Grim Tutor and Diabolic
Revelation casts first drawn in a later hypothetical credited round when the
decision root has no tutor and no Blood Sun in hand or active. The current
round, including granted extra turns, stays complete. This targets
speculative future-tutor branches that the visible hand cannot yet play,
while preserving seed 11429's held-Sun setup. Its frozen Release binary
passed all 12 saved first-winning-turn references. A disjoint seed-12300
paired 30-game blind cost and quality screen finished with full bottoming.
All win turns and the played digest matched; charged work fell
22,037,398→20,360,224 units (−7.61%). This is a material speculative
branch saving, but one 30-game set is too small to establish quality. A
disjoint seed-12700 paired 100-game holdout has now completed. Both arms won
76/100 with identical per-game win turns and loss-penalized mean 6.34;
charged work fell 69,374,499→65,876,600 units (−5.04%). Three played
digests changed (indices 7, 34, 89) without changing win turns; they need
trace review. V7's separate 100-game holdout had four later wins, so the
conditional V7+V10 combined screen will not run as originally planned. V10
remains default off pending the digest review and a broader quality/gate
check.

### City of Brass over a small land under Sun (2026-11-25)

A default-off current-decision-turn trial suppresses playing Blooming Marsh,
Copperline Gorge, or Overgrown Tomb under an active Blood Sun when a playable
City of Brass is held. City enters untapped under Sun, makes any colour, and
its tap-damage trigger is suppressed; filter lands, Karoos, Scorched Ruins,
and Lotuses remain available. All 12 saved first-winning-turn handoffs match.
A fresh same-binary blind two-head 30-game pair (seed 8100, full bottoming)
had no later wins: seed 8100/index 0 improved T5→T4 and seed 8113/index 13
improved from unwon by T8 to T7. The mean moved 6.4667→6.3667, but charged
work only fell 15,734,691→15,710,813 units (−0.15%). This is a possible
quality improvement with negligible gate impact; it remains default off
pending a broader quality screen. A direct blind trace of seed 8100 kept
the same mulligan and made the same plays through T2. On T3 the trial played
its held City after casting Sun, while control held it. The extra mana
opened a stronger T4 Revelation chain and the trial won in that credited
round rather than T5. Seed 8113 also kept the same mulligan and drew the
same cards through T6. Its first divergence was on T3 after Sun was active:
control played Copperline Gorge, while the trial played City of Brass. The
trial converted its T6 Revelation into a T7 win; control stayed unwon by T8.
Both gains begin with visible land-sequencing choices, not a changed draw.
A fresh 100-game two-head holdout (seed 8500) found a counterexample:
seed 8556/index 56 delayed T5→T6, while every other win turn matched.
Work fell 69,824,343→69,027,040 charged units (−1.14%), and the mean
worsened 6.10→6.11. A direct blind trace found the first difference in
full-search bottoming: both arms kept the same five-card mulligan attempt,
but control bottomed Time Warp and Burgeoning, retaining Blooming Marsh,
while the prune bottomed Blooming Marsh and Burgeoning, retaining Time
Warp. The played games then began with Marsh versus City and won T5 versus
T6. The current-turn City restriction changed the bottomer's valuation of
land supply before any in-game active-Sun land choice. The good control
bottom remains legal under the prune, but the actual full-search bottomer
chose the worse five-card hand. The rule remains default off.

### Pre-Sun setup holdout and revised priority (2026-11-26)

The V7 combined Lotus tutor route, Grim Sun-first guards, and double-Revelation
guard completed its disjoint seed-12500 100-game full-bottoming holdout. Charged
work fell 60,520,285→57,620,935 units (−4.79%) and the loss-penalized mean
improved 6.33→6.26, but four games won later (12505, 12516, 12542, 12589).
In the 12589 ablation, the route-only arm improved control T8 to T6, while
the combined arm stayed unwon through T8. The combined arm
remains default off pending classification of all delayed games. In seed 12516,
the route-only arm tutored Blood Sun on T3 and cast it on T4, one turn earlier
than control. The earlier tutor shuffled the library, changing later draws;
control then drew into a T6 Revelation chain while route-only won T8. That
outcome alone cannot establish that a player without future-draw information
should delay Blood Sun. Seed 12505 (from a prior focused screen) had a
different failure: the Sun-first arm passed on T2 with two Grim Tutors and
Fastbond, while control tutored Scorched Ruins on T2, Revelation on T3, then
Revelation fetched and cast Blood Sun on T4. This is a search valuation gap
that a target prune alone does not repair.

The next default-off trials implement the owner's visible-resource priority:
when Blood Sun is missing, Grim Tutor's target is Sun (with a currently
castable Time Warp and a high-mana hard-cast route left available), and a
Diabolic Revelation package must include Sun if it is searchable. When Sun
is already held and payable, casting it is the leading setup action. A
separate Lotus sacrifice trial first minimizes mana lost, then preserves
{B}{B}{R} and {G}; the prior B13 ordering kept Karoos first. These are
quality hypotheses until reference and blind full-search screens finish.
The rare no-Sun Eldrazi route remains an exception to investigate, not a
reason to let speculative future Blood Sun draws dominate ordinary setup.

### Paired Machinations and Grim Tutor trial (2026-11-26)

When both tutors are held and Blood Sun is missing, a default-off trial
restricts Machinations' transmute target to Sun and removes plans that cast
Grim Tutor before Machinations has fetched Sun. It leaves the continuation
Machinations → Sun → Grim available when the fetched Sun cannot yet be cast.
When the combined transmute and Sun cost is payable, the complete
Machinations → Sun → cast Sun plan gets priority over stopping after the
transmute. The trial passed all 12 saved first-winning-turn handoffs, but a
same-binary blind 100-game pair (seed 12900, full play-search bottoming)
increased charged work 78,719,027→79,945,484 units (+1.56%). Seed 12933
improved T5→T4, while seed 12969 went from T8 to unwon by T8; all other
win turns matched. In 12969 the trial fetched Sun on T5, then on T6 used
its three untapped lands for Grim Tutor instead of casting the payable Sun.
The paired prune therefore remains default off while this visible
continuation is repaired and rescreened.

A separate default-off rule requiring every plan to cast a held, payable
Sun failed a blind 30-game screen (seed 13000). Charged work rose
28,975,524→29,313,500 (+1.17%); seed 13006 delayed T5→T6, seed 13010
delayed T3→T5, seed 13018 lost its T8 win, and seed 13026 improved T8→T7.
In 13006, the rule changed the full-search mulligan bottom: the control
kept Overgrown Tomb and made a productive T1 Burgeoning play, whereas the
trial bottomed the land. The broad rule fails this free-bottoming screen; a narrower trial
limited to a held Grim after Machinations has gone to the graveyard is
being built and tested, with rollout isolation to avoid speculative
bottoming changes.

The two delayed seeds have now been traced and compared with both observed
bottom choices forced in both arms. In seed 13006, control bottoms Time Warp
and keeps Overgrown Tomb, enabling a T1 Tomb → Burgeoning start. The trial
bottoms Tomb and cannot play a land or spell on T1 or T2. With either bottom
fixed, the two held-Sun rule settings have identical played traces and win
turns (the forced control-bottom replay wins T4 in both arms; the forced
trial-bottom replay wins T6 in both). In seed 13010, control bottoms Emrakul
and keeps Lotus Field; after a T2 Sun, the Lotus supplies the T3 Revelation
chain. The trial bottoms Lotus and keeps Emrakul, reaches the chain later,
and wins T5. With either bottom fixed, the two arms again have identical
played traces and win turns (T3 with the control bottom, T5 with the trial
bottom). Thus these two delays are bottomer-choice interactions, not an
in-play prohibition of a required action. The T8 loss still needs its
complete trace and matching fixed-hand replay.

The fallback lookahead bottomer normally evaluates each bottom against the
real future library, but these screens use `MTG_SEARCH_BLIND_UNKNOWN=1`.
`RolloutWinTurnFrom` blinds the library before *each* bottoming trial game
under that flag, so the changed bottoms here cannot be classified as
clairvoyant from the default bottomer mode alone. We have not changed
bottoming settings for the deck or the gate. The fixed-hand comparisons
above isolate the play rule from bottomer ranking changes.
An exact `--trace` of seed 13010 at the shipped d5/b20 play settings shows
the score inversion: control's bottomer estimates Emrakul-bottom at T7
and Lotus-bottom at T8, while the broad held-Sun arm estimates
Emrakul-bottom as unwon by T8 and Lotus-bottom at T8. The latter therefore
chooses the Lotus bottom. With the Emrakul bottom forced, both arms
actually win T3. This is a bottomer rollout/search valuation miss for the
good hand under the broad rule, even though the rule leaves that hand's
real-game play trace unchanged.
Seed 13006's bottomer scores also invert: control rates Time-Warp-bottom
T5 and Tomb-bottom unwon by T8, while the broad rule rates
Time-Warp-bottom unwon by T8 and Tomb-bottom T5. In the fixed-hand
replays, both arms play the Time-Warp-bottom hand identically and win T4.
These scores come from blinded sampled trial games, so they diagnose the
bottomer's policy evaluation rather than an actual future-draw advantage.

Seed 13018 is a distinct in-play failure. Both arms mulligan twice, bottom
the same Scorched Ruins and Graven Cairns, and play identically through T5.
Control casts Diabolic Revelation for X=1 on T6, fetches Blood Sun, casts
it on T7, and wins T8. The broad-rule arm passes on T6, draws Sun on T7,
casts it, but remains unwon by T8. Forcing the shared bottom choices in
both arms reproduces T8 versus unwon (153,046 versus 182,066 charged
units), so this failure survives hand locking. The broad held-Sun check
cannot fire at the actual T6 root because Sun is absent from hand there;
its effect must enter the search of a continuation after Revelation fetches
Sun. The full-search trace shows both arms forecast a T8 win from the T6
root at searched depth 1, but control commits Revelation(x1) after 14,663
charged search units while the broad-rule arm commits pass after 55,510.
This is a changed search/tie-break under the future held-Sun restriction,
not a forced change to a legal T6 action. A default-off root-held guard is
being screened: the held-Sun restriction applies only if Sun was already
in the current decision root's hand, so the T6 Revelation search is not
altered by hypothetical post-tutor states.
The trial's real T7 draw happened to be Blood Sun, but that card was
unknown to the blinded T6 search; passing did not guarantee the setup.
The root-held guard's frozen v17 binary restored seed 13018's exact T8
played trace with the shared opening hand forced: without the guard,
the broad rule stayed unwon (182,066 units); with it, T8 returned
(152,999 units). The free-bottoming regression cases and references are
being screened next. This confirms the specific T6 failure mechanism;
the broader rule is still experimental.
In the ongoing free-bottoming focused screen, the root-held guard restores
seed 13010's Emrakul bottom and T3 win, while seed 13006 still chooses the
Tomb bottom and wins T6. The latter remains a rollout-ranking problem even
though both rule settings play either forced hand identically.
That five-game screen has completed: seed 13018 again has the exact
control T8 played digest with free bottoming (3,608,122 charged units),
and seeds 12969, 12933, and 13010 win T8, T5, and T3 respectively.
Seed 13006 is the sole remaining delay in this focused set. A disjoint
30-game full-bottoming pair and all 12 saved first-winning-turn handoffs
are now running for the guarded trial.
The 12 handoffs have completed: every reference still finds the win on its
recorded first winning turn. The 30-game pair remains in progress.

For the root-held v17 trial, both observed bottom choices were also forced
in both arms, using the same binary and blind search. In seed 13006,
bottoming Time Warp wins T4 in both arms with the identical played digest;
bottoming Overgrown Tomb wins T6 in both with the identical played digest.
In seed 13010, bottoming Emrakul wins T3 in both with the identical played
digest; bottoming Lotus Field wins T5 in both with the identical played
digest. The root guard has not changed either fixed hand's play outcome;
its remaining seed 13006 free-bottoming delay is the change in which hand
the bottomer prefers. Seed 13018 already had identical bottomed cards in
the two free arms; its forced-hand replay above covers that distinct loss.

The disjoint 30-game v17 root-held screen (seed 13600, blind search, full
play-search bottoming) finished: charged work fell 23,669,517 → 22,113,401
units (−6.57%), and wins by T8 rose 24 → 26. Four win turns changed:
13605 unwon→T5, 13618 T5→T4, 13626 unwon→T6, and 13617 T6→T7.
Seed 13617 needs a mechanical trace before the rule can be considered for
adoption. These results do not cure the earlier seed 13006 bottoming delay.

The paired-tutor continuation trial exposed another actual fixed-hand
failure. In seed 12933, the paired-only rule picks bottoming Diabolic
Revelation and wins T4; the additional guarded held-Sun restriction picks
bottoming Rakdos Carnarium and wins T5. Forcing both bottom choices under
control, paired-only, and paired-plus-guarded confirms that the
Revelation-bottom hand wins T4 in control and paired-only, but is delayed
to T7 by the guarded held-Sun restriction. The Carnarium-bottom hand wins
T5 in all three with the same played digest. The turn-by-turn trace splits
on T3: control and paired-only cast Grim Tutor for Scorched Ruins and
still cast Sun on T3; the guarded continuation casts Sun first and leaves
Grim uncast. The former makes enough mana for a T4 Revelation chain,
whereas the latter wins T7. The continuation rule cannot be adopted on
this evidence.

Seed 13617 also uses the same mulligan and the same two bottomed cards in
both v17 arms (Golgari Rot Farm #34 and Lotus Vale #45). They match through
T3, including Machinations fetching Blood Sun. On T4, control spends its
mana on Grim Tutor for Scorched Ruins and casts Sun on T5, then wins T6.
The root-held trial instead casts Sun on T4, draws Lotus Vale, uses a
Revelation for three Ruins on T5, and wins T7. Thus its one-turn loss is a
fixed-hand play decision, not a changed mulligan. The T4 tutor supplies
mana the hand lacks; the hand already holds Revelation for its follow-up.
It also changes the cantrip draw after Sun, so the precise size of the
observed win-turn gain may depend on that draw. A narrower exception for
Grim Tutor finding a missing high-mana land is being tested before calling
the root-held rule viable.

The first same-turn exception trial (frozen v18) did not restore seed 12933:
the Revelation-bottom hand still wins T7 with the guarded continuation,
and seed 12969 remains T8. The check asked whether the board at the start
of T3 could pay Grim Tutor plus Sun together. At that point only two
Rakdos Carnariums are on the battlefield; the winning line uses the
active Exploration to play Copperline Gorge and City of Brass before
paying both spells. A root-board bill check therefore misses the route.
The next trial allows the big-land tutor when no big land is already held,
even if the two-spell bill is not payable before this turn's land plays.
This preserves seed 12969's Sun-first requirement: that hand already
holds multiple Scorched Ruins and a Lotus, so its Grim→another Ruins
line has no comparable missing-mana justification.

The revised missing-big-land exception (frozen v19 binary SHA-256
`a1639973d96907ccafa892bfe5db22ce3a18354f835ef6b8a0efdb4c69aa5b3e`)
restores the seed-12933 Revelation-bottom hand's exact T4 control digest,
keeps its Carnarium-bottom hand at T5, and keeps seed 12969 at T8. Seed
13617 also returns to T6: it tutors Scorched Ruins on T4 and casts Sun
on T5 as control did. This repairs the two known fixed-hand delays of
the guarded continuation in the focused screen. All 12 saved first-win-
turn reference handoffs pass with the paired-tutor rule, the guarded
held-Sun rule, and both tutor exceptions active. A fresh 30-game blind
full-bottoming pair is running; neither the paired rule nor the held-Sun
rule is adopted yet.

The v19 build also reran both bottom choices for seeds 13006 and 13010
under both held-Sun rule settings. All four matched their cross-arm played
digests and win turns: 13006 Time-Warp-bottom T4 and Tomb-bottom T6;
13010 Emrakul-bottom T3 and Lotus-Field-bottom T5. The exception does not
introduce a fixed-hand delay in these known mulligan cases. Any free-run
difference in those cases is still bottomer ranking rather than a change
to how either kept hand plays.

The v19 free-bottoming five-seed check now finishes 12969 T8, 12933 T5,
13006 T5, 13010 T3, and 13018 T8. In particular the earlier 13006 T6
bottoming delay is repaired, while 12933 still prefers the T5 Carnarium-
bottom hand over its forced T4 Revelation-bottom hand.

The first disjoint v19 paired-tutor-plus-guarded-Sun blind 30-game set
(seed 13800, full bottoming) matched every control win turn and played
digest. It used 20,687,888 → 20,680,354 charged units (−0.04%), too little
for the 3× Hinata cost gate. The 12 historical first-win-turn handoffs all
pass without blind search. With blind search, 10/12 pass: seeds 2 and 5
win one turn late (T5→T6 and T3→T4 respectively). Seed 5's blind T3→T4
miss is also present with both trial rules disabled on the same v19 binary.
The human first-turn lines use visible Revelation packages; a new narrow
go-off-front trial will test those missing package shapes directly.

A separate 100-game fixed keep-seven screen of the earlier v17 root-held
rule isolated played-game quality without bottomer choice: wins by T8
matched 79/100, charged work rose 13,885,977 → 13,912,701 units (+0.19%),
and seeds 13427 and 13446 improved T7→T5 and T7→T6 while 13462 and 13489
delayed T6→T8 and T6→T7. Both delayed hands are being replayed with the
v19 mana-land exception and traced before drawing a conclusion. Keep-seven
is a diagnostic slice, not the deck's normal mulligan distribution.

The two blind first-win-turn misses reveal a specific go-off front gap.
Seed 5's first T3 main phase has active Sun, two Explorations, Time Warp
held, and a City land drop; the human's X=3 package is replacement
Revelation, Lotus Vale, and Scorched Ruins. Both v19 control and trial
blind searches instead cast the held Warp before Revelation and win T4.
Seed 2's T5 main phase has active Sun, one active and one held Exploration,
and enough mana for X=6; the human package is replacement Revelation, two
Lotuses, two Ruins, and Warp, leading to a T5 win. The existing go-off
rank recognizes a fetched Exploration/two-Lotus bridge or an active
Fastbond bridge, but neither of these visible-role shapes. A default-off
trial promotes those two exact package shapes into Revelation's first
wave and into the go-off order, with normal cast/payment verification
unchanged. The blind handoffs are its first gate; broader quality and
cost screens follow only if it recovers them.

The v19 focused replays of the two fixed keep-seven delays still lose the
same turns. Seed 13462 (identical keep seven) is T6 control versus T8 trial:
both hold Blood Sun, but with only one Copperline Gorge on T2 the trial
passes instead of playing its second Gorge. Sun cannot be cast on that
board; the root-held rule is affecting a searched future turn. Restricting
it to the decision's current turn is the next test. Seed 13489 (also the
identical keep seven) is T6 control versus T7 trial: on T3 control plays
Blooming Marsh and uses Grim Tutor for Fastbond, then casts Sun and deploys
the held lands on T4; trial only plays Marsh on T3. The big-land tutor
exception does not cover that missing land-drop enabler. A narrow
Grim→Fastbond exception is needed before the broad held-Sun rule can be
adopted.

The v19 broad root-held Sun rule with the missing-big-land exception on
the same seed-13600 blind 30-game set matched all control win turns or
improved them: 13605 unwon→T5, 13618 T5→T4, and 13626 unwon→T6.
Seed 13617's T6 win returned. Charged work fell 23,669,517 → 22,186,853
units (−6.26%). This fixes the v17 set's one delay but does not override
the two fixed keep-seven losses above, so the broad rule remains a trial.

The first visible-role go-off front trial (frozen v20) did not recover
either blind reference: seeds 2 and 5 still finish T6 and T4. A root
candidate/score trace is in progress to distinguish package admission
from search valuation. The actual first-winning-turn package remains
fully visible in each reference, so these are not dismissed as hidden-
draw wins.

The v22 print-only root dump resolves the admission question. At seed 5's
first T3 decision, the X=3 replacement-Revelation/Lotus/Ruins package is
the first root plan, but its nested breakpoint continuation scores a T4
win. At seed 2's first T5 decision, the X=6 replacement/two-Lotus/two-
Ruins/Warp package is also offered near the front but its nested
continuation scores no win by T8. In contrast, handing the shipped search
the exact board *after* the human's first Revelation wins T3 and T5.
The after-Revelation handoffs also won on those same turns under each of
eight blind search salts (the real replay draw sequence is fixed across
salts). This supports a nested-continuation search gap; the visible front
alone cannot repair it. The seed-5 nested trace diverts into transmuting
Dimir Machinations for Grim Tutor after fetching lands, leaving Time Warp
uncast, whereas the standalone search plays the lands and casts Warp.

Forcing the searched second main globally recovers both initial handoffs
(seed 5 T3, seed 2 T5). This suggests a specific model gap: the first-main
plan is constructed before Revelation fetches lands, so its cast list cannot
include Time Warp funded by those new lands. The v23 default-off trial gave
only these two visible package shapes a searched second-main continuation
while scoring the root candidate. It failed: seed 5 still won T4 and seed 2
slipped to T7. Seed 5's root dump did score a T3 continuation, but the real
executor did not open a second main, so its search and execution disagreed.
The v24 trial instead uses the existing provider-owned second-main hook,
whose state predicate both search and executor read. It opens only after a
spell has been cast with Sun active, a held replacement Revelation and Warp,
an active land-drop engine, and at least five untapped/floating mana. This
missed both handoffs (seed 5 T4, seed 2 T6). The global-second-main game
trace explains the failed guard: seed 5 casts Revelation in main one with
no mana left, then plays fetched Lotus Field and Scorched Ruins in main two
to fund Warp. Five mana cannot be required *before* those land drops. A
revision will count the open drops and fetched high-mana lands in hand and
still use the provider hook so search and execution agree. No second-main
variant is adopted.

The v25 correction counts open land drops and fetched Lotus/Ruins mana in
that shared second-main predicate. Frozen trial binary SHA-256
`333a943b5d957247bb83f40edd0f7215fde48a45c5abcd5b6f3356f52516e76f`
recovers both previously missing **blind initial handoffs**: seed 5 wins T3
and seed 2 wins T5 with the reference's first-turn board handed to search.
The complete 12-reference sweep is not yet clean: blind seed 3 delays
T4→T5 and seed 8 delays T7→T8 (seed 8 also delays without blind search).
Same-binary, same-board, same-search comparisons with the second-main
hook off restore seed 3 T4 and seed 8 T7. These are actual hook-induced
regressions, not mulligan differences. Traces are being inspected before
narrowing the condition or accepting any trial. The rule remains off.

The v26 refinement opens the shared second main only with an Exploration
already on the battlefield from an earlier turn, no active Fastbond, and
only on the decision root's turn inside search. This follows the actual
mechanism: seed 3's active Fastbond can play its fetched lands in main one;
seed 8 has no active land-drop engine and its earlier line fetches
Fastbond. Frozen binary SHA-256
`0fa3a3c683fc030fd8edec4ef1951d78f36237972a6651fb048354c7c2420d73`
matches **all 12 blind** first-winning-turn handoffs and **all 12 ordinary**
handoffs at the reference turn. In particular seeds 2/5 retain their
first-turn wins and seeds 3/8 return to T4/T7. The rule remains a trial
until its full-search fixed-hand and charged-work comparisons finish.

The first v26 focused eight-hand pair found a serious counterexample, so
this trial is not ready. Seven forced hands kept identical win turns and
played digests across same-binary arms. In seed 13010 with **Lotus Field
bottomed** (`force_mulligan=1:43`), the hook-off arm wins T5 whereas the
hook-on arm has no win by T8 (batch sentinel T9); charged units grow
55,571→90,659 for that exact hand. The other 13010 bottom choice
(Emrakul bottomed, `1:26`) stays T3 in both. This is why both bottom
choices were tested. The full eight-hand totals are 2,235,852 and
2,270,942 charged units with the hook off/on, but that small cost delta
cannot justify the win loss. Game traces are being collected to isolate
the mechanical divergence before another revision; no 30-game cost
screen will run until this is repaired.

The seed-13010 fixed-hand trace gives the precise failure. At the start
of T4 the hand already contains Emrakul. Without the second-main bridge,
search plays Overgrown Tomb, casts Revelation X6 for Fastbond plus two
Lotus Fields and three Ruins, casts the pieces and Emrakul that turn, and
wins T5. The bridge arm instead casts Revelation X5 for a replacement
Revelation, Exploration, two Fields and Warp, then plays the Fields and
Warp in main two. Its extra turn spends mana on a second Revelation but
cannot cast Emrakul; the game remains unwon through T8. The error is a
package choice driven by the bridge, not a bottoming change or
clairvoyance. A v27 trial excludes this bridge when Emrakul is held,
leaving direct same-turn mana packages to compete normally.

The frozen v27 binary SHA-256 is
`c829b53dcceca753dfcc4ceaa4c16c39026aac4d414d8ff93af519eb4df1c4dc`.
Its first exact repeat of seed 13010 with Lotus Field bottomed restores the
T5 win, identical played digest `43d353abb10f8bf6`, and 55,571 charged
units. All 12 blind and all 12 ordinary first-winning-turn handoffs still
match. The full focused eight-hand same-binary comparison is running before
the wider screen.

The full v27 focused eight-hand pair has finished. All eight fixed kept
hands have identical win turns and played digests with the hook off/on,
including both seed-13010 bottoms (Emrakul-bottom T3 and Lotus-bottom T5),
both seed-13006 bottoms (T4/T6), and both seed-12933 bottoms (T4/T5).
Charged-work totals are 2,235,852 off and 2,235,854 on. A same-binary
30-game blind full-bottoming pair followed before considering adoption.

That same-binary pair finished: all 30 win turns **and played digests**
match, with loss-penalized average 6.40 in both arms. Charged work was
23,669,517 off versus 23,669,553 on (36 more units, about 0.00015%).
Process CPU was 1,031,649 versus 1,050,266 ms, but other work ran on the
box during the pair, so this is not a clean CPU speed claim. The trial
fixes the two specific blind go-off misses with no meaningful cost
headroom; the deck remains above the 3× Hinata bar. A separate disjoint
quality holdout should precede shipping it as a default-on heuristic.

A disjoint 100-game blind holdout (seed 13700, 30 life, two heads,
depth 5/budget 20, full play-search bottoming) is running as two
same-binary, single-worker resumable jobs with the v27 second-main hook
off/on. It will compare every per-game win turn and digest before any
default-on adoption; the 30-game screen alone is not treated as broad
quality proof. The partial records are under
`future_cast_no_tutor/rev_m2_v27_blind100_arm{0,1}_logs/` in scratch.
The minimal v27 implementation is staged in the main `bloodsun-analysis`
checkout behind two default-off flags,
`MTG_BLOODSUN_REV_VISIBLE_BRIDGES` and
`MTG_BLOODSUN_REV_M2_AFTER_CAST`. It excludes the unrelated scratch
experiments; the checkout is being built and exact handoffs will verify
the port before either flag changes default.

The two originally missing initial handoffs also passed an eight-salt
blind-search sweep each under v27: seed 2 wins T5 and seed 5 wins T3 for
all salts 1–8. The real replay draws are held fixed while the search's
unseen-card shuffle varies; this checks search robustness, not the odds
of drawing those hands naturally. Results are in
`future_cast_no_tutor/rev_m2_v27_salts.json` in the scratch checkout.

The main-checkout Release build now also wins the blind initial handoffs
for seed 2 on T5 and seed 5 on T3 with both v27 flags enabled. In the
running disjoint 100-game holdout, seed 13726 has the first changed played
digest while both arms still win T5 with the same kept seven and draws.
An exact one-game trace finds the first changed decision in T5 main one:
both fetch the same X5 Revelation/Exploration/two-Field/Warp package.
Control plays Scorched Ruins first and casts Warp in main one; the hook arm
plays Rakdos Carnarium first, opens main two after Revelation, then plays
the fetched Fields and casts Warp there. This is a visible alternate line
enabled by the new hook, not a mulligan or hidden-draw effect. The larger
holdout remains in progress, and its win-turn check is the adoption gate.

The rebuilt main checkout also completed the same eight fixed-hand paired
batch as the scratch v27 binary. All eight win turns and played digests
match between hook-off and hook-on arms, including both forced bottoms of
seed 13010 (Emrakul-bottom T3; Lotus-Field-bottom T5), seed 13006
(T4/T6), and seed 12933 (T4/T5). Charged work is 2,235,852 versus
2,235,854 units, exactly the scratch pair's totals. Thus the minimal port
did not reintroduce the known fixed-hand regression.

The rebuilt main checkout also passed the complete **12/12 blind**
first-winning-turn handoff sweep with both v27 flags on. Seed 2 matched
T5, seed 5 matched T3, and the other ten matched their recorded first
winning turns. This and the eight-hand pair verify the port; the disjoint
100-game quality holdout is still running before default-on adoption.

A second heavy holdout game, seed 13718/index 18, reproduced its T7 result
and 2,972,817 charged units in a correctly indexed census replay. Its 223
decision roots had zero contended rows. Full-search bottoming trials used
2,852,830 units (96.0%); within those trials, breakpoint variants used
861,475 units (30.2%), extra-turn casts 646,316 (22.7%), ordinary
casts/lands/pass 636,154 (22.3%), Revelation packages 425,349 (14.9%),
and named tutor casts 172,701 (6.1%). Speculative nest depth 2+ held
1,780,114 units (59.9% of the whole game). The largest root alone cost
239,803 units and scored 180,141 candidates on a T2 board with City of
Brass and Exploration, holding Revelation, Machinations, Time Warp and a
Blooming Marsh but no Sun. Other expensive T1–T3 trial roots held either
Revelation plus Warp or Blood Sun plus big lands. This independently
confirms the prior tail game's deeper extra-turn/breakpoint/package cost
mix; it does not isolate a safe card prune by itself. Node-kind attribution
and the census are under `future_cast_no_tutor/rev_m2_v27_heavy_13718.*`.

The largest completed holdout game so far is seed 13759/index 59: both
same-binary arms win T6 with the same digest and **4,236,350 charged
units**. A correctly indexed replay reproduced those units and had 253
decision roots with zero contended rows. Bottoming trials consumed
4,159,839 units (98.2%). Their branch attribution is ordinary
casts/lands/pass 1,524,646 units (36.7%), extra-turn casts 1,078,357
(25.9%), Revelation package casts 803,472 (19.3%), breakpoint variants
368,503 (8.9%), and named tutors 147,373 (3.5%). The largest root used
451,196 units / 447,292 scored candidates on a T6 board with five lands
and two Burgeonings, holding Blood Sun, Revelation, Field, Vale and Ruins.
Two T3 bottoming-trial roots each reached about 450,000 units while
holding Revelation, two big lands and Ulamog before Sun was active. The
played game itself kept four cards after three mulligans, fetched and cast
Sun on T3–T4, then chained two Revelations into a T6 Emrakul win. These
costly roots belong to full play search from trial hands, not a special
bottoming depth. The census and node-kind output are under
`future_cast_no_tutor/rev_m2_v27_heavy_13759.*`.

The running 100-game pair isolates the second-main hook with the visible
package front enabled in both arms. To test the **combined** v27 proposal
against current behavior, a third same-binary arm has started on the same
seed-13700 manifest with both new flags off. The main checkout's eight-hand
manifest is also being replayed with both flags off. No flag will become
default on from the isolated hook pair alone.

That main-checkout eight-hand baseline finished. With **both** v27 flags
off versus both on, every fixed hand has the same win turn and played
digest, including the two seed-13010 bottoms; charged units are
2,235,852 versus 2,235,854. The combined proposal therefore preserves
all known sensitive fixed hands. The disjoint full-bottoming baseline arm
continues to test new hands.

The main-checkout **both-flags-off** blind first-winning-turn sweep matched
10/12 references: seed 2 slipped T5→T6 and seed 5 T3→T4; all other ten
matched. The same binary with both flags on matched 12/12, so the combined
change repairs precisely those two first-turn go-off misses under the
reference's fixed visible boards and blind search. This is independent of
the ongoing new-hand holdout.

The disjoint seed-13700 **isolated second-main** 100-game full-bottoming
pair has finished. With visible package fronts enabled in both arms, hook
off/on had identical win turns in all 100 games, the same loss-penalized
mean 6.17, and 79,701,334 versus 79,814,167 charged units (+0.14%). Three
played digests changed: seed 13726 T5→T5 (traced above), seed 13792 T5→T5,
and seed 13794 T7→T7. Exact traces for the latter two are queued; the
independent both-flags-off baseline is still running before combined
default-on adoption. Process CPU times are not used as a speed claim under
host contention.

Seed 13794's exact hook-off/on trace has now been compared. Both arms keep
the same five cards after two mulligans, draw the same cards, and fetch the
same X5 Revelation/Exploration/two-Field/Warp package on T7. Hook-off plays
a fetched Field and casts Warp in main one; hook-on casts Exploration after
Revelation, opens main two, plays both Fields and casts Warp there. Both
then use a T7 extra-turn X11 Revelation into the same Emrakul win. The
changed digest is a visible sequencing alternative, not a delayed win or
a clairvoyant draw. Seed 13792 also keeps the same seven and draws the
same cards in both arms. At T5, hook-off chooses Revelation X7 for a
replacement, Emrakul, Fastbond, two Fields and two Ruins, casts Warp in
main one, then chains into Emrakul. Hook-on chooses a smaller X3
replacement/Field/Ruins package, uses the shared second main to play the
fetched lands and cast its already-held Warp, then uses X11 on the extra
turn for Emrakul and the remaining mana. Both win T5 with the same draws.
The X3 branch is the intended visible bridge, not clairvoyance; it costs
more search work in this hand (38,695→87,427 units).

The package-front seed 13753 was traced with the second-main hook off in
both arms. Both keep the same six cards after one mulligan, draw the same
cards, and first fetch the same X5 replacement/Exploration/Field/Vale/Warp
package on T5. The front changes their second Revelation X3 from
Vale/two Ruins to replacement Revelation/Vale/Ruins. It then uses that
replacement for X8 on the extra turn and casts Emrakul; the baseline
uses its larger mana package and the already-present attacker. Both win
T5. This is a visible package choice, not a mulligan or hidden-draw
change. The independent combined baseline remains in progress.

The disjoint **combined** seed-13700 100-game blind full-bottoming screen
has now finished against the same-binary both-flags-off baseline. Every
win turn matches, including 85 wins by T8 in each arm and the same
loss-penalized mean 6.17. Four same-turn played digests differ: seed 13726
uses a main-two Warp bridge; seed 13753 uses a replacement Revelation in
its second package; seeds 13792 and 13794 use the main-two bridges traced
above. All four keep the same opening hand and draws as their control;
none is a hidden-draw explanation or a delayed win. Charged work is
79,698,519 baseline versus 79,814,167 combined (+0.15%). The main
checkout now defaults both `MTG_BLOODSUN_REV_VISIBLE_BRIDGES` and
`MTG_BLOODSUN_REV_M2_AFTER_CAST` on. This is a quality fix for the two
saved first-winning-turn misses, not a cost-gate improvement; the 3×
Hinata admission bar remains unmet. The default-on rebuild and exact
checks are running before finalizing this adoption.

The default-on Release rebuild succeeded. Without either v27 environment
override, the rebuilt main checkout matched **12/12 blind** saved
first-winning-turn handoffs and all eight fixed-hand win turns and played
digests, including both seed-13010 bottom choices. The eight hands charged
2,235,854 units, exactly the prior flags-on arm. `git diff --check` is
clean. The repository smoke regression is running as the final cross-deck
check.

The running v27 control 30-game row has exposed a new tail case:
seed 13616/index 16 is a T8 win costing 3,291,725 charged units. A
correctly indexed one-game replay with `MTG_TURN_CENSUS` reproduced both
the T8 digest and exact unit count, with 197 decision roots and zero
contended census rows. **97.4% of units belong to full-search mulligan
bottoming trials**, but they are the ordinary play search repeated from
trial hands. Turn 6 accounts for 1,215,528 units across 53 roots; turn 3
for 898,950 across 26. The slowest one percent of roots consume 8.5%
of game work, and the slowest five percent consume 37.0%. Candidate
scoring owns 41.5% of all units and 70.3% of the slowest decile; rollout
steps 16.7%, breakpoint waves 16.0%, greedy fallback 12.2%. The
heaviest T6 root costs 281,273 units (15.6 times its local budget),
scores 245,874 candidates, and has a 97.4% continuation-memo hit rate.
There are **zero repeated identical-state roots** in the game, so a
root-level duplicate cache would not remove this cost. No decision
crosses the 25× overrun rollback threshold, and the action-drop audit
is clean. A separate node-kind attribution replay identified which
continuations own those candidate fans.

That attribution replay completed with the same T8 digest and 3,291,725
units. Deeper speculative nodes hold 54.3% of game units; leaf rollouts
hold 27.0%; the played-game search holds the remainder. Within the
deeper nodes, extra-turn casts account for **22.3% of total game units**,
breakpoint continuation variants **18.9%**, ordinary casts/lands/pass
7.7%, Revelation package casts 2.9%, and single-target tutor casts 2.5%.
These are inclusive node attributions, so cutting a package may also
remove its downstream extra-turn work. A prune that only saves package
enumeration while leaving the follow-up search intact cannot address
this game's main cost. The leaf rollout accounts for another 7.4% of
total units under Revelation package casts and 5.1% under breakpoint
variants. The instrumented replay's CPU time is not used as a clean
same-binary timing A/B; the deterministic units match the uninstrumented
one-game and 30-game control observations exactly.

The full node-kind counters for the 3,206,366 bottoming-trial units give a
more specific branch picture (counts overlap when a plan contains several
cards): breakpoint continuation variants 780,210 nodes / 818,281 units;
ordinary casts, lands and pass 789,293 / 778,295; Revelation package casts
176,712 / 333,367; extra-turn casts 30,900 / **859,235**; named tutor casts
309,236 / 286,816. Extra-turn casts cost 27.8 charged units per visit,
versus about one for ordinary and breakpoint nodes. Of the deeper nodes,
270,593 include Ulamog, 355,034 include Grim Tutor, 274,949 include a
Revelation package, 155,163 include Machinations, 40,370 include Emrakul,
and 35,353 include Time Warp. These nonexclusive flags do not prove that
removing one card's branch saves its full count; they identify the
candidate families to inspect. The played game's actual T8 line uses Grim
Tutor for Emrakul on T6 and casts Emrakul on T7; it does not cast Ulamog.

An isolated v28 hypothesis now tests a narrower Ulamog cast prune:
with active Blood Sun, a held Emrakul, and an **exactly payable** Emrakul
cost on the current board, omit an autonomous Ulamog cast. Emrakul gives
the extra turn and flying attack immediately, whereas Ulamog does not;
the exact payment guard avoids treating nominal land mana as castable.
This is default off and has no quality or cost verdict yet. The older
life-only Ulamog prune lost blind wins, so this proposal will be measured
against fixed hands, references and a disjoint blind screen rather than
adopted from the single heavy game's speculative flags.
The v28 Release trial binary is frozen at SHA-256
`4c17879b9f99b3777ac3ad3c330117b3fe5636336ca9ed379f718e9bd175cbb8`;
its first same-binary A/B is the exact seed-13616/index-16 full-bottoming
game, with v27's second-main hook off in both arms so the Ulamog guard is
isolated.

The exact seed-13616 pair finished with the same T8 played digest in
both arms. The guarded arm saved 3,291,725→3,252,114 charged units
(−1.20%) but process CPU rose 160,627→167,065 ms. Since the broad
Ulamog family occupies far more branches than this exact-payable subset,
the guard is too narrow to address the gate, and its exact payment probe
may cost more CPU than it saves. It remains default off; no wider
quality run is warranted for this narrow form. A future refinement would
need a cheap, mechanically justified broader predicate, then fixed-hand
and blind checks against the earlier Ulamog losses.

The v21 held-Sun trial limits the hard rule to the decision root's current
turn and admits Grim Tutor for Fastbond when a held Emrakul and multiple
held lands make extra land drops the missing role. On the four fixed
keep-seven seeds that changed under v17, it keeps one earlier gain
(13446 T7→T6), returns 13427 to its control T7, and repairs both losses
(13462 T6, 13489 T6).
The binary is frozen at SHA-256
`2c9cdd4ce4d21ebfe7eb6252a0a6c55985c20d68d446ceb87bd0cfc8bf06eb40`.
It also retested *both* forced bottom choices on each of 13006 and 13010:
13006 remains T4 versus T6; 13010 remains T3 versus T5. The same trial
keeps 12933 Revelation-bottom T4 and Carnarium-bottom T5, 12969 T8, and
13617 T6. These are fixed-hand play comparisons, so no mulligan ranking
change can mask a delayed line. A blind 30-game screen with
full bottoming finished on seed 13600. The v21 trial used 23,648,330 charged
units; all 30 win turns and played digests match the earlier v19 control
run, which used 23,669,517 units. That is only 0.09% lower across binaries,
and the two changed fixed keep-seven losses were both repaired. The trial
does not make meaningful progress toward the 3× cost gate and remains off.
The v21 same-binary control was run with the scratch checkout's direct-Sun
flag off, so its 23,039,817 units are **not** the comparison for this trial;
the trial used the main branch's adopted direct-Sun setting. A further
same-binary direct-Sun-on control would be needed before claiming a precise
percentage.

An audit of two earlier default-off Revelation big-land cap trials shows why a
simple surplus-land limit is not a useful next gate candidate. The
replacement-Revelation cap kept all 30 win turns and used 28,976,849→
28,959,275 charged units (−0.06%); three same-turn play digests changed. The
variant that also recognized a second Revelation already held kept all 30 win
turns and play digests and used 14,722,807→14,689,968 units (−0.22%). These
were separate same-binary screens with different seed sets, so their totals
cannot be combined. Both savings are too small to move the 3× Hinata gate.
The active follow-up instead tests the larger pre-Sun package fan in the
seed-13759 full-bottoming tail: when Blood Sun is missing and searchable, a
Revelation package must include it. That focused test is pending and will be
checked against blind first-win-turn handoffs before any wider screen.

The default-on v27 main checkout's repository smoke regression finished
**243/243 passed**, with zero searched-depth slowdowns, zero play changes,
and zero depth-0 changes in the per-game audit. Its 17m51s batch makespan
overlapped other heavy Blood Sun work, so it is a correctness result rather
than a wall-speed comparison. Blood Sun is still outside the suite pending
the 3× cost gate. The separate pre-Sun package trial has also
matched all **12/12 blind first-winning-turn handoffs** on the frozen scratch
binary. All **eight** fixed forced hands have exact control win turns and
play digests, including both bottom versions of seeds 13010, 13006, and
12933. However, the trial costs 2,640,445 versus 2,235,854 charged units
on those hands (+18.1%), almost entirely because seed 13617 rises from
1,729,783 to 2,137,333 units with identical play. Its line finds Sun with
Machinations on T4 and wins via Revelation and extra turns on T6; the rule
only changes speculative pre-Sun package searches in earlier decisions.
A per-decision census is running to locate the added work before this rule
is considered for adoption.

The focused seed-13759 same-binary pair has now finished: both arms win T6
with the **same played digest**, but the forced pre-Sun package rule raises
charged work from 4,236,350 to 4,831,383 units (+14.0%). The seed-13617
per-decision census explains its local regression. Across the 107 identical
decision-root state keys, the rule adds only 53,225 units. Seven newly
reached speculative trial roots cost 432,084 units, replacing eight old
trial roots that cost 77,759. The largest new T2 bottoming-trial root has
Revelation and Grim Tutor but no Sun on a Copperline Gorge board; it alone
costs 333,806 units, scores 110,402 candidates, and emits 168,713
Revelation packages. Thus the broad rule redirects a trial continuation
into a much wider search even though the played hand and T6 line are
unchanged. The rule remains off. A separate census on the heavier seed
13759 is checking whether its extra 595,033 units have the same cause.

The seed-13759 census finished at the exact uninstrumented unit totals.
Its largest changed root is an **identical T1 bottoming-trial state** with
City of Brass, Rakdos Carnarium, two Revelations and Ulamog, but no Sun:
10,313→453,031 units. Candidate scoring rises 1,664→438,961 while package
emissions only rise 4,372→9,820. Thus the rule makes the search follow a
vastly wider downstream continuation from that same early hand; it does
not merely pay for more package enumeration. This single root explains
442,718 of the 595,033 added units. A second identical T2 root adds
56,182 units. The next scratch refinement scopes the Sun-package
requirement to Revelation casts in the current decision turn, leaving
later hypothetical packages available. It is default off pending paired
cost and win-line checks.

The earlier V10 future-drawn-tutor prune's three same-win-turn digest
changes in its seed-12700 100-game holdout have now been traced. All three
keep exactly the same mulligans and every drawn card in both arms. Seed
12707 changes a T2 Burgeoning land put and subsequent land sequence but
wins T7 in both; seed 12734 moves a Blooming Marsh play from T6 to T7
and remains unwon by T8 in both; seed 12789 changes T2 land sequencing
and remains unwon in both. These are visible search-choice differences,
not library-order or clairvoyance differences. V10's 5.04% unit saving
on that 100-game holdout is therefore still a candidate for a fresh
same-binary screen with the current v27 go-off fix; it remains off for now.

The current-turn-only Sun-package refinement was rebuilt in the scratch
checkout (frozen SHA-256
`fb54a6360596c7fcb0c220ad2bb17b2dda7c98003d10844886b33f256ab79c5f`).
Its same-binary seed-13617 pair exactly matches the T6 played digest and
1,729,783 charged units in both arms, repairing the broad rule's 407,550
unit regression there. The heavier seed-13759 pair is running to determine
whether this scope offers any positive cost leverage. Separately, V10's
future-drawn-tutor rule is being screened on a fresh disjoint 30-game
full-bottoming blind seed set (13900) with the current go-off fix and the
main checkout's six active Blood Sun flag settings. Its 12 saved
first-winning-turn handoffs are running in parallel in the small-job lane.

V10 on the frozen v29 scratch binary has now matched **12/12 blind** saved
first-winning-turn handoffs, including seeds 2 and 5. A paired replay of
the eight fixed forced hands (both bottom choices for 13010, 13006, and
12933) is running beside the 30-game screen. The v29 binary's separate
root-scoped Sun-package test has reproduced seed 13617's control T6 line
and 1,729,783 units exactly in both arms; the seed-13759 pair is pending.

The scoped Sun-package seed-13759 pair has now also finished. Both arms
match the exact T6 played digest and **4,236,350 units**. Restricting the
rule to the current decision turn avoids the broad rule's cost regression,
but neither focused tail shows any cost saving. It remains off; a wider
screen would spend substantial work without evidence that it helps the
3× gate. The V10 fresh 30-game control arm has finished at 29,663,909
units and loss-penalized mean 6.30; its prune arm is running.

The V10 v29 same-binary eight-hand pair has finished. All eight forced
hands match their control win turns and played digests exactly, including
both bottom versions of each disputed seed. Charged units fall
2,235,854→2,220,814 (−0.67%), entirely from seed 13617's full-bottoming
replay (1,729,783→1,714,743); the other seven hands' units match exactly.
The 30-game prune arm is still the cost and quality decision point.

That fresh seed-13900 V10 30-game pair has now finished on the same v29
binary with all six main-checkout Blood Sun defaults explicitly enabled.
All 30 win turns and played digests are identical; charged work falls
29,663,909→29,322,101 units (−1.15%) and the loss-penalized mean remains
6.30. The smaller saving than V10's older 5.04% holdout makes a disjoint
larger sample important. A prepared seed-14000 100-game blind full-bottoming
pair is running under the shared big-run lock; V10 remains off pending its
per-game quality and cost result.

The 30-game unit distribution is concentrated: 20 games are unchanged,
nine save units, and one costs 28,271 more units with identical play.
Seeds 13919 and 13905 supply 299,719 of the 370,079 gross saved units
(81.0%). This fits a conditional prune that only helps some no-tutor,
no-Sun opening roots; the net saving is 341,808 units after the one
costlier game.

The seed-14000 100-game control arm has completed at 69,182,338 charged
units and loss-penalized mean 6.50. Its same-binary V10 arm is running;
the per-game comparison, not the aggregate alone, will determine whether
the rule can advance.

The seed-14000 100-game pair has finished: V10 cuts charged work
69,182,338→67,095,301 (−3.02%) but is **not yet qualified**. Its
loss-penalized mean stays 6.50 because seed 14003/index 3 delays T7→T8
while seed 14021/index 21 improves from unwon by T8 to T8. Four more
games change played digest without changing win turn (indices 39, 60,
76, 85). The two win-turn movers are being replayed under the correct
30-life, two-head batch setup with blind search. Their opening bottom
choices will then be locked for a fair in-play comparison, and any
different draws classified explicitly. V10 remains default off.

The indexed and forced-bottom replays reproduced both win-turn movers.
Seed 14003 bottoms the same Graven Cairns in both arms; its forced hand
still wins T7 without V10 and T8 with it. The drawn cards match through
the T7 Dimir Machinations. The first visible play difference is T4:
control keeps Overgrown Tomb in hand and later uses Exploration to play
two lands on T6, then a Blooming Marsh before fetching and casting Sun on
T7. The V10 arm plays a land on each of T4, T5, and T6, fetches and casts
Sun on T7, but does not start the held Field/Time Warp chain until T8.
The root already held two Time Warps and Emrakul; withholding future tutor
continuations made early land deployment look better and delayed a real
win, not just a clairvoyant draw. Seed 14021 keeps seven in both arms;
V10 starts a T1 City/Exploration land sequence while control passes,
which changes subsequent draws and produces its T8 gain. That gain does
not erase 14003's visible failure. The next default-off refinement
preserves future tutor casts whenever the decision root already holds
Time Warp, because Warp can carry setup into an extra turn. It is being
built and will retest the fixed loss before another seed screen.

The Time-Warp-root guard compiled in the scratch checkout (frozen binary
SHA-256 `ad91aca308904a278f53482b322ce8b12d60780d037a90bcaf7f06f2ee12cc5c`).
The three-arm forced-bottom replay gives seed 14003 T7 and the exact
baseline played digest with the guard, versus T8 without it; seed 14021
retains the V10 T8 gain in both prune arms. The guard's seed-14003 units
return to the baseline's 211,394 from the unguarded 125,984, so it
deliberately gives back that local saving to repair quality. A full
free-bottoming same-binary seed-14000 100-game pair is running, alongside
the 12 blind first-winning-turn handoffs and all eight fixed bottom-choice
hands. Only after the repair passes this set can a disjoint holdout test
whether the remaining savings are reliable.

The guarded v30 trial passed all **12/12 blind first-winning-turn handoffs**.
The same-binary eight-hand pair also finished: all eight forced hands retain
their exact win turn and played digest, including both bottom choices for
seeds 13010, 13006, and 12933. The paired charged work is
2,235,854→2,220,814 units (−0.67%), all 15,040 saved units coming from
seed 13617. The seed-14000 100-game control arm has finished at 69,182,338
units and mean 6.50; the guarded arm is running. This remains a scratch-only
trial until the full paired quality result and disjoint holdout are known.

The guarded seed-14000 100-game arm has now finished at **68,505,870** units,
down 676,468 (−0.98%) from the same-binary control. No win is delayed:
seed 14021 gains a T8 win from unwon, and the other 99 win turns match.
The earlier seed-14003 T7→T8 loss is repaired with the root-held-Warp guard.
Three further games (14039, 14076, 14085) change their played digests while
remaining unwon by T8. Indexed blind traces for those three are running to
explain the changed decisions. A fresh disjoint seed-14100 100-game full-
bottoming pair is also running on the same frozen v30 binary; this trial
remains off in the main checkout pending that holdout.

The three changed-digest games have now been replayed as correctly indexed
blind singletons. Each pair has the same mulligan sequence and opening hand,
and identical draws through its first play difference. Seed 14039's trial
plays Blooming Marsh on T1 while control passes; seed 14076's trial plays
City of Brass after the shared T5 Marsh/Fastbond sequence while control
holds it; seed 14085's trial holds Copperline Gorge on T2 after both play
Golgari Rot Farm, whereas control plays the Gorge. All remain unwon by T8.
These are changed visible setup decisions, not hidden-draw or bottom-choice
effects; none constitutes a delayed win. The seed-14100 holdout remains the
quality and cost decision point.

A separate scratch-only future-drawn-Time-Warp cast prune was screened on
the same frozen v30 binary with an exemption for a root that already has
Blood Sun or a held Warp/tutor. All eight forced hands kept the exact win
turn and played digest, but charged work **rose** 2,235,854→2,277,317
(+1.85%), entirely from seed 13617's full-bottoming replay
(1,729,783→1,771,246). This provides no cost leverage on the fixed set,
so the Time Warp prune remains off and is not being promoted to a wider
screen.

The disjoint guarded V10 seed-14100 100-game pair finished: no wins were
delayed, seed 14136 improved from unwon by T8 to a T5 win, and 98 other win
turns matched. However charged work **rose** 64,973,991→65,128,288 units
(+0.24%). Seed 14167 alone rose 117,163→555,925 units (+438,762) while
retaining a T6 win, more than the top two savings combined. Seed 14124
kept T8 with a changed digest and +53,743 units; seed 14136's gain cost
34,802 more units. The guarded tutor rule remains off. Correctly indexed
blind traces of the changed wins and the 14167 cost spike are next; the
specific extra work, rather than the aggregate alone, will determine a
further refinement.

The correctly indexed seed-14124/14136/14167 blind traces reproduce
their batch win turns, digests, and units. Each pair keeps the same
mulligan choice and opening hand, with the same draws through the first
different play. Seed 14124's trial stops after Fastbond and Rakdos
Carnarium on T2, while control also plays Marsh and Cairns (both T8).
Seed 14136's trial starts T1 Exploration with Golgari Rot Farm rather
than Overgrown Tomb, converting an unwon control to a T5 win. Seed
14167's trial casts two Explorations on T3 but holds Rakdos Carnarium
and Blooming Marsh after Rot Farm, while control plays both; both win
T6. Thus the 14167 cost spike is a visible land-deployment search
effect, not different bottoming or clairvoyant draws. A paired decision
census is running to locate the root-level increase.

The seed-14167 paired decision census reproduces the exact 117,163 and
555,925 total units. The extra work is concentrated in a **T4 first-main
root**: control, having played City of Brass on T3, scores 321 candidates
and spends 9,604 units; trial holds City in hand, scores 397,390 candidates
and spends 450,357 units. Its candidate lists grow from 80/2,375 entries
to 26,341/1,053,455, including 16,400 tutor-axis plans versus 273.
The missing T3 land deployment therefore creates a wide T4 search state;
it is not merely a costlier evaluation of the same state. A root-visible
land-drop-engine exemption is the next refinement candidate for V10.

A separate frozen v31 scratch binary (SHA-256
`e0606898e614d2a160546a09dbb696e8f716b3b279a6811b50ad6bccb1500178`)
tests requiring the missing Blood Sun only in Revelation packages with
X≥9. Its same-binary eight fixed-hand pair is exactly identical in all
win turns, played digests, and 2,235,854 units, including both bottom
versions of seeds 13010/13006/12933. A 4.24-million-unit no-Sun heavy
game (seed 13759) is the first cost-leverage screen and is still running.
The variant remains default off.

The v31 X≥9 pre-Sun package trial also finished the heavy seed-13759
same-binary pair: both arms win T6 with the exact played digest and
4,217,775 charged units. It cuts no work in either the eight forced hands
or this 4.22-million-unit tail. This narrow threshold has no measured
cost leverage; it remains off and is not being widened.

The V10 refinement that preserves future tutor continuations when the
decision root already has active Burgeoning compiled in a frozen scratch
v32 binary (SHA-256
`905f339fc962b93a21eabcfb5b00e1918917c134d876c7a1f89a5ad9b461f673`).
In its same-binary focused replay, seed 14167 returns to the control's
exact T6 played digest and falls from 555,925 to 108,412 units. Seed
14136 retains its T5 gain and 82,741 units; forced-bottom seed 14003
retains its repaired T7 and exact digest; seed 14021 retains its T8 gain.
Seed 14124 still wins T8 but changes its played digest and rises
609,011→635,780 units, a smaller visible alternative that needs a broad
screen. The guarded rule remains default off. A fresh seed-14200
100-game same-binary blind full-bottoming pair, all 12 first-winning-turn
handoffs, and all eight fixed bottom-choice hands are running.

The v32 first-winning-turn handoff check has finished **12/12**, using
`scripts/ref_handoff.py` at the first pre-combat main of each human win
turn. This is distinct from the full-game reference bench starting on T1,
which still has six earlier-path shortfalls. The fixed-hand control arm
has finished and its trial arm is running; the seed-14200 blind 100-game
pair continues.

The v32 same-binary eight fixed-hand pair also finished. All eight
forced hands retain their exact win turn and played digest, including
both bottom choices for seeds 13010, 13006, and 12933. Charged work
falls 2,235,854→2,220,814 units (−0.67%), exactly the guarded v30
focused result; seed 13617 provides the 15,040-unit saving. The fresh
seed-14200 100-game blind pair is still running.

The seed-14200 v32 same-binary blind full-bottoming pair finished.
**All 100 win turns match**, with one same-turn played-digest change at
seed 14241 (T7 in both arms). Charged work falls
78,961,090→78,496,396 units (−0.59%). The heaviest seed 14263 costs
7,412,985 units and keeps its exact win turn/digest/units in both arms;
it was slow in both arms rather than a prune regression. The 12/12
first-winning-turn handoffs and eight exact fixed hands also pass.
The seed-14241 change needs a correctly indexed blind trace before
adoption. Even a clean adoption would be a small improvement and would
not meet the 3× Hinata gate by itself.

The indexed blind seed-14241 trace explains the only changed digest in
the v32 100-game pair. Both arms make the same mulligan, keep the same
opening hand, and draw Fastbond on T1. Control plays Gorge, Fastbond,
Rot Farm, another Gorge, Exploration, and Cairns in its T1 first main;
the guarded arm plays Gorge, Exploration, and Rot Farm. Both win T7.
The first difference is a visible T1 sequencing choice with identical
draws, not clairvoyance or a bottom-choice change. The guarded V10
refinement is quality clean on the measured sets, but its aggregate
savings remain under one percent, so it cannot justify suite admission.

The v32 guarded-tutor rule is now being rechecked on seed-14100 as a
same-binary 100-game full-bottoming pair. The earlier v30 arm had a
438,762-unit seed-14167 regression; the focused v32 replay repaired
that exact line and saved work, but the other 99 games must still be
checked for effects of the new Burgeoning guard. The rule remains off
in the main checkout during this recheck.

The v32 seed-14100 same-binary recheck finished: no delayed wins,
seed 14136 improves from unwon by T8 to a T5 win, and the other 99
win turns match. Charged work falls 64,973,991→64,862,422 units
(−0.17%). The guarded seed 14167 restores its exact control T6 digest
and falls 117,163→108,412 units, repairing the earlier unguarded
438,762-unit cost spike. Seed 14124 remains a same-T8 alternative and
costs 555,268→635,780 units; its first different action was already
traced as a visible T2 Fastbond/land sequence. A v32 same-binary
seed-14000 100-game recheck is now running, completing the three
disjoint 100-game quality screen before any port to the main checkout.

The v32 seed-14000 same-binary recheck also finished: no delayed wins;
seed 14021 gains a T8 win and all other win turns match. Charged work
falls 69,182,338→68,954,741 units (−0.33%). Four played digests
change, the same seeds previously traced under the Warp-only guard:
14021's gained T8 plus 14039/14076/14085 remaining unwon. Across the
three disjoint 100-game v32 pairs (14000, 14100, 14200), there are no
delayed wins, two gained wins, and about 0.37% aggregate unit savings
(213,117,419→212,313,559 units). The improvement is real but far below
the 3× suite admission gap. The rule still awaits a main-checkout port
and cross-deck regression; it is not part of the shipped defaults yet.

An isolated single-game v33 probe enabled the older default-off
`MTG_BLOODSUN_GRIM_MISSING_SUN_FIRST` restriction on seed 14263 while
keeping V10 and safe-land deferral off. It retains the T5 win and costs
6,121,709 units versus the v32 baseline's 7,412,985 (−17.4%). This is a
promising *tail* result, but the binaries differ and the played digest was
not logged by the single-game CLI. A same-binary v33 trace/fixed-hand
screen is required before any aggregate or quality claim.

A separate default-off v33 scratch trial uses the provider's existing
`OffersLandDeferral` restriction before Sun. With an ordinary no-entry-cost
land in hand and no held Sun or tutor, it removes first-main plans that
defer every land drop. It exempts active Fastbond (extra drops can cost
life) and leaves bounce/sacrifice lands as choices rather than forcing
them. The frozen binary SHA-256 is
`a755f72fd71e569c35ad5103c3f1b23af3b47d4d58f930037bfe32acd2516d3d`.
A same-binary focused pair of all eight fixed hands and seeds
14039/14136/14167 is running with the V10 tutor prune off in both arms.
This seeks a larger actual branch cut; no main-checkout setting changed.

The v33 safe-land same-binary eight fixed-hand pair finished: all exact
win turns and played digests match, including both bottom choices of
seeds 13010/13006/12933. Charged work rises 2,235,854→2,258,699
(+1.02%); seed 13617 accounts for +23,066 units, partially offset by
small savings elsewhere. This cannot be promoted from the fixed set.
The three targeted no-Sun land-deployment games are running to see
whether there is a larger branch cut worth refining the 13617 cost
regression around.

The v33 targeted trio also finished. Seed 14039 remains unwon with a
changed digest and saves 922 units (1,370,370→1,369,448); seed 14136
remains unwon and costs 2,234 more (47,939→50,173); seed 14167 keeps
its exact T6 digest and saves 3,148 (117,163→114,015). Combined work
falls only 1,535,472→1,533,636 (−0.12%). Against the +1.02% fixed-hand
regression, there is no meaningful branch leverage to refine here.
`MTG_BLOODSUN_PRE_SUN_USE_SAFE_DROP` stays off and is not getting a
broad screen or main-checkout change.

The full decision census for blind seed 14263 reproduces its exact
7,412,985 units (146 roots, zero contended rows, 146 distinct state keys).
T2 contributes 3,986,919 units (53.8%); T4 1,364,933 (18.4%); T5
946,576 (12.8%); T3 798,836 (10.8%). Candidate scoring contributes
3,907,198 units (52.7%), rollout steps 1,361,723 (18.4%), greedy
fallback 1,308,560 (17.7%), and lookahead breakpoint/group waves
585,024 (7.9%). The five most expensive roots account for 30.4% of
the game; the top ten account for 57.2%. Several T2 roots with Grim,
Revelation, Ulamog and sometimes a held Sun each cost about 450,000
units; a T4 held-Sun root costs 383,167. Thus no-Sun tutor targeting
can address only part of this game.

The census counts 32,965,639 *logical* candidate-list entries but only
3,907,198 scored candidates. The nested same-round-win stop skipped
28,826,602 logical entries. Two T4 roots alone account for 13.84M and
12.73M of those skips; each costs only about 36K charged units but has
roughly 13–14M logical entries. The existing lazy-clone mechanism avoids
materializing many of those entries, so the skip count is not a count of
physical allocations. The instrumented `w_plans` timing at those roots
is about 14.1s and 13.5s respectively, against 38.7s and 37.6s root
wall time; these are under concurrent host load and only identify a
potential *construction* cost, not a clean CPU saving. Any new list
prune must prove a valid same-turn win before suppressing other plans.

### Pre-Sun Grim target trial and counterexample (2026-11-26)

The default-off v33 `MTG_BLOODSUN_GRIM_MISSING_SUN_FIRST` trial keeps only
Blood Sun (plus a Time Warp castable now) as Grim Tutor targets when Sun is
missing and estimated turn mana is below 13. On the fixed eight-hand
same-binary pair, all six locked bottom choices of seeds 13006, 13010,
and 12933 retain their exact win turns and played digests. The 12 saved
first-winning-turn handoffs also pass. Charged work falls
2,235,854→1,675,051 units, but the seed-12969 probe loses its T8 win
and is unwon by T8. This quality regression prevents adopting the broad
rule despite its cost saving.

The traced seed-12969 hand contains both Dimir Machinations and Grim Tutor.
Control uses Grim→Diabolic Revelation on T5, Machinations→Blood Sun on
T6, casts Sun on T7, and wins T8. Under the broad Grim target cut, the
search instead uses Machinations→Sun on T5, then Grim→Scorched Ruins on
T6; it never gets Revelation in time and is unwon by T8. The opening
hand and draws through this first difference are identical, so this is a
visible role-allocation error, not a clairvoyant draw distinction. A v34
scratch refinement exempts hands with Machinations from the Grim target
cut so the less flexible tutor can cover Sun while Grim can cover
Revelation. The v34 same-binary hand and blind screens remain to run.

The v33 heavy seed-14263 same-binary pair finished: both arms win T5
with the exact played digest `70247233dc08ae97`, while the broad Grim
target cut reduces charged work 7,412,985→6,121,709 units (−17.4%).
This confirms a material tail branch cut, but the fixed-hand quality
failure above still blocks adoption.

The v34 Machinations exception restores seed 12969's exact T8 played
digest, and all 12 first-winning-turn handoffs pass. The eight fixed
hands cost 2,235,854→1,814,404 units, but seed 13617 now moves T6→T8.
Its mulligan attempt and two bottomed cards (#34 Golgari Rot Farm and
#45 Lotus Vale) are identical in both arms. The first played difference
is **T1**: control plays Copperline Gorge; trial passes with the land in
hand. The trial then plays Gorge T2, Graven Cairns T3, and uses Grim for
Time Warp T4, whereas control has more developed lands, gets Sun via
Machinations T4, casts Fastbond and Sun T5, then wins T6. The decks draw
the same cards through the first divergence, so this is a visible early
land-deployment valuation failure. The v34 30-game blind run was stopped
after this fixed-hand failure. A narrow T1 zero-land deferral cut is the
next mechanical repair to test; no main-checkout behavior changed.

The v35 scratch binary adds a separate default-off
`MTG_BLOODSUN_FIRST_LAND_DROP` switch. On turn one with no land in play,
if an ordinary untapped land is held it removes plans that pass without
playing a land; later turns, bounce lands, sacrifice lands, human play,
and unpruned search retain their choices. With that switch and the
Machinations-exempt Grim target cut both on, a same-binary traced replay
of seed 13617 keeps the same bottomed cards and restores the T6 result
and control digest. Charged work falls 1,729,783→1,267,281 units
(−26.7%) in that game. All 12 first-winning-turn reference handoffs pass.
The complete fixed eight-hand and disjoint blind 30-game pairs are
running; the new switches remain off by default.

The v35 fixed eight-hand same-binary pair has finished. All eight win
turns and recorded digests match, including both locked bottoms in each
of seeds 13006, 13010, and 12933. Charged work falls
2,235,854→1,710,971 units (−23.5%). A factorial replay of seed 13617
isolates the repair: the T1-land cut **alone** keeps T6 but costs
2,424,394 units (versus 1,729,783 control); the Machinations-exempt
Grim cut **alone** costs 1,352,361 but delays to T8; together they keep
T6 at 1,267,281 units. Thus the land rule repairs the visible opening
decision while the tutor rule provides the actual branch saving.

The first v35 disjoint blind trial difference is seed 14305/index 5:
control wins T5 and combined trial wins T6 from the same kept seven, with
no bottom choice. The same-binary factorial shows land-only preserves the
control T5 line, whereas Grim-only produces the same T6 route as the
combined arm. At T2 control spends its **only visible tutor**, Grim, on
Fastbond while Sun remains missing; it can find Sun on T3 only because
the next hidden draw is another Grim Tutor. Both arms draw that Grim, but
the earlier control win requires a card unavailable at the T2 decision.
The trial
instead secures Sun with the known T2 tutor, plays Sun T3, and wins T6.
This is a clairvoyance exception to the per-seed earliest-win comparison,
not evidence that the T1 land rule harmed the hand. The remaining blind
games and their costs are still being measured; any further delay needs
its own mechanical trace.

The v35 seed-14300 disjoint 30-game two-head full-bottoming pair has
finished. Total charged work is 15,046,973→15,024,406 units (−0.15%),
far smaller than the fixed-hand saving. Win turns differ in three seeds:
14305 T5→T6 (hidden second-Grim draw discussed above), 14323 unwon by
T8→T7, and 14324 T6→T5. Seed 14323 keeps Scorched Ruins rather than
bottoming it, then Grim→Sun on T3 and casts Sun T4; control Grim→another
Ruins and remains unwon. Seed 14324 has the same mulligan and draws
through T3; trial Grim→Sun instead of Ruins, casts Sun T4, and wins one
turn earlier. These are visible setup gains. Only the three changed-win
games change played digests. Seed 14308 alone adds 527,392 speculative
units despite the same played digest and outcome, offsetting large
savings elsewhere; a per-decision paired census is running before a
larger blind screen or adoption.

On the independently heavy seed 14263, a v35 same-binary pair preserves
the exact T5 played digest while reducing charged work
7,412,985→6,087,696 units (−17.9%). The large-tail benefit is real,
but the blind aggregate and seed-14308 cost regression show it is not
yet sufficient for the 3× Hinata gate.

The paired seed-14308 decision census reproduces the blind units exactly:
1,644,726→2,172,118, 223→218 decision rows, zero contended rows in
either arm. The increase is concentrated on T1 (+240,007 units) and T7
(+145,201); candidate scoring rises 333,640→607,845, rollout steps
255,010→380,645, and lookahead breakpoint waves
412,087→514,939 units. The largest shared T1 root alone grows
18,433→180,929 units while its visible hand is Diabolic Revelation and
two Golgari Rot Farms, with **no Grim Tutor**. A same-binary Grim-only
replay costs 2,161,603 units, so the Grim rule causes nearly all of the
combined cost increase; the T1 land rule adds only about 10,515 units
in this one game. The trial did not change the played digest or T8 win.
A land-only same-binary replay confirms the split: it costs 1,610,392
units (34,334 less than control) with the same T8 digest. The combined
arm's extra work is therefore from the Grim target rule and its search
interactions, not the first-land restriction.
A v36 scratch guard limits the Grim target cut to decision roots that
already hold Grim, so a hypothetical future Grim draw cannot change
the search at a no-Grim root. Its tests are pending.

The v36 targeted seed-14308 replay preserves the exact T8 digest and
costs 1,575,332 units, versus 1,644,726 in the same-binary control and
2,172,118 with the unguarded v35 combined rule. The root-visibility
guard removes 596,786 units from this speculative expansion and yields
a 69,394-unit saving against control. All 12 saved first-winning-turn
handoffs pass. The v36 fixed eight-hand and new seed-14300 blind pairs
are running; no main-checkout behavior changed.

The v36 same-binary fixed eight-hand pair finished with all eight win
turns and recorded digests unchanged, including both bottom choices for
each of the three disputed seeds. Charged work falls
2,235,854→1,697,910 units (−24.1%). Seed 13617 retains T6 and its
control digest at 1,253,998 units, slightly below v35's 1,267,281.
The new blind 30-game pair and heavy seed-14263 pair are running.

The v36 seed-14300 disjoint 30-game full-bottoming pair finished at
15,046,973→14,315,330 charged units (−4.86%), with loss-penalized mean
6.7667→6.7000. Win turns and played digests differ only in the same
three seeds as v35: seed 14305 T5→T6 requires the hidden T3 Grim to
support control's T2 Fastbond tutor, seed 14323 gains a T7 win, and
seed 14324 improves T6→T5. Seed 14308's same-result cost falls
1,644,726→1,575,332 instead of rising to 2,172,118. The independently
heavy seed 14263 keeps its exact T5 played digest while costing
7,412,985→6,087,695 units (−17.9%). This is a useful tail prune and a
modest aggregate saving; it does not close the 3× Hinata gate. A
disjoint seed-14400 100-game paired full-bottoming screen is running,
alongside a fresh post-prune heavy-seed census for the next target.

The v36 heavy seed-14263 census reproduced 6,087,695 units with 151
decision rows and zero contended rows. T2 still costs 3,107,293 units
(51.0%), and T4 another 1,366,689 (22.5%). Candidate scoring remains
3,179,957 units (52.2%), rollout steps 1,072,275 (17.6%), and greedy
fallback 1,014,983 (16.7%). Two T2 roots each cost 450,178 units, of
which 440,338 is candidate scoring, with **Blood Sun, Diabolic
Revelation, Grim Tutor, Lotus Vale, and Ulamog all held** before Sun is
active. The missing-Sun Grim cut cannot touch these states because Sun
is already in hand. A new default-off v37 trial limits Grim's targets
in this visible low-mana setup to lands, land-drop enablers, and Time
Warp; it keeps the full target menu at eight or more estimated mana,
for human/unpruned decisions, or whenever the root did not already hold
Sun, Revelation, and Grim. The experiment needs focused quality and
same-binary cost tests before any adoption.

The v37 same-binary fixed eight-hand pair has finished. Both locked
bottom choices for each of seeds 13006, 13010, and 12933 retain their
exact win turns and played digests, as do the two additional probes.
All 12 saved first-winning-turn handoffs still match. The fixed-hand
charged work changes only 1,698,094→1,695,746 units (−0.14%); this
cohort barely exercises the new rule. The targeted heavy seed 14263 and
disjoint 30-game full-bottoming pair are still running.

The targeted v37 seed-14263 pair also keeps the exact T5 played digest,
but charged work falls only 6,087,695→6,031,465 units (−0.92%). The
held-Sun setup target cut touches the measured heavy state but does not
remove enough of its search tree to close the gate. It remains a
default-off experiment while the disjoint blind pair screens quality.

The v37 disjoint 30-game full-bottoming pair has finished with all 30
win turns and played digests identical. Charged work changes only
14,315,330→14,310,596 units (−0.033%). The rule is quality-neutral in
this screen but too narrow to help the gate materially; it remains off.

A separate v36 census of seed 14411 found 137 decision roots, none
marked contended, and 7,745,843 charged units in the instrumented
replay. Eight roots in full-bottoming trial games on T5 each hit the
approximately 450,000-unit overrun ceiling. The top roots have Blood
Sun active, Grim Tutor and
Time Warp held, Revelation absent from hand, and several playable
lands; many also have a redundant Blood Sun. In this regime rollout
steps (33.4%) and greedy fallback (32.8%) dominate candidate scoring
(23.9%). Overrun-discarded work accounts for 4,157,816 units (53.7%).
The batch's seed-14411 game reported 7,343,457 units, so the census's
absolute total is not a same-binary paired comparison; the repeated
root shape and per-site proportions identify the next branch candidate.

The v36 disjoint 100-game control arm (seed 14400) completed at
69,213,373 charged units, with 75 wins by T8 and a loss-penalized mean
of 6.19. Its same-binary trial is queued behind the small-job lane.
The v37 disjoint 30-game control arm also completed at 14,315,330
units; its trial is queued. A separate default-off v38 target cut for
the active-Sun/held-Warp/missing-Revelation root is building, and will
be tested on both locked bottom choices before a wider screen.
The v38 flag is default off and its frozen Release binary passed all
12 saved first-winning-turn handoffs. Fixed-hand and seed-14411
same-binary pairs are running.
The v38 fixed eight-hand same-binary pair has now finished: all eight
win turns, played digests, and charged unit counts match exactly in
both arms (1,698,094 units each), including both bottom versions of
the three disputed hands. The selected active-Sun seed 14411 remains
the cost and quality test for this new target cut.

The v38 same-binary seed-14411 pair preserves the exact T6 played
digest while reducing charged work 7,763,845→5,676,230 units
(−26.89%). This is a material cut in the separately identified
active-Sun heavy tail, unlike v37. A disjoint 30-game full-bottoming
pair is queued for quality and aggregate cost screening; the rule
remains default off until those results are examined.

The v38 disjoint 30-game pair has finished with all 30 win turns and
played digests identical. Aggregate work rises slightly,
14,315,330→14,335,616 units (+0.14%): its selected 14411 tail is not
represented in this cohort. A same-binary disjoint 100-game pair on
seed 14400 is running to measure broader tail coverage and quality.

The first v36 seed-14400 trial differences have no bottom-choice
confounder: indices 1, 3, and 4 all keep seven. In index 1, control
spends its only *visible* Grim on an uncastable Time Warp on T3 while
Sun is missing. It draws a second Grim on T4, uses that to find Sun,
and wins T5. The trial secures Sun with the first Grim and wins T6.
The T5 control line needs that unseen second Grim, so this is a clear
clairvoyance exception to a per-seed earliest-win comparison. In
indices 3 and 4, control Grim searches Scorched Ruins and Emrakul
respectively while Sun is missing and remains unwon by T8. The trial
searches Sun instead, casts it, and wins T8 in both games. The rest of
the 100-game pair is still running.

Index 6 is a further T6→T8 difference with a changed bottom choice.
Control keeps Ulamog and bottoms Overgrown Tomb; trial keeps Tomb and
bottoms Ulamog. Control then draws Blood Sun on T3 and Grim Tutor on T6,
allowing the held Ulamog to attack and Grim to find Emrakul for the T6
finish. Both draws were unknown at the bottom decision. A same-binary
forced-bottom pair for **both** variants (card #49 Tomb and #60 Ulamog)
is queued to isolate play-search effects before classifying this delay.

The locked pair has finished. With Tomb bottomed, both arms win T6;
with Ulamog bottomed, both arms win T8. Thus the free-run T6→T8
difference is entirely the bottom choice, not a lost play-search win
from either fixed hand. The control's Ulamog keep benefits from the
unknown T3 Sun draw. The Tomb-bottomed trial has a different T6 played
digest: it plays Copperline Gorge on T1 but defers the held Exploration
and second land until T2, whereas control deploys both T1. That visible
setup deferral did not delay this fixed hand, but merits a separate
first-turn decision audit.

The streaming v36 100-game trial has two further earlier wins. Index
25 moves T6→T5: control passes T1 with City of Brass held, while trial
plays City and Burgeoning T1, then has Sun active and casts Emrakul T5.
The post-divergence blind-salted draws differ, so the exact two-turn
gain is not wholly attributable to the T1 move, but the visible land
deployment is better. Index 30 moves T7→T5 with the same mulligan and
draws through T3: control plays Burgeoning, while trial casts
Exploration and uses its extra land drop, finds Sun T4, and chains
Revelation on T5. Both are setup improvements before any differing
hidden draw; the full pair is still running.

Index 32 changes from a T5 win to unwon by T8, with a changed
two-card bottom: control bottoms Copperline Gorge plus Exploration,
trial bottoms Blooming Marsh plus Exploration. Both T2 hands have Grim
and no Sun. Control uses Grim for Revelation, then draws Sun on T3 and
chains a T5 win; trial uses Grim for Sun and draws a duplicate Sun T3.
The early control win depends on that hidden Sun draw, but a fixed
bottom comparison for **both** five-card hands is queued before
classifying the play-rule effect. Index 44 improves from unwon to T6:
control Grim→Scorched Ruins before Sun, whereas trial Grim→Sun and
casts it T3. The rest of the 100-game pair is still running.

The index-32 forced-bottom pair completed. With Blooming Marsh #5 and
Exploration #30 bottomed in both arms, control still wins T5 and trial
is unwon by T8. Both follow the same visible T1 setup and T2 draw;
control then Grim→Revelation and succeeds only because the unseen T3
draw is Blood Sun, while trial Grim→Sun and receives a duplicate Sun
on that draw. This fixed-hand loss is a clairvoyance exception. With
Copperline Gorge #15 and Exploration #30 bottomed, neither forced arm
wins by T8. That forced Copperline replay does not reproduce the free
control's T5 line, so it cannot support an additional claim about that
line; the Blooming fixed hand is the clean causal comparison.

Index 59 improves from unwon to T7 with the same kept seven, draws,
and plays through T3. Control Grim→Revelation while missing Sun; trial
Grim→Sun and casts it T4. The trial can then use its held Lotuses and
the T5 Fastbond to cast Ulamog. This is a visible setup gain rather
than a changed bottom or a known future draw.

Index 63 improves from unwon to T6 with a changed two-card bottom.
Both arms bottom Lotus Field; control also bottoms Dimir Machinations,
while trial bottoms City of Brass and retains Machinations. In trial,
held Grim can fetch Fastbond on T3 while Machinations finds Sun on T4;
it casts Sun T5. The control has no Machinations and searches a large
land with Grim instead. Both locked bottom versions are queued for a
fair play-rule comparison before assigning the gain to bottoming or
play search.

The index-63 forced-bottom pair finished. With City of Brass bottomed,
both arms win T6 (different played digests). With Machinations
bottomed, control remains unwon by T8 while trial wins T6: the same
visible T1–T3 draws lead trial to Grim→Sun on T3, Sun on T4, and a
Revelation chain, whereas control waits until T5 and Grim→Scorched
Ruins. The gain therefore includes a real play-rule repair as well as
the free-run bottom choice.

Index 86 is a T5→T6 delay with the same kept seven. Control spends Grim
on Scorched Ruins T2 while Sun is missing, then draws a second Grim T3
and uses it to find Sun. Trial leaves its first Grim uncast T2, draws
Copperline Gorge after the unshuffled library advances, and does not
fetch Sun until T4. The control's second Grim is hidden at the T2
decision, but the trial's T2 Grim deferral is a separate visible
timing error. Both arms start T2 with untapped Golgari Rot Farm and
City of Brass, play Blooming Marsh, then cast Fastbond. Trial's board
after the phase has Rot Farm tapped while City and the first Marsh are
untapped, showing that it spent the two-mana bounceland to pay the
single green pip and could no longer pay Grim's three mana. Control
uses the available mana to cast Grim before the next land drop. This
does not yet establish whether the tap choice caused Grim's omission
or merely followed a plan that had already omitted Grim. A fixed
same-state payment and candidate check is needed before changing the
tap order; both same-hand versions should then be replayed to separate
the visible choice from the hidden second-Grim advantage.

A fixed one-game batch using base seed 14486 and game index 86
reproduces the original kept seven and T5/T6 outcomes in both arms.
The turn-2 root plan dump has 43 plans in each arm and explicitly
offers `Blooming Marsh + Fastbond + Grim Tutor` as its first plan, as
well as `Blooming Marsh + Grim Tutor`. The delayed arm chooses
`Blooming Marsh + Fastbond` without Grim. Thus the bounceland payment
does not explain the omission: the search selected a no-Grim plan
despite the legal candidate. Next inspect its candidate scores or
continuation to see why Grim→Sun ranks below keeping Grim. The
`MTG_TRACE_SOLVE_TURN=2` diagnostic prints speculative turn-2 rollouts
from the prior search rather than this hybrid root, so its rows with
Blood Sun already held are not evidence about the Grim decision. The
direct plan dump and the corrected one-game batch agree on the root
menu; the batch repro also holds the exact hand and outcomes.

The v36 seed-14400 100-game same-binary full-bottoming pair has
finished. Charged work falls 69,213,373→65,238,225 units (−5.74%);
wins by T8 rise 75→79 and loss-penalized mean turn improves 6.19→6.14.
The four later outcomes are indices 1 (T5→T6), 6 (T6→T8), 32
(T5→unwon), and 86 (T5→T6). Indices 1 and 32 require a hidden Sun
or second Grim draw for the control's earlier line. Index 6's two
locked bottom versions preserve their respective T6 and T8 win
turns, so the free-run delay comes from bottoming; keeping Ulamog was
rewarded by a hidden Sun draw. Index 86's control also uses a hidden
second Grim, but trial's delay in fetching Sun warrants the timing
refinement described above. The trial's earlier outcomes are indices
3, 4, 25, 30, 44, 59, and 63; their first visible differences are
recorded above. Six additional games change played digest without
changing win turn. This is a useful but insufficient improvement for
the 3× Hinata gate; v36 remains a scratch experiment pending a timing
refinement and wider integration test.

The v38 active-Sun/Grim/Warp Revelation-target trial preserves all
12 first-winning-turn references and both fixed-eight bottoming arms.
On the heavy seed-14411 same-binary pair it preserves the T6 win and
played digest while reducing units 7,763,845→5,676,230 (−26.89%).
The completed turn census explains the saving: 137 search records and
7,745,843 charged units become 141 records and 5,658,228 units; the
rollout-step component falls 2,584,699→1,839,551 and the greedy
fallback component 2,540,153→1,813,173. The worst remaining turn-5
roots still hit the 450,000-unit cap. They visibly hold Grim Tutor
and Time Warp with active Blood Sun but no Revelation, and each emits
roughly 174,000–337,000 Revelation packages. The root with Sun held
but inactive on turn 3 also hits the cap and is outside v38's guard.
The v38 disjoint 30-game pair preserves every win turn and digest but
increases charged units by 0.14%; the heavy tail is absent there. A
100-game same-binary full-bottoming pair is running before any adoption.

The next scratch experiment, v39, tests Revelation package priority
only in bottoming-trial roots that already have active Sun, Grim Tutor,
Time Warp, and no Revelation. This promotes a small set of packages
at the remaining heavy roots; it does not remove packages. The older,
broader trial-root priority saved work but delayed a blind win, so
the new guard must pass both fixed hand versions and held-out games.

The v39 seed-14411 same-binary pair is an exact no-op: T6,
`a3d96403f79cf78b`, and 5,676,230 units in both arms. The missing
Revelation is normally acquired by Grim before its large package
enumeration, so the expensive Revelation casts are speculative future
turns and the root-turn-only priority cannot reach them. V40 tests the
same root eligibility for speculative continuations as a separate
default-off ordering arm. It also adds a conservative guard to v38's
Grim target prune: when two lands and a visible extra-land-drop route
are held, the one-land mana estimate cannot rule out a same-turn
finisher and the full target menu stays available.

V40's seed-14411 same-binary pair preserves T6 and the exact played
digest while reducing charged work only 5,676,230→5,626,556 units
(−0.88%). The root-turn-only v39 arm had no effect. Future-turn
priority reaches some work but does not address the large Revelation
package fan; further blind sweeps of this ordering are deferred in
favor of a more targeted package rule. V38's 100-game control arm
reproduced v36's 65,238,225 units and 79 wins by T8 exactly; its
prune arm is still running.

An early completed v38 100-game trial shows the intended repair at
index 39: the same kept seven and identical draws through T4 go from
unwon by T8 to a T5 win. With active Sun and held Warp but no
Revelation, control spends its T4 Grim Tutor on a second Lotus Field;
trial fetches Revelation. On T5 the trial uses a second Grim for
Fastbond, deploys lands, casts Revelation at X=12, and chains Warp
and Emrakul attacks for the T5 win. This gain does not depend on a
changed bottom or an unseen draw before the T4 choice.

The capped seed-14411 wide-state diagnostic printed 40 continuation
lists (turns 5–8) and 60 Revelation-X observations (mostly turns 7–8).
Only 5 of those 40 lists included a Revelation cast; observed X
ranged from 5 to 30. This is a first-print sample, not a population
frequency estimate. It warns against requiring a replacement
Revelation in every late speculative package: several states already
hold a finisher or Revelation. V41 therefore tests an order-only
change to the ordinary Revelation classes: with active Sun and at
most one held Revelation (the one being cast), rank its replacement
before the large lands, matching the owner's setup priority.

V41's seed-14411 same-binary pair reduced units 5,676,230→4,955,138
(−12.70%) but moved the free-run win T6→T7. The two arms kept different
five-card hands after the same second mulligan: both bottomed Golgari
Rot Farm #35, while control also bottomed Blood Sun #1 and trial
bottomed Dimir Machinations #24. Trial casts held Blood Sun T2;
control uses Machinations to find Blood Sun T2, casts it T3, and later
draws Revelation on T6. The earlier control finish may depend on
the changed shuffle/draw path. Both fixed bottom variants are now
being paired under both class orders before attributing a play loss.

The two locked seed-14411 bottom versions now resolve attribution.
With Blood Sun #1 bottomed (and Rot Farm #35), both v41 arms win T6
with digest `a3d96403f79cf78b`. With Machinations #24 bottomed (and
Rot Farm #35), both arms win T7 with digest `adfee3be4e8ca034`.
The 12.70% free-run saving and T6→T7 move therefore arise entirely
from bottoming search choosing different hands; there is no play-rule
loss on either fixed hand. The control's T6 path bottoms held Sun,
transmutes Machinations for Sun, and later draws Revelation on its
changed shuffle path. That hidden draw makes the bottom choice a
clairvoyance candidate, pending held-out quality evidence.

The v38 seed-14400 100-game same-binary full-bottoming pair has
finished: 65,238,225→62,237,512 charged units (−4.60%), wins by
T8 79→80, loss-penalized mean 6.14→6.10. Only index 39 changes win
turn (unwon→T5); two other games change play digest without a win-turn
change. Index 11 accounts for 2,087,615 of the 3,000,713 saved units;
indices 33 and 39 save another 491,073 and 186,321. The largest
remaining trial costs are index 11 5,676,230 units, index 12
5,065,475 (unwon), index 95 2,967,797 (unwon), index 56
2,745,293 (T5), and index 80 2,673,794 (unwon). This cost gain
still leaves Blood Sun well short of the 3× Hinata admission gate;
the refined multi-land safety guard needs separate validation before
v38 can move out of scratch.

The next remaining-cost census, v38 seed-14495/index-95, totals exactly
2,967,797 units in 211 records with no contention markers. Two T2
bottoming-trial roots each hit the 450,000-unit cap (30.3% of the
game's work combined). Both have Revelation, Lotus Field, and Lotus
Vale in hand; Burgeoning and Exploration are active; Blood Sun is
absent. Those roots emit 19,289 and 29,505 Revelation packages during
their speculative continuations. Across the game, rollout steps cost
829,402 units, greedy fallback 771,790, and candidate scoring
541,974; 1,300,202 package emissions are recorded. This is a
pre-Sun setup bottleneck, so the active-Sun Grim rule cannot cut it.

The v38 seed-14412/index-12 census totals 5,065,113 units in 619
search records, again with zero contention markers (the ordinary run
charged 5,065,475). Its top T1 bottoming trial has Revelation and
Exploration plus Copperline Gorge and Overgrown Tomb on an empty board
and costs 411,425 units. Three T5 trial roots cost 402,212, 401,388,
and 291,411 units; each has only Lotus Field in hand, no Blood Sun,
and Burgeoning plus two Explorations active. That Lotus is normally
not a pre-Sun play without a held Sun/tutor route, so the cost is in
speculative continuations rather than a wide current land menu.
Across this game, rollout steps cost 1,540,930 units, candidate scoring
1,202,047, and greedy fallback 786,538; 2,034,678 Revelation package
emissions are recorded. Pruning an actual present-turn Lotus choice
would not address these three roots.

The v41 fixed-eight comparison increased charged units 1,697,910→1,828,544
(+7.69%); all 12 first-winning-turn references still passed. Seed 13617
had a free-run T6→T7 delay and a changed two-card bottom. Locking **both**
bottom versions exposed opposing play effects. With Copperline Gorge #16
and Golgari Rot Farm #34 bottomed, v41 delayed the win T6→T7 despite
identical plays and draws through T3: control transmuted Dimir
Machinations for Blood Sun on T4, while trial passed and did not find
Sun until T5. With Lotus Vale #45 and Rot Farm #34 bottomed, v41
improved T6→T5: trial cast the held Blood Sun on T4, then Grim Tutored
for Time Warp on T5 and chained Revelation; control delayed Sun and
searched for Scorched Ruins. These are real play-search differences on
fixed hands, so the seed-14411 bottom-choice attribution alone cannot
justify broad v41. V42 tests a narrower order change: replacement
Revelation ranks first only when Blood Sun is active or held at the
**actual decision root**. This should retain the held-Sun improvement
while preventing hypothetical later Sun states from changing a pre-Sun
root's Machinations decision. Both locked seed-13617 bottom versions
will be tested again before any wider claim.

V42's first paired check on the two **locked** seed-13617 hands confirms
that distinction. With Copperline Gorge #16 and Rot Farm #34 bottomed,
both arms win T6 with the same digest `64b4ee32771d29e3`; units fall
116,285→112,562. With Lotus Vale #45 and Rot Farm #34 bottomed, the
trial still improves T6→T5 (142,066→87,005 units). This removes the
observed v41 pre-Sun Machinations delay without losing its held-Sun
benefit on these two fixed hands. It is a local result, pending the
other locked hand, first-win references, and broader sample.

V42 also paired both locked seed-14411 bottom versions. Bottoming Sun
plus Rot Farm produces T6 with digest `5aab35a114738b9f` in both
arms (96,032→103,275 units); bottoming Machinations plus Rot Farm
produces T7 with digest `d39dd6b4ddb5d4ef` in both arms
(77,947→101,244 units). Thus the replacement-first order does not
change either fixed play result under the new root-access guard; it
does raise search cost on these two roots. Any free-run turn change
must again be checked against its selected bottom and draw path.

V42 matched all 12 first-winning-turn handoffs. Its eight fixed-hand
comparison preserved every win turn, including seed 13617 T6, but
increased charged units 1,697,910→1,774,520 (+4.51%). The largest
single increase was the seed-12933 Carnarium-bottom hand,
48,193→100,512 units with the same T5 finish. Thus the root-access
guard fixes the observed play delay but the ordering trial has not
shown a consistent cost benefit. The heavy seed-14411 pair and a
larger quality sample are still needed before considering it further.

The v42 seed-14411 free-run pair reproduces v41's 5,676,230→4,955,138
units (−12.70%) and T6→T7. The two locked bottom versions above have
identical win turn and digest across v42 arms, so this free-run delay is
again a changed bottom selection and draw path, not an observed play
regression on either fixed hand. The fixed-eight set offsets some of
the heavy saving (+4.51% units), so the 30-game held-out pair is the
next quality and cost check. The turn result here remains a
clairvoyance candidate because the baseline bottomed held Sun and
later drew Revelation on its changed shuffled path.

Partitioning the existing v38 censuses by whether Blood Sun is active
at each recorded root sharpens the next target. Seed 14412's entire
5,065,113 units and 2,034,678 Revelation emissions are pre-Sun.
Seed 14495 is 2,948,027/2,967,797 units (99.3%) pre-Sun, with
1,289,957 pre-Sun emissions. Seed 14411 is 2,132,819/5,658,228
units (37.7%) pre-Sun and 3,525,409 units (62.3%) with Sun active.
Consequently, an active-Sun-only package order can help seed 14411
but cannot materially shrink the other two heavy roots. Their
pre-Sun speculative Revelation continuations remain the larger
unresolved branch problem. The earlier broad missing-Sun package
restrictions had visible timing regressions or negligible savings,
so a new cut needs to account for the held tutor, active land-drop
enabler, and exact Sun-cast timing counterexamples documented above.

The v42 held-out seed-14300 30-game pair rules out adopting the root-Sun
order as written. Charged units rise 14,335,616→15,358,521 (+7.14%).
Free-run delays occur at indices 1 (T5→T6), 4 (T6→T7), 17
(T7→T8), and 23 (T7→unwon by T8); several other indices improve,
including 11 (unwon→T7) and 18 (T7→T4). Indices 1, 4, and 23
select different bottoms, so both bottom versions of each are being
replayed under both arms. Index 17 keeps the identical opening seven
and draws through the first divergence. On T4 both arms cast two
Grim Tutors with Sun active and Fastbond in play. Control's second
Grim finds a second Lotus Vale, plays it, and casts Emrakul T6 for a
T7 win. Trial's second Grim finds Time Warp, plays one fewer Vale,
casts Warp T5, and cannot cast Emrakul until T7, winning T8.
This is a visible play-search regression: speculative Revelation
package order changed an unrelated Grim target, and the extra turn
did not replace the missing permanent mana. V44 tests a narrower
eligibility guard: reorder only when the actual root already holds
Revelation, or holds both Grim and Warp with active/held Sun. The
seed-13617 gain has a root Revelation, and the seed-14411 heavy root
has Grim+Warp; seed-14317 has neither route. This exact distinction
must be validated on locked hands, references, and a new cost sample.

The six fixed-bottom replays resolve the three free-run changed-bottom
delays. For seed 14301/index 1, bottoming Machinations+Rot Farm gives a
**real** v42 play regression T5→T8: both arms draw and play identically
through T3, then control plays Carnarium, Exploration, and Lotus Field
on T4 and uses Grim to find Revelation; trial plays Lotus Field and a
second Sun first, then Grim for Time Warp on T5. Its held Revelation
route is lost until T8. Bottoming Field+Rot Farm is T6 in both arms.
For seed 14304/index 4, both fixed bottoms preserve their own turn
(T6 when Tomb is bottomed, T7 when Field is bottomed) and digest in
both arms, so its free-run delay is a bottom-choice effect. For seed
14323/index 23, bottoming the small lands improves T7→T6 under v42;
bottoming Ruins+Warp remains unwon under both. Its free-run loss is
also the bottom choice. Seed 14317's identical kept seven has the
separate real T7→T8 Grim-target regression above. V44's visible-route
guard is designed to exclude both genuine play losses: neither T4
root held Revelation or the Grim+Warp pair.

V43 is a default-off refinement of the earlier V10 future-tutor prune.
The V32 safety guard preserved every root with active Burgeoning after
seed 14167 showed a real T3 land-deployment regression. V43 preserves
that exception only when the root hand contains an ordinary land that
does not require sacrificing lands on entry. Seed 14167's visible City,
Carnarium, and Marsh remain protected; seed 14412's T5 roots hold only
Lotus Field and become eligible for the speculative future-tutor cut.
The first validation is the exact seed-14167 line and heavy seed 14412;
neither a cost saving nor quality preservation is assumed from this
mechanical argument alone.

V43's first same-binary pair confirms the targeted heavy saving:
seed 14412/index 12 keeps its unwon-by-T8 result and exact played
digest `ff92ec114b824e9e`, while charged units fall
4,885,586→3,416,748 (−30.07%). The V10+V32 control is already
cheaper than the earlier v38-only 5,065,113-unit census, so the
1,468,838-unit delta is attributable to the new Burgeoning land
guard within this binary. Seed 14167 remains T6 with identical digest
and 103,723 units in both arms. All 12 first-winning-turn handoffs
match. This is focused evidence only; a disjoint full-bottoming
quality/cost pair is next.

The disjoint v43 seed-14500 30-game full-bottoming control arm has
finished at 21,773,382 charged units and loss-penalized mean 6.00.
Its trial arm is still running. Separate same-binary pairs on the
other heavy census seeds 14495 and 14411 are also running, so the
targeted seed-14412 saving can be checked for generality before
any claim about the 3× suite gate.

V43's seed-14495 heavy pair preserves the unwon-by-T8 result and
exact played digest, saving 3,107,542→3,040,934 charged units
(−2.14%). The root-held Revelation limits the rule's reach, as
expected, but some eligible speculative continuations remain.
Seed 14411's control arm has also finished at 5,676,230 units;
its trial arm and the disjoint 30-game trial remain in progress.

The v43 disjoint seed-14500 30-game pair has finished with all 30
win turns and played digests identical. Charged units fall
21,773,382→21,579,355 (−0.89%); only indices 2 and 13 save more
than 5,000 units (−58,984 and −135,043). The seed-14412 focused
−30.07% result is real but infrequent in this sample. A disjoint
seed-14700 100-game same-binary full-bottoming holdout has started
for quality; no change to the mulligan search budget or depth is
involved. This saving alone remains far from the 3× Hinata gate.

V43's eight fixed bottom-choice hands also match exactly on every
win turn, played digest, and charged unit (1,689,696 in each arm).
This includes both bottom versions of seeds 13006, 13010, and 12933
plus the heavy held-Sun seed 13617 case. The rule affects a different,
pre-Sun speculative continuation class; the 100-game holdout is the
remaining quality check before any port.

The disjoint seed-14700 100-game same-binary V43 holdout finished:
all 100 win turns and bottom choices match, and charged units fall
74,440,350→74,216,841 (−0.30%). Only index 19 changes played
digest, retaining its T6 win. Its first difference is T3 after City,
Exploration, and Burgeoning: control immediately deploys Rot Farm,
City, a second Exploration, and Carnarium, while trial holds those
lands, then develops them on T4–T5. Both reach the same T6 Blood Sun
and Revelation chain. The heaviest index 11 is an exact T7 played
trace but costs 4,237,893→4,242,492 units, so V43 does not fix that
tail. The eight fixed hands and 12 first-winning-turn references pass.
This is a quality-clean but small search cut, still far from the 3×
Hinata gate; it remains scratch-only while higher-leverage cuts are
tested.

A single-thread decision census of the seed-14700 holdout's heaviest
control game, index 11, reproduces its T7 win and 4,237,893 charged
units exactly. Its 177 decision rows have no instrument contention.
The slowest two rows are T3 pre-combat searches from similar
Revelation/Burgeoning/Lotus Vale/Scorched Ruins/Ulamog setups. They
consume 451,036 and 450,506 units, scoring 360,779 and 405,543
candidates. Their candidate lists contain 4,505,440 and 5,344,567
entries, yet nested same-round win stops skip 4,112,394 and 4,910,941
entries **after construction**. Together these two decisions account
for 21.3% of the game's charged work and create 9.85 million list
entries. In the full game, `la_cand` is 36.9% of charged units,
`rollout_step` 22.3%, and `greedy_fallback` 19.6%; overrun-discarded
passes waste 1,127,301 units (26.6%). This is a concrete target for
earlier list stopping or much stronger pre-list branch pruning. The
V43 trial has the same T7 played trace at index 11 but costs
4,242,492 units, so V43 does not fix this outlier. Raw census:
`build/scratch/bloodsun/future_cast_no_tutor/v43_census_14711.tsv`.

One narrow follow-up is being screened on this same outlier: with
Blood Sun active and an Emrakul already held and exactly payable,
omit the alternate Ulamog cast. The frozen v43 binary already has a
default-off flag for that rule. All 12 saved first-winning-turn
references pass with it; the same-binary index-11 pair is running.
This test is motivated by the census's 250k–298k Ulamog-labelled plan
nodes in each of its two largest decisions, but those counts do not
prove that the payable-Emrakul guard matches many of those nodes.

The payable-Emrakul Ulamog seed-14711 pair preserves the T7 win and
exact played digest, and saves 4,242,492→4,136,039 charged units
(−2.51%). Process CPU rises 179,864→463,207 ms in this pair.
The comparison overlapped other work, and a later same-binary control
of this hand also ran much slower under the same host load. Therefore
the CPU difference cannot be attributed to this flag. The predicate
does call `CostPayableExact` on speculative cast checks, which may add
unpriced work, but that needs an isolated or interleaved comparison to
measure. The reliable finding is a modest 2.51% charged-unit saving
on this outlier with an exact played trace. The flag stays off pending
a broader quality and cost screen.

The later control just mentioned is the V48 Fastbond/Exploration cast
trial's arm 0: it has the same frozen binary, settings, seed-14711 T7
digest, and 4,242,492 charged units as V47's arm 0, yet uses 487,338
instead of 179,864 ms process CPU under different concurrent host
load. This is direct evidence that process CPU is not stable enough
for a speed ratio here. V48's default-off rule skips Exploration casts
only while Fastbond is already active; all 12 saved first-winning-turn
references pass, and its heavy-hand trial arm is running.

V48's same-binary seed-14711 focused pair finished with the exact
T7 played digest and 4,242,492→3,591,954 charged units (−15.33%).
All 12 first-winning-turn reference handoffs pass. A prior November
25 screen of the same flag on an older baseline at seed 11100 found
only 22,983,701→22,936,665 units (−0.20%) over 30 games; one game
improved T6→T5, none was delayed, and index 13 rose by about 301k
units despite staying unwon. Thus the new heavy gain may be tail
specific. A fixed-eight pair and disjoint seed-14800 30-game pair on
the current v43 binary and flags are running before any adoption.

V48's fixed-eight pair found a genuine in-play delay on the locked
seed-13617 hand: T6→T7 with the same bottom choice. Control
transmutes Dimir Machinations for missing Blood Sun on T3, tutors on
T4, casts Sun T5, and chains a T6 win. The cast-cut arm instead casts
Grim Tutor for Fastbond on T3, develops mana on T4, finds Sun on T5,
casts it T6, and wins T7. The first divergence is a visible tutor
choice, before any differing draw. This is not a clairvoyance case.
The scratch v50 refinement preserves the full Exploration menu when
the decision root lacks Sun and visibly holds both Machinations and
Grim Tutor. That protects this direct-Sun route while retaining the
cut in the seed-14711 Revelation/Ulamog hand, which has neither tutor
at its root. Build and focused paired tests are pending. V48 remains
off; the blind30 result will be diagnostic until the guard passes.

The rebuilt v50 binary's isolated locked seed-13617 pair confirms the
dual-tutor guard repairs that exact error: broad V48 wins T7 at
1,205,772 units, while the guard returns the baseline's T6 played
digest at 1,269,573 units. The V43 baseline on this hand was
1,245,784 units, so preserving the winning route adds 23,789 units
locally. All 12 first-winning-turn references pass with v50 guarded.
The paired heavy seed 14711 and remaining fixed hands are next.

The v50 fixed-eight pair finished. The guarded arm restores seed
13617 to its baseline T6 digest, and the other seven hands retain
their win turns and played digests exactly. Its total is 1,719,872
charged units versus 1,659,773 for broad V48 and 1,689,696 for
the V43 baseline. Thus the visible-route repair costs 1.8% more than
the baseline across these fixed hands. The heavy seed-14711 guard
replay and disjoint blind30 screen must show whether the larger
tail saving survives.

The v50 focused heavy seed-14711 pair confirms the guard leaves that
route exactly intact: broad V48 and guarded v50 both win T7 with digest
`ea9b7417fbb05745` at 3,591,954 charged units. Against the V43
no-cut control's 4,242,492 units, the 15.33% local saving survives.
A disjoint seed-14800 30-game same-binary broad-versus-guard pair is
now running beside the no-cut-versus-broad pair to separate the guard's
quality effect from the cast cut's effect.

The v50 binary's broad V48 arm has completed seed-14800 blind30:
22,946,207 charged units and mean result 6.1667 turns. The V43
no-cut arm used 23,488,440 units and mean 6.1333 turns. The broad cut
therefore saves 2.31% units but worsens average result; the fixed
index-1 T7→T8 regression explains at least that one-turn difference.
The v50 broad/guard pair's trial arm is running. The cross-binary
broad traces matched exactly through the first 14 completed games of
the V43 broad arm; its full paired result remains pending.

The first ten games of the seed-14800 no-cut-versus-broad pair expose
another real in-play delay at index 1/seed 14801, T7→T8 with the same
kept seven and bottom choice. Both arms start T1 by playing Marsh,
Exploration, City, Fastbond, Carnarium, and Rot Farm. Control then
plays a second Marsh and City on that T1; broad V48 holds both until
T2. It consequently reaches its Sun/Revelation chain a turn later.
The first difference is visible land deployment, not a hidden draw.
The V50 dual-tutor guard cannot match this hand: it has neither tutor
in its opening seven. Scratch v51 adds a default-off future-round-only
condition to the cast cut, preserving the current credited round's
Fastbond/Exploration menu. Its focused test will check seed 14801,
the repaired seed 13617, and heavy seed 14711 before a blind screen.

The v51 same-binary early two-hand pair passes the first repair:
seed 13617 remains T6 with its exact v50 digest and 1,269,573 units.
For seed 14801, v50 broad/dual-guard wins T8 at 154,572 units while
v51 future-only wins T6 at 364,051 units on the same kept seven.
The two arms have the same T1 line, including holding two lands after
Fastbond; their first difference is T2, when v51 casts a second
Exploration before playing City and v50 does not. Exploration adds no
land plays while Fastbond is active, but retaining that legal cast
changes finite-budget plan selection: v51 deploys large lands on T5
after Blood Sun and chains into a T6 win. This is a visible in-play
effect, not a changed bottom. It also raises search cost locally, so
the seed-14711 cost check and broad quality screen still matter.

The v51 fixed-eight pair preserves all eight win turns, including the
repaired seed 13617 T6. Three hands change same-turn played digest;
the other five match exactly. Total charged units are essentially
unchanged, 1,719,872→1,719,867. This rules out a fixed-hand win delay
from the future-only refinement, while the digest changes still need
the disjoint blind screen for quality confidence.

The v51 focused heavy seed-14711 pair also finished. Both arms win T7
with the same played digest; the future-only guard uses 3,611,923 units
against 3,591,954 for the broad cast cut. It retains 14.86% of the
original 4,242,492-unit control cost saving while keeping the current
round's Exploration option. A disjoint blind30 future-only arm is now
running against the v50 guarded control with the same frozen binary.

The v48 no-cut-versus-broad seed-14800 blind30 pair is complete. All
30 games have matching mulligan and bottom choices. One game, seed
14801/index 1, is genuinely delayed T7→T8 by the broad cut; 29 retain
their win turn, with eight additional played-digest differences. Total
charged units fall 23,488,440→22,946,207 (−2.31%), including a
441,526-unit saving at index 26 and a 435,171-unit cost increase at
index 0. The same frozen-binary v50 broad arm reproduces all 30 v48
trial win records and per-game units exactly. This broad flag remains
off because the delayed win is a visible in-play regression.

V52 tests a different repair for the broad Exploration cut: enable the
existing default-off paired Machinations/Grim plan prune instead of
preserving all Exploration casts at dual-tutor roots. On the seed-13617
free-bottoming replay, this returns the T6 win at 1,247,469 units,
versus 1,205,772 units for the delayed T7 broad arm and 1,245,784
for the no-cut T6 control. The T6 played digest differs from the
control, so the two bottom choices were fixed and tested independently.
With Copperline bottomed, both broad and paired-prune arms win T6;
the paired arm uses 109,674→136,022 units. With Lotus Vale bottomed,
the paired prune improves T7→T6 at 78,266→101,970 units. All 12 saved
first-winning-turn references match with both flags on. This is a
quality repair, not yet a population cost win; the known seed-12969
paired-tutor counterexample is being replayed before a wider screen.

The v50 broad-versus-dual-tutor-guard seed-14800 blind30 pair is
complete. All 30 win turns and played digests match between its two
arms, including seed 14801's delayed T8. The guard adds only 21,278
charged units overall (22,946,207→22,967,485). It repairs the known
dual-tutor seed 13617 but cannot cover the seed 14801 land-deployment
problem; the v51 future-only arm is the relevant quality screen.

The v52 paired-tutor prune passed both locked seed-13617 versions and
all 12 saved first-winning-turn references, but the known seed-12969
counterexample remains: T8→unwon with the same bottom and T1–T4 play.
Control Grim Tutors for the missing Revelation on T5, then transmutes
Machinations for Sun T6. The paired rule instead transmutes for Sun T5
and Grim Tutors for Scorched Ruins T6, leaving Revelation unavailable
in time. Scratch v53 adds a default-off exception for Grim→Revelation
when no Revelation is held and Machinations plus Sun cannot both be
paid in the current state. The simulator-target rebuild and focused
replays are pending; no broad screen or adoption follows until this
visible role-allocation error is repaired.

The v53 frozen simulator's paired five-hand focus repairs seed 12969
from unwon by T8 to its exact control T8 played digest, while reducing
that hand's charged work 77,902→51,452. Both locked seed-13617 hands
remain T6 with exact played digests and units in both arms, and both
locked seed-12933 hands retain their win turn and digest. The latter's
Revelation-bottom arm costs 171,236→189,901 units; the other four
hands are unchanged in cost except the repaired seed 12969. The saved
first-winning-turn reference sweep passes 12/12. A seed-14800 disjoint
30-game same-binary pair, with ordinary full-search bottoming, is now
running before any wider quality or gate claim.

The v53 seed-14800 blind30 pair is complete. The broad Exploration cut
plus paired-tutor prune (without the missing-Revelation exception)
uses 22,970,997 units and delays seed 14801 T7→T8. Adding the
exception preserves all 30 win turns and changes no played digest
relative to that arm, but raises work to 23,364,279 units (+393,282),
mostly indices 26 (+216,595) and 0 (+166,524). Against the unpruned
23,488,440-unit control it saves only 0.53% and still delays a real
win. This standalone combination stays off. The v57 future-only
Exploration screen tests whether preserving the current round fixes
that quality problem while making the tutor prune worthwhile.

The v51 future-only Exploration arm has completed the seed-14800
blind30 screen. Against the v43 no-cut control, all 30 mulligan and
bottom choices match, no win is delayed, and seed 14801 improves T7→T6
on its same kept seven. Total charged work falls 23,488,440→23,208,654
(−1.19%); the largest savings are 439,598 units at index 26 and
185,703 at index 3, while index 0 costs 435,955 more and the improved
index 1 costs 220,094 more. A same-binary v51 broad/dual-guard control
arm is running to isolate the future-only effect; the no-cut comparison
uses an older frozen binary whose default-off behavior has matched the
later focused controls but should not substitute for that pair. This
quality and cost result is still far short of the 3× admission bar.

The v51 future-only same-binary seed-14800 blind30 pair is complete.
The broad/dual-guard control exactly reproduces the earlier v50 arm:
22,967,485 units, mean 6.1667, and all 30 win records. Adding the
future-only guard restores seed 14801 T8→T6, leaves the other 29 win
turns intact, and uses 23,208,654 units (+241,169 against the unsafe
broad cut). Its net comparison to the v43 no-cut control remains a
279,786-unit (1.19%) saving and a one-turn earlier result on seed
14801. Same-turn played-digest changes mostly return to the no-cut
lines. The guard is a quality repair with modest cost leverage; it
remains scratch-only while larger cuts are investigated.

A separate v54 default-off Revelation package trial targets the
remaining active-Sun wide fan. When the actual package contains at
least six cards, the library can supply a replacement Revelation, and
the hand has no second Revelation, it omits packages that fetch no
replacement unless a visible finisher and extra-turn route are both
present in the hand, package, pending turns, or battlefield. This
protects a direct Emrakul/Warp finish and tests the owner's priority
for retaining the engine card in wide setup packages. The predicate
does not run for X≤5. A frozen-binary seed-14411 heavy pair and the
12 first-winning-turn references are running before any blind screen.

The v54 fixed-eight pair found one real delay: the Revelation-bottom
seed-12933 hand wins T4 in control and T5 in trial. Both arms have the
same fixed bottom. The first played difference is T1 after Copperline
Gorge and Exploration: control plays Rakdos Carnarium, trial plays
City of Brass. On control's T4 extra turn, a wide Revelation package
fetches two Emrakuls, Fastbond, and large lands without a replacement
Revelation, casts Emrakul, and wins that round. The trial's predicate
mistakenly counted Emrakul as a finisher but not as an extra-turn
source, so it pruned this visible direct-win package while evaluating
the earlier land choice. This is an in-play search regression, not a
bottoming or hidden-draw explanation. Scratch v55 counts Emrakul's
cast trigger as an extra turn in the package exception. Its rebuilt
fixed-hand and heavy tests are pending; v54 remains off.

The v54 free-bottoming heavy seed-14411 pair finished T6→T4 and
5,676,230→4,490,183 charged units (−20.90%). Its bottom choice changes:
control bottoms Blood Sun and Rot Farm, while trial bottoms Copperline
Gorge and Rot Farm and keeps Sun. This is the same visible keep-Sun
direction seen in earlier order trials, but the free-run result does
not establish an in-play gain. The v55 correction must replay both
locked bottoms and the known seed-12933 direct Emrakul win before a
broader screen.

The v55 Emrakul correction still delays the locked seed-12933
Revelation-bottom hand T4→T5, although all 12 first-winning-turn
references pass. The three seed-14411 locked bottoms keep their
respective T6, T7, and T4 win turns, confirming the free-run T6→T4
move is bottom-choice selection. On seed 12933 the first difference
moves from T1 to T2: after both arms transmute Machinations for Sun,
control plays Rakdos Carnarium and trial plays Copperline Gorge. The
actual control T4 X3 bridge and X10 two-Emrakul finish are now both
admitted, so the remaining delay comes from changed finite-search
valuation of the earlier dual-tutor land choice. Scratch v56 adds a
default-off guard that preserves the full package menu when the
decision root visibly holds both Machinations and Grim. It will be
tested on the fixed hand, all three seed-14411 bottoms, and the heavy
free-bottoming case before any blind screen.

V56's focused same-binary pair confirms the dual-tutor root guard
repairs the locked seed-12933 Revelation-bottom hand T5→T4 and restores
the exact no-prune played digest. Its local cost rises 87,349→194,062
units, essentially the no-prune 194,504 needed to find that line. All
three locked seed-14411 bottom versions retain exact win turns,
digests, and units between V55 and V56, so this guard leaves those
particular in-play routes untouched. The saved first-winning-turn
references pass 12/12. The free-bottoming seed-14411 and full fixed
eight-hand pairs are running to check that the heavy tail saving and
other sensitive hands survive.

V57 compares two Exploration-cut repairs on the same frozen binary,
with the current credited round preserved in both arms. Control keeps
the full menu at dual-tutor roots; trial instead uses the refined
Machinations-before-Grim prune and the missing-Revelation exception.
Its seven focused cases all retain their win turn. Seed 14801 stays T6
with the exact played digest; seed 12969 stays T8 exactly; both locked
seed-13617 bottoms stay T6, though their played digests change. Total
charged units fall 2,200,147→2,121,732 (−3.56%) on this focused set.
The trial is now in a same-binary seed-14800 blind30 pair; no claim
about population cost or quality follows from seven selected hands.

The v56 fixed-eight pair is complete: the guard restores seed 12933
T5→T4 with its control played digest, and the other seven hands have
the same win turns and digests in both arms. It uses 1,654,905 charged
units versus 1,537,994 for the unguarded v55 arm; the extra work is
mostly the restored winning search. The older v43 no-cut fixed-eight
total is 1,689,696 units, so v56 still saves 2.06% on these hands
while keeping their original win turns. Several same-turn digests
change against v43, so this is a cost and win-turn statement, not an
exact line-equivalence statement. The free-bottoming heavy and blind
quality screens remain necessary.

The v56 heavy seed-14411 same-binary pair is complete. Both guarded
and unguarded wide-package arms bottom Copperline Gorge plus Rot Farm,
win T4, and have the exact same played digest. The dual-tutor guard
raises charged work 4,415,341→4,584,536, but this remains 19.23%
below the older no-cut control's 5,676,230 units. The earlier T6→T4
change still comes from bottom selection: all three locked bottom
versions retain their own win turn. A separate seed-14800 blind30 pair
is now running on the v56 binary with both wide-package flags off in
control and both on in trial. That is the quality and population-cost
gate for this package rule.

The independent v56 seed-14711 heavy pair confirms the wide-package
rule reaches a second tail: both arms win T7 with the exact same
played digest, while charged work falls 4,242,492→3,597,784
(−15.20%). This hand's result and bottom stay fixed, unlike seed
14411. A same-binary v58 pair is now testing wide-package pruning
with the future-only Exploration cut and refined paired-tutor rule
combined, to see whether their tail savings add or overlap. The
seed-14800 blind30 quality screen is still the adoption gate.

That v56 blind30 trial's first game, seed 14800/index 0, has a
free-bottoming T6→T7 delay and changes its two-card bottom. Control
bottoms Lotus Field #44 and Grim Tutor #39, keeping Scorched Ruins;
trial bottoms Scorched Ruins #56 and Lotus Field #44, keeping Grim.
Both start with Blood Sun in the kept hand and draw the same card
names through T4; the played trial delays Burgeoning and Sun by one
turn. The v60 paired forced-bottom replay tests **both** versions:
with Field+Grim bottomed, both rules win T6 with the exact same digest
(77,866→75,125 units). With Ruins+Field bottomed, the no-cut arm is
unwon by T8 while the wide-package rule wins T7
(465,756→451,491 units). Thus this observed free-run delay is entirely
the bottomer's changed choice, while the in-play rule improves the
other fixed hand. It is not yet established as clairvoyance; the
bottomer may be misranking visible roles under finite search. The
remaining blind games and bottom-choice mechanism must be inspected
before deciding how to refine the prune.

V62 traces the **same seed 14800 bottoming run** with `MTG_BOTTOM_TRIAL_TRACE=1`
on both arms of the frozen v56 binary. Of 21 legal-subset rollouts, the
Field+Ruins removal scores T6 in both arms. The Field+Grim removal scores
T5 without the wide-package cut, but misses the strict T5 cutoff with it.
That single forecast change flips the selected bottom. These are
forecasts on a library deliberately blinded by `RolloutWinTurnFrom` under
`MTG_SEARCH_BLIND_UNKNOWN=1`; they are not predictions on the actual
draw sequence. The corresponding fixed-hand replays above establish the
realised outcomes. The mechanism is a lost T5 *sampled* continuation,
not a proved in-play loss of the Field+Grim T6 line. We still need to
identify what the T5 continuation uses before deciding whether the
package cut is too broad.

The v56 blind30 also exposes seed 14817/index 17: free bottoming changes
from Carnarium+Blooming Marsh (T4 win, keeping Scorched Ruins) to
Scorched Ruins+Carnarium (T8 win). The T4 line uses the retained Ruins
after Blood Sun. V63 tests both fixed bottom versions under both rule
settings; the free-run difference alone cannot identify an in-play
package failure.

V63 confirms both versions of the seed 14817 hand. With
Carnarium+Marsh bottomed, both arms win T4 with the exact same digest
`8f03ce3c03f4812f` (52,512→38,936 charged units). With
Ruins+Carnarium bottomed, both win T8 with the exact same digest
`14421006ecaf4151` (92,809→92,309 units). The observed free-run
four-turn delay is again exclusively a changed bottom choice; the
wide-package rule preserves the T4 continuation once that hand is
held. V64 now traces the two bottoming forecasts on this seed.

V64 identifies the seed-14817 forecast flip. In the blinded bottom
trials, removing Carnarium+Marsh scores T5 without the wide cut but
misses the strict T5 cutoff with it; removing Ruins+Carnarium scores
T7 without the cut and T6 with it. Both arms try 16 legal-subset
rollouts. The cut thus changes which *sampled future* the bottomer
prefers, while V63 shows that each fixed hand has the same realised
play result in both arms. This mirrors seed 14800's mechanism; it is
not evidence that the T4 continuation itself was pruned.

The v56 seed-14800 blind30 pair is complete. Free bottoming changes
four win turns: index 0 T6→T7, index 1 T7→T6, index 17 T4→T8,
and index 19 unwon by T8→T7. Mean scored turn worsens
6.1333→6.2000 and charged units rise 23,488,440→26,032,033
(+10.83%). Seed 17 alone adds 2,799,298 units, exceeding the net
2,543,593-unit increase; its fixed-bottom A/B above shows this is
predominantly the cost of choosing the slower kept hand, not cost
inside the same hand. The v56 package cut therefore fails the current
free-bottoming screen even though it saves work on several fixed hands.

The v57 future-only Exploration plus paired-tutor exception pair also
completed its disjoint blind30 screen. All 30 win turns match its
future-only Exploration control, but charged work rises
23,208,654→23,605,451 (+1.71%). Index 26 adds 335,250 units and
index 0 adds 147,855. The refined tutor rule is useful on the seven
focused cases but does not yet save net work on this wider sample.

The fourth v56 changed win result, seed 14819/index 19, is also a
bottom-choice change. V65 locked both versions: with Field+Ulamog
bottomed, both arms are unwon by T8 with the exact digest
`02ca13e61babe526` (235,440→236,177 units); with Field+Rot Farm
bottomed, both win T7 with the exact digest `8d997ed4918d8921`
(296,694→295,915 units). Seed 14801/index 1 had no mulligan and is
therefore a genuine in-play T7→T6 improvement. Across the four
changed win results in this blind30, the wide-package cut has one
in-play gain and three bottom-choice effects; all six fixed-bottom
replays for the latter preserve their own win turn and exact digest.

V66 tests a principled exception to the v56 package cut. A wide
package without replacement Revelation can still bridge into the
next extra turn if it holds or fetches Grim Tutor alongside an
extra-turn route. The new default-off
`MTG_BLOODSUN_REV_WIDE_ALLOW_GRIM_BRIDGE` flag retains such packages;
the v56 predicate and dual-tutor root guard stay on in both A/B arms.
This directly tests the user's proposed “Warp now, tutor Revelation
next turn” route. The candidate passes all 12 saved first-winning-
turn references. Paired free-bottoming seeds 14800 and 14817 and
the heavy seeds 14711 and 14411 are running on a frozen v66 binary.

The v66 heavy pairs preserve both win turns and exact played digests.
Allowing the Grim bridge raises seed 14711 charged work
3,597,784→3,679,928 (+2.28% within the wide-cut arm) and seed 14411
4,584,536→4,596,253 (+0.26%). The exception is therefore modestly
costly on these tails but retains most of v56's local savings against
no-cut. Its usefulness depends on repairing the blind bottom-choice
counterexamples; the focused free-bottoming pair is still running.

The v66 focused pair finishes with **no repair**: both arms bottom
Ruins+Field and win T7 on seed 14800 with the same digest
`bcc72f83e41e31e6` (3,598,094→3,598,069 units), and both bottom
Ruins+Carnarium and win T8 on seed 14817 with the same digest
`14421006ecaf4151` (5,101,656→5,101,523 units). The Grim bridge
is a legitimate route to retain, but it is not the missing sampled
continuation in either counterexample. It stays default off; a
targeted capture of the blinded bottom trials is now running to
identify what those winning forecasts actually used.

V68's opt-in GameLogger capture validated exact V62/V64 bottom-trial
scores, then exposed the played sampled continuations. Seed 14800's
Field+Grim-bottom control trial wins T5 after a T3 Dimir Machinations
draw and T4 Time Warp: on the extra T4 it Grim Tutors into an X=3
Revelation, then uses X=12 on T5. Under the wide cut, the same sampled
hand instead casts a second Blood Sun on that extra T4, Grim Tutors,
and delays Revelation to T5; it misses the strict T5 bottom-trial
cutoff. Seed 14817's Carnarium+Marsh-bottom control trial wins T5
after keeping Ruins in hand, casting Blood Sun on T4 and chaining
X=3 then X=11 Revelation on T5. Under the wide cut, it first changes
the T2 land order, plays a different T3 land, delays Sun until T5,
and misses the T5 cutoff. These are **early setup valuation changes**
from a narrowed future package menu, not a direct refusal of the
winning package on the line that the control actually played. Both
sampled lines also depend on specific unseen draws, so they do not
establish a guaranteed win from the kept hand.

V69 is testing a targeted default-off root guard: retain the full
future wide-package menu when Scorched Ruins is held at the decision
root and the active-Sun/Revelation engine is incomplete there. This
covers both captured setup roots while leaving the rule active at a
root that already has both active Sun and Revelation. The predicate
uses the existing root Sun and Revelation snapshots plus a new
root-hand Ruins snapshot; the source is scratch-only pending paired
quality and cost results.

V69's first-winning-turn handoff sweep passes all 12 saved references.
The same frozen binary is now running the two affected free-bottoming
hands, the fixed-eight sentinel set, and paired heavy seeds 14711 and
14411. No bottoming depth, budget, or unit cap is changed.

The v69 fixed-eight pair preserves **all eight exact win turns and
played digests**. Charged work rises 1,654,905→1,667,771 (+0.78%)
within the wide-cut arm, mostly seed 13617's fixed T6 hand
(1,221,598→1,234,596). This is a small cost for keeping the pre-combo
Ruins setup menu; the free-bottoming and heavy-tail pairs will decide
whether the guard earns it.

The v69 heavy pairs preserve exact win turns and played digests, but
the guard is too broad for these tails: seed 14711 rises
3,597,784→4,100,740 units (+13.98%) and seed 14411 rises
4,584,536→5,401,488 (+17.82%) within the v56 wide-cut arm. Both
free-run bottoms and play lines remain fixed. The extra work is
speculative package search in bottoming and later setup roots, not a
different realised hand. The focused repair result is still pending;
if it succeeds, a narrower guard must preserve the early roots that
actually diverged without reopening every Ruins-holding trial root.

The v69 focused free-bottoming pair is split. Seed 14817 is repaired:
the guard bottoms Carnarium+Marsh, keeps Ruins, and wins T4 with the
exact earlier winning digest `8f03ce3c03f4812f`, while charged work
falls 5,101,656→2,214,269 units. Seed 14800 remains T7 with the same
Ruins+Field bottom and digest; work falls slightly
3,598,094→3,584,005. In its captured T4 extra-turn root the relevant
Ruins has **already been played**, so the hand-only V69 predicate does
not cover it. The one-hand repair more than offsets the two known
heavy-tail cost increases in these three cases, but a disjoint 30-game
screen is required to judge net cost and quality.

V70 narrows the guard around the captured root resources. The seed
14817 case is a pre-Sun decision with Ruins **and Revelation held**;
the seed 14800 case is an active-Sun extra-turn decision with Ruins
**already on board**, Grim Tutor held, and Revelation absent. Two
new default-off flags independently admit those root shapes while
the broad v69 flag stays off. This excludes many unrelated Ruins
roots that cost v69 0.50–0.82 million extra units in the heavy cases.
The v70 optimized build and same-binary pair are pending.

The v70 binary passes all 12 saved first-winning-turn handoffs.
Paired free-bottoming seeds 14800/14817 and heavy seeds 14711/14411
are running at full depth 5/budget 20 with no bottom-evaluation
override. The V69 broad-guard blind30 remains in progress as a
separate comparison.

V70's first heavy result is mixed: seed 14711 preserves exact T7
digest `60a4143cc1dad4bb`, but charged work rises
3,597,784→4,021,976 (+11.79%) within the wide-cut arm. This is
less reopening than V69's 4,100,740, but still large. A separate
same-binary check of the pre-Sun and board-Grim guards is planned to
identify which one causes the extra search. Seed 14411 and the two
focused bottoming cases are still running.

V70's second heavy pair preserves seed 14411's exact T4 digest and
raises charged work only 4,584,536→4,588,453 (+0.09%), a large
improvement over V69's 5,401,488. Thus the narrowed root conditions
remove most of the excess work on this tail. V71 is separately pricing
the two conditions on seed 14711, where V70 still adds 424,192 units.

V70 repairs the first affected free-bottoming hand, seed 14800:
the narrowed guards bottom Field+Grim, keep Scorched Ruins, and win
T6 with the exact prior winning digest `8c7dfee5f89c6890`.
Against its same-binary v56-wide control (Ruins+Field bottom, T7),
charged work falls 3,598,094→2,801,938 (−22.13%). Seed 14817's
guarded replay is still running. This validates that the
battlefield-Ruins/Grim root condition reaches the captured T4
extra-turn decision which v69's hand-only guard missed.

The second V70 focused hand is repaired too. Seed 14817 now bottoms
Carnarium+Marsh, keeps Ruins, and wins T4 with the exact earlier
digest `8f03ce3c03f4812f`; charged work falls
5,101,656→2,214,269 units. Both v56 free-bottoming delays thus
recover under the two narrow root conditions, while the fixed-hand
win lines were already preserved. A same-binary disjoint seed-14800
blind30 pair has started to detect other quality changes and measure
net charged work before any adoption.

The V70 fixed-eight pair preserves all eight win turns and lowers
total charged work 1,654,905→1,653,945 (−0.06%). Seven played
digests match. The seed-13006 fixed control-bottom hand still wins
T4 but changes its line: control casts an X=9 Revelation, develops
Fastbond and Lotuses, then Emrakul; V70 takes a Time Warp/attack
route on that turn. This is a real same-turn search reranking, so a
matching win turn alone does not imply identical play. The saved
first-winning-turn references remain 12/12.

The v58 same-binary seed-14711 combination test preserves the exact
T7 played digest and reduces charged work 3,597,784→2,916,775
(−18.93%) when the future-only Exploration and refined paired-tutor
rules are added to the v56 wide-package cut. Against the no-cut
4,242,492-unit control, the combined reduction is 31.25% on this
tail. This is additive local evidence, not a population speed ratio;
host contention makes process CPU unsuitable for that claim. V59 is
checking the combined flags against the eight fixed hands and all 12
saved first-winning-turn references before a direct blind30 pair.

The v59 combined frozen-binary checks pass all 12 saved first-winning-
turn handoffs and all eight fixed-hand win turns. Against the same
binary with all new flags off, the fixed-eight total falls
1,689,696→1,615,993 charged units (−4.36%). Seed 13006's T4
control-bottom hand and seed 13617's T6 hand take different same-turn
played lines; the other six match their control digests. A direct
seed-14800 blind30 no-cut-versus-combined pair is running, alongside
a seed-14411 heavy pair to check whether the two tail prunes add on
that hand as well. Neither rule is adopted before these quality and
cost results.

Through index 18 of that combined blind30, the arm retains the v56
free-bottoming delays at indices 0 (T6→T7) and 17 (T4→T8) and the
index-1 gain (T7→T6). The extra Exploration/tutor rules have not
repaired the changed bottom choices. The first-winning-turn reference
and fixed-eight checks still pass, but the disjoint quality screen
must finish before a net assessment.

The v59 combined seed-14800 blind30 pair is complete. Its four changed
win results exactly match v56's set: index 0 T6→T7, index 1 T7→T6,
index 17 T4→T8, and index 19 unwon by T8→T7. Mean scored turn worsens
6.1333→6.2000 and charged work rises 23,488,440→25,976,719
(+10.59%). The combined rule saves a small amount against v56's
26,032,033 units on this same sample, but seed 17 alone adds
2,779,689 units against no-cut. The combination does not pass the
current free-bottoming quality or cost screen; it remains default
off while the bottom-choice mechanism is refined.

The v59 combined heavy seed-14411 pair keeps the same free-bottoming
shift as the wide-only trial: no-cut bottoms Sun and wins T6 at
5,676,230 units; combined bottoms Copperline, keeps Sun, and wins T4
at 5,215,622 units. This is only an 8.11% saving, smaller than the
wide-only guarded arm's 4,584,536 units on the same hand. Thus the
Exploration/tutor combination helps seed 14711 but adds search work
on seed 14411. The disjoint blind batch will determine its net value.

V43's seed-14411 heavy pair is an exact no-op: both arms win T6 with
digest `5aab35a114738b9f` and 5,676,230 charged units. Its large
active-Sun Revelation package fan is outside this pre-Sun, no-root-tutor
predicate. The three profiled heavy cases therefore show one large
targeted saving (14412), one small saving (14495), and one untouched
tail (14411); a different branch cut is needed for broad gate headroom.

After the V43 trial, the scratch source now avoids even computing its
root non-sacrifice-land snapshot when the default-off flag is unset.
The rebuilt v45 binary replays seed 14412 with the exact prior V43
same-binary outcomes, digests, and charged units:
4,885,586→3,416,748. This confirms the housekeeping edit did not
change the branch cut's measured behavior. The 100-game quality
holdout still uses the frozen v43 binary and is unaffected.

The existing nested-round win stop already implements the safe part
of the proposed "prove a win, then skip the remaining wide list"
idea: after a verified win in the current nominal round it stops
scoring later candidates. The v38 censuses show it is active, not
missing: seed 14411 records 375 stopped lists and 21,359 skipped
candidates; seed 14412 records 223,299 lists and 12,756,217 skipped
candidates; seed 14495 records 1,893 lists and 64,568 skipped
candidates. These counts refer to nested candidate lists, not unique
game states. The remaining 5.1M-unit pre-Sun seed 14412 cost exists
*after* that stop, so a new go-off front would need to make the win
visible earlier in the list or reduce the speculative nonwinning
continuations. A broad duplicate stop would not remove this tail.

A capped diagnostic on seed 14495 further limits the wide-package
claim. Its first 60 Revelation-X observations with `xmax>=5` are
all in Sun-active states (X 5–32), often later speculative
rollouts. Of the first 40 candidate lists with at least 100 plans,
39 have Sun on the board and 37 are nested at rollout depth at
least two; only three lists contain any Revelation plan and only
two have `rev_x>=6`. One 216-plan list is mostly Time Warp plans
with no Revelation. This is a deliberately first-print-capped
sample, not a population estimate. It shows why a wide list alone
is not proof that a castable X≥6 Revelation was missed at that node.

The round-win stop runs in the candidate scoring loop, **after** the
candidate list has already been built. It therefore explains why
millions of skipped candidate scores can coexist with millions of
Revelation package emissions. In the three v38 heavy censuses,
`u_enum_charge` accounts for only 0.1% (14411), 3.5% (14412), and
0.4% (14495) of charged units, whereas candidate scoring, rollout
steps, and greedy fallback dominate the charged work. Emission may
still matter to real CPU time because those counters do not price
every package operation. A future broad speedup would need to
measure CPU as well as units if it makes package construction lazy.

V46 is a new default-off Revelation package trial focused on
pre-Sun Scorched Ruins. The autonomous land menu never plays Ruins
before Sun; unlike Lotus, it has no pre-Sun colour-access exception.
When Sun is absent from hand and battlefield but still searchable,
the trial rejects a Revelation package containing Ruins unless the
same package fetches Sun. It leaves all Lotus packages, held-Sun
packages, and Sun-containing packages untouched. This is a
non-clairvoyant setup judgment, not a rules proof: a particular
future may naturally draw Sun and reward having fetched Ruins early.
The earlier broad big-land/Sun rule had visible timing failures, so
V46 will first run saved winning-turn references, the fixed hand
set, and the known heavy pre-Sun games before a blind cost screen.

V46's first four-hand same-binary sentinel pair preserves all win
turns. The two locked seed-14304 bottoms remain T6 and T7 with exact
played digests (the Field-bottom hand saves 1,186 charged units);
seed 8613 remains T5 with its digest and saves 262 units. Seed 10420
remains T7 but changes its T2 line: the trial plays City of Brass and
Burgeoning where control passes, and charged units rise
752,242→784,432. Both arms made the same mulligan and bottom choices,
so this is an in-play search change, albeit not a win delay. All 12
saved first-winning-turn references pass. The fixed-eight pair and
heavy seed-14412 pair are running before any broader screen.

V46's fixed-eight pair preserves every win turn and played digest,
but charged units rise 1,697,910→1,707,715 (+0.58%). Three hands
pay a small extra search cost; none saves appreciably. Seed 14495
is being paired alongside 14412 to determine whether the known
large pre-Sun Revelation trees benefit enough to warrant further
work on this rule.

V46's free-run seed 14495 pair remains unwon by T8 and saves
2,967,797→2,868,584 charged units (−3.34%), but the played digest
changes. The mulligan attempts match, while the five-card bottom
differs: control bottoms Lotus Vale #45 and Lotus Field #44; trial
bottoms Lotus Vale #45 and Exploration #27. This comparison mixes
bottom selection with in-play search. Both fixed versions are now
being run under both arms before assigning any quality or cost effect
to the package rule.

Both locked seed-14495 bottom versions remain unwon by T8 with
identical played digests in both V46 arms. The Vale+Field-bottom hand
uses 44,975→44,780 units; the Vale+Exploration-bottom hand uses
111,230→111,260. Thus the free-run digest change is entirely bottom
selection, and its ~2.9-million-unit cost is dominated by the full
bottoming search rather than either fixed in-play replay. The V46
package rule changes that underlying bottoming search; no bottoming
depth or budget was reduced. Seed 14412 still needs its trial result.

The seed-14412 pair finished with the same unwon-by-T8 result and
exact played digest. Charged units fall 5,065,475→5,025,354
(−0.79%). Process CPU is 505,890→622,746 ms in this overlapping
pair, but other same-binary replays on this host show large CPU-time
variation, so that increase is not attributable to V46 alone. The
V46 implementation scans all target classes on every full package
being tested; its unpriced overhead remains a risk. The deterministic
branch reduction is too small in this heavy pre-Sun case to advance
the 3× gate materially. Seed 14495 saves 3.34% units in the
free run but changes bottom choice, while its locked in-play hands
barely change. V46 therefore stays default off; the measured
mechanism suggests an earlier partial-package cut or cached context
would be required before revisiting this specific predicate.

V44's four-hand same-binary pair and 12 saved first-winning-turn
references pass. The seed-14301 Machinations-bottom hand is restored
to its control T5 and exact digest, and the seed-14317 identical kept
seven is restored to T7 with exact digest/units. Both seed-13617
locked bottoms retain the v42 result: Copperline T6 exact, Lotus Vale
T6→T5. The visible-route guard therefore repairs both known play
regressions without losing that local gain. Seed 14411 and a broader
sample must establish whether it retains enough cost benefit.

V44's eight fixed-hand pair also preserves every win turn. Charged
units rise 1,697,910→1,762,477 (+3.80%); several same-turn digests
change. This is less overhead than v42's +4.51% on the same hands but
still not a cost win. The seed-14411 heavy pair is ongoing, and the
four earlier free-run delayed indices are being replayed to check the
bottoming policy under the narrower eligibility rule.

V44's seed-14411 free-run heavy pair is a larger improvement than v42:
5,676,230→4,037,561 charged units (−28.87%) and T6→T4. The trial
bottoms Copperline Gorge #17 with Rot Farm #35, keeping held Blood
Sun; control bottoms Sun #1 with Rot Farm #35. Trial casts held Sun
on T2, Grim Tutors for Revelation on T3, and wins T4. This is a
visible, non-clairvoyant route to an earlier win, but the comparison
also changes the bottom and shuffle. Sun, Copperline, and the earlier
v42 Machinations bottom versions are all being locked and paired
under both v44 arms before attributing any in-play gain. The
30-game evidence for v42 showed why a favorable single heavy case
cannot justify the order change by itself.

All three fixed seed-14411 bottom versions confirm that attribution.
Sun+Rot Farm bottomed wins T6 with the same digest in both arms
(96,032→96,531 units); Machinations+Rot Farm bottomed wins T7
identically (77,947 units both); Copperline+Rot Farm bottomed wins
T4 identically (31,521 units both). The free-run T6→T4 improvement is
entirely the bottoming search selecting the visibly stronger
Copperline-bottom hand, not a new in-play line on a fixed hand.
The non-clairvoyant quality case is still plausible because keeping
Sun enables a T2 cast without relying on a later hidden draw, but
the bottomer's expected-value behavior needs broader validation.

The V44 free-run replay of the four v42 delayed indices is now
partially complete. Index 1 returns to the exact control T5 path and
index 17 returns to the exact T7 path. Index 4 still selects the
Lotus-Field-bottom hand and wins T7 instead of control's T6
Tomb-bottom hand. Both fixed versions keep their own win turn and
digest in both arms, so this residual loss is in bottom-choice
valuation, not in-play execution. The initial hand has Revelation
and Burgeoning but no Sun; a later Sun-active speculative decision
inside bottoming can still trigger V44's visible-route condition.
Index 23 and the paired total remain pending. V44 stays default off.

The two fixed seed-14304 hands share draws through T5, including a
T3 Blood Sun draw and T4 Time Warp draw. With Overgrown Tomb bottomed,
Lotus Field remains in hand and is deployed on T3 before Sun is cast;
Sun is cast T5 and the Warp/Revelation chain wins T6. With Lotus
Field bottomed, T3 has no land play, Sun is cast T6, and the game
wins T7. The kept Lotus's early mana role is visible in the play
trace; the bottomer did not select it under V44 even though it is
material to the setup. The fixed replay therefore identifies a
mechanical land-valuation failure, not merely an unexplained digest
or proof of clairvoyance.

The fourth V44 free-run replay, seed 14323/index 23, returns to the
control's T7 win and exact play digest; its charged units move
1,831,657→1,836,750. The four checks therefore repair the earlier
index-1 and index-17 in-play losses and index-23 bottom-choice loss,
but leave index 4's T6→T7 bottom-choice regression. This is a
specific unresolved quality counterexample; V44 remains scratch-only.

Attribution limit, corrected after the V62/V64 trial audit: these
same-binary pairs set `MTG_SEARCH_BLIND_UNKNOWN=1`. Although
`MTG_NC_BLIND_BOTTOM` is off, `RolloutWinTurnFrom` calls
`blindsearch::BlindInPlace` on **each whole bottom trial**. The
bottomer therefore evaluates each removal on one common blinded
future, rather than on the actual post-bottom draw order.
`MTG_NC_BLIND_BOTTOM` is a separate K-sample averaging policy.
No bottom-evaluation depth, budget, or unit override was used, so
the full play settings stayed in force. The fixed seed-14304 trace
proves why the realised future favors keeping Lotus Field; it does
not by itself prove which bottom is best over unseen draws. V44's
free-run T4 gain and index-4 T7 delay are bottom-selection effects
under a single blinded sample, while the fixed seed-14301 and
14317 play losses under v42 remain genuine in-play regressions.

V71 isolates the V70 seed-14711 heavy cost. With only the pre-Sun,
Ruins-held, Revelation-held root guard, the T7 line and digest stay
exact but charged work rises 3,597,784→4,021,976. With only the
active-Sun, Ruins-on-board, Grim-held root guard, the result stays at
3,597,784 units. All 424,192 extra units come from the pre-Sun
condition. V72 therefore adds an active Exploration requirement to
that condition, matching seed 14817's captured setup root, while
retaining the board-Grim condition for seed 14800. This remains an
opt-in scratch candidate pending the paired results.

The V69 broad root guard also causes a real in-play T6→T7 delay on
seed 14801, which has no mulligan. Both arms cast Blood Sun on T5.
The control then deploys Rakdos Carnarium, Lotus Vale, Lotus Field,
and two Scorched Ruins before T6, allowing an X=12 Revelation and a
T6 win. The broad-guard arm defers those lands, begins T6 with an
X=4 Revelation, and needs a T7 attack to finish. The changed
land-development choice is the mechanism; this is not a bottom-choice
artifact. V72 must avoid that delay in its blind30 pair before it can
be considered.

The V72 same-binary locked-bottom pair covers **both versions** of
each of the three changed hands (seeds 14800, 14817, and 14819).
All six preserve their exact win turn and played digest under the
guard. Seed 14800's Field+Grim and Ruins+Field bottoms stay T6 and
T7; seed 14817's Carnarium+Marsh and Ruins+Carnarium stay T4 and T8;
seed 14819's Field+Ulamog and Field+Rot Farm stay unwon and T7.
Charged units change only for the two hands whose setup roots need
the full menu: 75,125→77,585 for 14800 Field+Grim and
38,936→52,512 for 14817 Carnarium+Marsh. The other four counts
match exactly. This confirms a bottom-selection effect in the free
runs without hiding a fixed-hand play regression; free bottoming,
reference, and blind30 checks are still pending.

V72 passes all 12 saved first-winning-turn handoffs. The focused
same-binary seed-14801 pair also keeps the exact T6 digest
`cadadac668b9d435` and 374,638 charged units in both arms. The
narrower guard therefore avoids V69's T6→T7 land-development loss
on that no-mulligan hand. Its heavy-tail and broader blind30 costs
remain to be measured.

V69's disjoint 30-game pair finishes at 26,032,033→23,056,502
charged units (−11.43%) and mean win turn 6.20→6.10. Exactly two
win turns change: seed 14817 improves T8→T4 after choosing the
Carnarium+Marsh bottom, while seed 14801 regresses T6→T7 on the
same kept hand through deferred T5 land deployment. The net aggregate
looks better, but the real in-play delay makes this broad rule an
unsafe adoption candidate. V72's narrower guard is now running the
same disjoint blind30 pair.

V72's focused free-bottoming pair repairs **both** V56 changed
hands with the stricter root shape. Seed 14800 switches from the
Ruins+Field bottom/T7 to Field+Grim/T6, with the exact prior winning
digest `8c7dfee5f89c6890`; charged work falls
3,598,094→2,832,576. Seed 14817 switches from
Ruins+Carnarium/T8 to Carnarium+Marsh/T4 with exact digest
`8f03ce3c03f4812f`; work falls 5,101,656→2,289,781. Together
these two free runs save 3,577,393 charged units. Each of the four
corresponding fixed bottom versions retains its exact line in the
same-binary pair above.

The V72 seed-14711 heavy pair also preserves the exact T7 digest
`60a4143cc1dad4bb` and **identical 3,597,784 charged units** in
both arms. Requiring active Exploration at the pre-Sun root removes
the entire 424,192-unit V70 guard penalty on this heavy case while
retaining the seed-14817 repair. Seed 14411, fixed-eight sentinels,
and blind30 are still running.

V72's fixed-eight pair preserves all eight win turns. Seven played
digests match; the seed-13006 control-bottom hand retains T4 but
changes from the Revelation/Emrakul route to the Time Warp/attack
route, as V70 did. Total charged work is virtually unchanged,
1,654,905→1,654,781 (−124 units). This sentinel set therefore
finds no delayed win and no meaningful cost increase.

V72's second heavy pair, seed 14411, preserves the exact T4 digest
`168215b0f6fcdf36` and changes charged work only
4,584,536→4,588,531 (+0.09%). The broad V69 guard had added
816,952 units here; the narrower pre-Sun condition avoids that
large penalty. The two 30-game pairs are still running.

V73 is a separate default-off follow-up in the scratch provider.
It lowers the wide-package replacement-Revelation threshold from
six fetched cards to five while retaining V72's root exceptions and
the existing visible finisher/extra-turn exception. This tests
whether X=5 setup packages can be narrowed without losing the
held-piece continuations the user identified. A build is queued;
saved first-winning-turn references and both locked bottom versions
will be checked before any population claim. V72's frozen-binary
screens are unaffected by this source experiment.

V70's completed seed-14800 30-game pair provides a broader comparator:
26,032,033→22,503,151 charged units (−13.56%) and mean result
6.20→6.0333. Only seeds 14800 and 14817 change win turn, T7→T6
and T8→T4, respectively; both changes follow different bottom
choices. No other game changes win turn or bottom choice. V70 still
has the 424,192-unit seed-14711 heavy penalty, so V72's narrower
Exploration condition is the candidate to judge next against its
own complete 30-game and held-out pairs.

V73 passes all 12 saved first-winning-turn handoffs. Its same-binary
six locked-bottom pair preserves every win turn: the two versions
each of seeds 14800, 14817, and 14819 remain T6/T7, T4/T8, and
unwon/T7, respectively. Five played digests match. The seed-14819
Field+Rot Farm hand still wins T7 but changes its T7 route: control
plays Carnarium, then Fastbond and an X=11 Revelation; the X=5 arm
starts with Lotus Field and chains X=5 Revelations. This is a real
in-play reranking, not a bottom-choice difference. Total charged
work falls 1,205,989→1,189,202 (−1.39%) over the six fixed hands.
The free-bottoming and heavy-tail checks are pending before a 30-game
screen can justify this deeper package cut.

The V73 eight-sentinel pair also preserves all eight win turns and
uses 1,654,781→1,485,857 charged units (−10.21%). Seven played
digests match. The changed seed-13617 digest is **not a fixed-hand
play comparison**: this sentinel has free bottoming, and the X=5
arm bottoms two Golgari Rot Farms instead of Rot Farm plus Lotus
Vale. Both lines still win T6, but the bottom change explains why
their later lands and Revelation chain differ. A new same-binary
pair locks each bottom separately before making any in-play claim.

V72's disjoint seed-14900 30-game pair is outcome- and digest-identical
in all 30 games, with no changed mulligan bottom. Charged work rises
16,172,369→16,306,044 (+0.83%). The root guard is rare in this set,
and its extra package search slightly outweighs any savings. The
seed-14800 V72 trial is still running; its net cost across disjoint
samples must be judged after that result, rather than extrapolating
from the two focused repairs.

The seed-13617 locked-bottom V73 pair finds a hidden in-play loss.
With Rot Farm+Lotus Vale bottomed, V72 wins T6 but the X=5 cut
wins T7 (141,316→121,657 charged units). The lines match through
the T3 Machinations→Blood Sun transmute. At T4, the control uses
Grim Tutor to fetch Scorched Ruins and casts Blood Sun T5; the X=5
arm casts the held Blood Sun T4, then spends T5 Revelation X=3 on
Ruins and T6 Grim Tutor on a replacement Revelation. The extra
setup step leaves only two Emrakul attacks in round six, so it
finishes T7. The same hand with two Rot Farms bottomed stays exact
T6 in both arms (72,077→71,747 units). This is a real fixed-hand
search delay despite the V73 free-bottoming sentinel remaining T6;
the free run changed bottoms and masked it. V73 requires a narrower
root exception before population testing.

V74 adds that exception behind a separate default-off flag: preserve
the full speculative package menu at a pre-Sun decision root when
Blood Sun, Grim Tutor, and Revelation are held but Scorched Ruins is
not. This is the visible seed-13617 resource shape: Grim can fetch
the missing high-mana land before Sun is cast. It does not force
the Grim line; it restores the candidate valuations that let search
choose between the Grim setup and immediate Sun. The build is
running; both locked seed-13617 hands, the saved references, and
the earlier fixed sentinels will be checked before a population run.

The V73 seed-14711 heavy pair preserves its exact T7 digest
`60a4143cc1dad4bb` and saves 3,597,784→3,555,531 charged units
(−1.17%). This is a modest additive cost gain; it cannot offset
the locked seed-13617 T6→T7 loss without the V74 refinement.

V72's seed-14800 30-game pair is complete. Charged work falls
26,032,033→22,535,273 (−13.43%) and loss-penalized mean win turn
improves 6.20→6.0333. The **only** changed win turns and bottom
choices are index 0/seed 14800 T7→T6 and index 17/seed 14817
T8→T4. Seed 14801 stays at its exact T6 line; the broad V69
land-development regression is absent. Together with the disjoint
seed-14900 pair (all 30 play digests and outcomes unchanged,
16,172,369→16,306,044 units), V72 uses 42,204,402→38,841,317
units across 60 games (−7.97%). This is a quality-clean local
improvement and a meaningful package-search reduction, but it is
not enough by itself to close the prior 4.94× versus 3× Hinata
full-settings admission gap. Full play bottoming remained enabled
at depth 5/budget 20 in every arm.

V74's rebuilt binary passes all 12 saved first-winning-turn
handoffs. Its paired locked seed-13617 bottoms confirm the intended
repair. With Rot Farm+Lotus Vale bottomed, the X=5 arm without the
new root guard wins T7, while the guard restores the exact prior
T6 played digest `7a25ff58beaea7bd` (121,657→141,010 units).
With two Rot Farms bottomed, both arms retain the exact T6 digest
`408a8524134cd9e6` and 71,747 charged units. The exception
therefore fixes the genuine fixed-hand delay and does not perturb
the alternate locked hand. Broader sentinels and cost screens are
running before any adoption.

The V74 follow-up checks preserve all six locked seed-14800/14817/
14819 hands with **identical win turns, played digests, and charged
units** in both arms (1,189,202 units total). The eight-sentinel
pair also preserves every win turn and digest, including seed
13617's free-bottomed T6 hand; charged work changes only
1,485,857→1,491,248 (+0.36%), from the seed-12933 Carnarium-bottom
T5 hand. Thus the new root exception fixes the specific locked
seed-13617 loss without reintroducing a sentinel delay. A same-
binary seed-14800 30-game pair comparing V72 to V74 has begun.

V74's seed-14711 heavy pair is an exact no-op against the unguarded
X=5 arm: both win T7 with digest `60a4143cc1dad4bb` at 3,555,531
charged units. The new Sun/Grim/Revelation root exception does not
give back V73's 42,253-unit saving over V72 on this tail.

To separate a robust in-play loss from one blind sample, the locked
seed-13617 Rot Farm+Lotus Vale hand was replayed with search-blind
salts 2, 3, and 4 using the frozen V73 binary. For all three salts,
X=6-threshold and X=5-threshold arms win T6 with identical played
digests within each pair. Salt 1 alone produces the T6→T7 change.
The decision is therefore **sample-sensitive**; it is not evidence
that the search saw the actual hidden draw order. The V74 guard
repairs the salt-1 loss while leaving the alternate locked bottom
exact, so the rule can be judged on broader paired outcomes.

V74's two focused free-bottoming cases are exact no-ops versus V73:
seed 14800 stays T6 at 2,786,428 units and seed 14817 stays T4 at
2,204,800 units, with matching played digests. The exception retains
V73's two repairs and their X=5 cost savings. Disjoint 30-game
final-versus-V72 pairs at seeds 14800 and 14900 are running, along
with a seed-14900 no-wide-cut baseline to measure the final rule
against the underlying search rather than only an earlier prune.

V74's second heavy pair, seed 14411, preserves the exact T4 digest
`168215b0f6fcdf36` while the final X=5 cut plus root exception
reduces charged work 4,588,531→4,301,454 (−6.26%) against V72
on the same frozen binary. Together with seed 14711's exact T7
line and 3,597,784→3,555,531 units, these two tails show the
deeper X threshold has real local cost leverage. The disjoint
population pairs must still show that it does not delay other wins.

The same-binary no-wide-cut seed-14900 baseline exposed a serious
counterexample that V72-versus-V56 and V74-versus-V72 screens could
not see. Seed 14902/index 2 keeps the same seven cards with no
mulligan. With the wide cut off it wins **T4**: active Blood Sun and
Exploration on T3, Grim Tutor→Diabolic Revelation, then Revelation
X=3 fetches a replacement Revelation and two Scorched Ruins; the
T4 X=5/extra-turn chain wins. The V72 wide-cut control instead
Grim Tutors for another Ruins on T3, never casts Revelation, and is
unwon by T8. The first divergence is the visible Grim target, not a
bottom choice or changed draw. The V72 board-Ruins/Grim root guard
misses this state because Ruins is **in hand** at the T3 decision.
This invalidates any adoption claim based only on the preceding
V72-versus-V56 win-turn comparisons.

V75 adds a default-off root exception for active Sun and Exploration,
Ruins in hand, Grim held, and Revelation missing. This protects
the immediate Grim→Revelation setup without reopening all active-Sun
roots. Two superseded long screens (V74-versus-V72 seed 14900 and
the duplicate seed-14800 no-cut baseline) were stopped after the
counterexample was identified, freeing two compile slots. The
seed-14900 no-cut baseline and seed-14800 V74 control remain running;
V75 will first be tested on exact seed 14902 and the saved
first-winning-turn handoffs.

The V75 frozen-binary seed-14902 singleton pair validates the
mechanical repair. With the new hand-Ruins guard off, the final
X=5 candidate is unwon by T8 (digest `6baa123acb7c84b2`, 73,555
units). With it on, it wins T4 (digest `7e1f6f32805104af`, 53,983
units). Its **entire action sequence and mulligan sequence** match
the no-wide-cut T4 baseline, not merely the win turn: T3 Grim gets
Revelation, X=3 gets replacement Revelation plus two Ruins, and
the T4 chain finishes. This counterexample is an in-play search
loss caused by the package prune and is repaired by the targeted
root guard. Population checks remain in progress.

V75 passes all 12 saved first-winning-turn handoffs. The other
seed-14900 contrast, seed 14911/index 11, stays at the cut's exact
T3 digest `bafba75fccac9333` and 68,879 units with the hand-Ruins
guard off or on. The no-wide-cut baseline wins T4 there. Thus the
targeted exception restores seed 14902's T4 route without giving
back the cut's separate seed-14911 T3 improvement in these focused
replays. Fixed-bottom and broader population checks are next.

V73's focused free-bottoming pair preserves both repaired lines:
seed 14800 remains exact T6 digest `8c7dfee5f89c6890` at
2,832,576→2,786,428 units, and seed 14817 remains exact T4 digest
`8f03ce3c03f4812f` at 2,289,781→2,204,800 units. These are
same-binary X=6-threshold versus X=5-threshold comparisons with
the V72 root guards enabled in both arms. They do not establish
population quality or cost by themselves.

The V75 six-hand locked-bottom pair is complete. Both arms have
the same winning turn, mulligan sequence, and complete played turn
trace for **each** of the two bottoms of seeds 14800, 14817, and
14819; both arms charge 1,189,202 units in total. The hand-Ruins
exception therefore leaves all six previously
examined bottom versions intact. The completed no-wide-cut seed-14900
30-game baseline versus V72's pruned arm shows one genuine loss:
index 2 changes T4 to unwon by T8, as traced above. Index 11
improves T4→T3. Index 26 changes the chosen bottom but still wins
T5; indices 3 and 27 change played lines but preserve T6 and T4,
respectively. The V75 repair is now being compared with the no-cut
baseline on the full seed-14900 population, using the same frozen
binary and full play settings in both arms.

The seed-14926 bottom-choice difference was tested with both hands
locked, comparing the no-wide-cut search with V75 on the same binary.
Bottoming Lotus Field #43 wins T5 in both arms with identical played
traces, at 76,624→74,817 units. Bottoming Scorched Ruins #57 also
wins T5 in both arms with identical played traces, at 31,070→30,591
units. This confirms the free-run bottom-choice change did not hide
an in-play delay for either actual hand.

V75 also preserves both locked seed-13617 bottoms against the V74
control on the same binary. Rot Farm+Lotus Vale bottomed retains the
exact T6 played trace at 141,010 units in each arm; two Rot Farms
bottomed retains its exact T6 trace at 71,747 units in each arm.
The hand-Ruins guard therefore leaves V74's repaired fixed-hand
counterexample unchanged.

The V74-versus-V72 seed-14800 population screen exposed seed
14803/index 3: V72 wins T5, whereas the X=5 trial is unwon by T8.
Both keep the same mulligan attempt, but V72 bottoms Scorched Ruins
#56 and the trial bottoms Copperline Gorge #15. The trial then has
only Blooming Marsh as a normal first land, cannot cast the Blood Sun
drawn on T4, and does essentially nothing until T8. This is a
visible colour-access failure in the chosen hand, not an in-play
package line already shown to be inferior. Locking **both** versions
of the hand isolates it: the Ruins-bottom hand wins T5 with the exact
same complete played trace under both X thresholds, while the
Copperline-bottom hand is unwon by T8 with the exact same trace under
both thresholds. The X=5 prune changed the bottom forecast or tie
break, not the in-play continuation of either locked hand. A traced
free-bottoming replay is running to identify the forecast difference
before a guard is chosen.

The V75-versus-no-cut seed-14900 screen has exposed a second
bottom-choice delay at seed 14912/index 12: no-cut wins T6, while
V75 wins T8. Both keep the same fourth mulligan attempt. No-cut
bottoms two Explorations and Dimir Machinations, keeping the only
Blood Sun; V75 bottoms one Exploration, Machinations, and **Blood
Sun**. The no-cut line casts that Sun on T3, Grim→Revelation on T4,
and chains on T6. V75 has to Grim→Sun, cannot cast it until T5,
and reaches the Revelation chain on T8. This is a concrete missing-
Sun setup loss rather than a speculative later-turn win. Both
three-card bottom sets are queued as locked hands under the no-cut
and V75 search so the in-play contribution can be separated from
the changed bottom forecast. V75's seed-14902 repair remains exact
through the completed first half of the seed-14900 screen.

The seed-14803 bottom-trial diagnostic identifies the forecast switch.
For the Ruins-bottom hand, the X=6 search forecasts a T8 win; X=5
plays a different line from T1 and forecasts no win by T8. For the
Copperline-bottom hand, X=5 forecasts a T8 win because its **blinded
trial** draws another Copperline Gorge on T1 and yet another on T2;
the actual played game draws Lotus Vale on T1 and never has early red
access. The blinded draws are shared across the two trial arms and
are not the actual game's future. The X=5 prune causes the forecast
reversal, while sampling makes that reversal favor an untenable
actual hand. V76 is testing a narrower X=5 threshold only when the
decision root already has active Blood Sun, retaining X=6 while
selecting the setup hand. This is still a search-prune refinement;
the full-depth bottoming policy and budget remain unchanged.

The full V74-versus-V72 seed-14800 30-game pair is complete. X=5
reduces charged work 22,535,273→22,120,369 (−1.84%) but changes
seed 14803 from T5 to unwon by T8 via the bottom switch traced
above. Two other changed plays remain unwon; seed 14819 remains T7.
The full V75-versus-no-cut seed-14900 30-game screen is also complete:
15,881,032→15,845,652 units (−0.22%), with seed 14911 T4→T3,
seed 14912 T6→T8, and seed 14928 T5→T7. Seeds 14903 and 14926
retain their win turns; index 26 changes its bottom, and its two
locked versions both retain exact T5 lines. Seed 14902 is restored
to the no-cut T4 line. Thus V75 repairs the X=6 wide-cut loss but
the extra X=5 threshold yields insufficient aggregate saving for
these two quality losses. It is **not adopted** in this form.

Seed 14928/index 28 has no mulligan; the X=5 trial delays a
castable held Blood Sun from T2 to T4, choosing Rakdos Carnarium on
T2 instead. The no-cut search casts Sun T2 and wins T5; the trial
wins T7. This is an in-play setup valuation error, not a bottom
choice. The active-Sun-only V76 threshold is designed to leave
the pre-Sun root on X=6, preserving the earlier Sun line while still
testing X=5 after the engine is actually established.

The frozen V76 binary passes all 12 saved first-winning-turn
handoffs. Its focused seed-14928 same-binary pair restores the
no-cut T5 line exactly: the unrestricted X=5 arm wins T7 at 42,441
units, while X=5 only with active Sun wins T5 at 35,042 units,
with the complete T5 action and mulligan traces identical to the
no-cut baseline. The two focused free-bottoming pairs also complete.
V76 restores seed 14803 from unwon to T5 by bottoming Ruins instead
of Copperline; its complete played and mulligan traces match V72's
T5 baseline (730,120→841,408 units versus unrestricted X=5). Seed
14912 changes from T8 back to T6 by keeping Blood Sun; its complete
played and mulligan traces match the no-cut T6 baseline
(1,493,968→2,022,360 units). Those cost increases are the price of
restoring full setup search in those hands. The unchanged full-depth
bottomer now chooses the better visible setup. The disjoint 30-game
V76 population and two heavy-tail comparisons are running to measure
the remaining active-Sun X=5 savings.

The V76 fixed-eight same-binary screen preserves all eight winning
turns. Seven complete played traces are unchanged. The free-bottomed
seed-13617 replay still wins T6 but chooses Copperline Gorge+one Rot
Farm as its two bottoms instead of two Rot Farms; it follows a
different T6 line, so the two hands are being locked and compared
separately. The completed first 13 seed-14900 population games match
the no-cut winning turns except seed 14911, which improves T4→T3;
seed 14912 has restored its no-cut T6 result and seed 14902 its
no-cut T4 result. The population and cost conclusions await all 30.

The V76 known-hand screen is complete. Fourteen locked versions
covering both bottoms of seeds 14800, 14803, 14817, 14819, 14912,
14926, and 13617 have **identical win turns, mulligan sequences,
and complete played traces** against V75 on the same binary;
charged work is 1,890,476→1,912,660 (+1.17%). The newly chosen
seed-13617 Copperline+Rot Farm bottom was also locked separately:
both arms follow the exact same T6 trace at 109,578→109,691 units.
Thus the fixed-eight free-run difference is solely which already
viable hand is selected; neither of its two bottom versions suffers
an in-play delay under V76.

Both V76 heavy-tail replays are complete with the exact same
winning turn, mulligan, and played trace as unrestricted X=5.
Seed 14411 remains T4 and saves 4,301,454→4,208,078 units
(−2.17%); seed 14711 remains T7 and costs
3,555,531→3,559,700 units (+0.12%). Combined, the two tails
save 89,207 units (−1.14%). This is a small local saving, not
the roughly 39% reduction needed to move the old 4.94× gate
ratio down to 3× by itself.

The full V76 seed-14900 30-game comparison against the no-wide-cut
baseline is quality clean: one earlier win (seed 14911 T4→T3), no
later wins, and all 30 games retain their win status. Seed 14902
returns to its exact no-cut T4 line; seeds 14912 and 14928 return
to their exact no-cut T6 and T5 lines. The only other differences
are same-turn played lines at index 3 and a bottom switch at index
26, whose two locked versions both retained exact T5 lines.
However charged work **rises** 15,881,032→16,400,125 (+3.27%).
Thus V76's active-Sun X=5 refinement repairs the visible quality
losses but does not supply net cost headroom on this disjoint set.
The seed-14800 population is still running before any overall
adoption or gate decision.

The full V76 seed-14800 30-game comparison to the guarded X=6
control is now complete. All 30 win turns match. Seed 14818 changes
its bottom but remains unwon; seed 14819 changes its played T7 line;
the other 28 have exact played and mulligan traces. Charged work
**rises** 22,535,273→22,547,619 (+0.055%). Together with the
seed-14900 +3.27% versus no-cut, the active-Sun X=5 threshold adds
no demonstrated population cost headroom despite its heavy-seed
14411 local saving. The guarded X=6 variant (V77) is therefore
being measured directly on both disjoint 30-game sets and the
two-head gate shape before deciding which rule, if any, to keep.

The guarded X=6 V77 seed-14900 30-game screen is complete. It
has the same quality pattern as V76: seed 14911 improves T4→T3,
no delayed wins, and the seed-14902, 14912, and 14928 repairs
remain exact. Charged work is 16,359,208 units, versus 16,400,125
for V76 and 15,881,032 for no-cut. X=6 saves 40,917 units against
V76 here but is still 3.01% more expensive than no-cut on this
disjoint set. The seed-14800 and actual gate-shape pairs remain
necessary to judge the combined rule.

The V77 no-wide-cut control of the actual true-two-head depth-5/
budget-20 seed-2002 gate shape completed at 18,030,718 charged
units over 30 games. The five largest game costs are indices
2 (2,453,298), 26 (2,324,718), 6 (2,087,980), 7 (2,078,767),
and 22 (1,460,650); together they are 57.7% of this sample's
work. This is a same-binary control for the guarded X=6 arm now
running, not a new core-ms gate verdict. Its changed hot-index
ranking also means subsequent profiling should use these cases
instead of the older pre-prune tail list.

V77's guarded X=6 seed-14800 30-game screen is complete: every
game has the **exact same winning turn, mulligan sequence, and
complete played trace** as the V72 X=6 control. Charged work is
22,535,273→22,548,168 (+0.057%) from the additional root guards.
Together with V77's quality-clean but +3.01% cost on seed 14900,
the wide-package rule is not a broad cost win in these two disjoint
sets. The true-two-head gate-shape same-binary control is 18,030,718
units; its guarded arm remains running.

The default-off V78 pending-Time-Warp cast trial passes all 12 saved
winning-turn handoffs. Its fixed-eight pair preserves all eight win
turns but changes four same-turn played traces and costs
1,665,023→1,665,637 units (+0.04%). Fourteen locked bottom
versions preserve all win turns and bottom choices; eight take a
different same-turn line, and work falls 1,918,051→1,916,527
(−0.08%). This is too little benefit in the sentinels to justify
adoption. Two current gate-heavy hands are being paired to test
whether the rule targets their extra-turn branch work.

The first refreshed gate-tail census, seed 2004/index 2 under V77,
shows two T4 bottoming-trial decisions at 450,278 and 364,237
charged units, together about one third of that game's 2.45m
units. Both visible roots are **pre-Sun** with Diabolic Revelation
and Lotus Vale in hand, Copperline Gorge/Graven Cairns plus
Exploration on board, and no Blood Sun in hand or play. They score
435,589 and 353,620 candidates; each attributes 97% of its units
to candidate scoring. The first decision visits 432,278 Ulamog-
labelled and 312,053 Grim-labelled nodes (overlapping counts),
and the second visits 351,482 and 248,522. The first also spends
677,101 units in passes later discarded by the proportional
overrun guard. These are speculative continuation branches while
the visible setup still lacks Sun. The full two-game census is
finishing before a new predicate is selected; the counts already
show why another cheap package-enumerator tweak alone is unlikely
to close the cost gap.

V78's two gate-heavy focused games confirm the pending-Time-Warp
cut is too small. Index 2 stays on its exact T5 played trace at
2,176,772→2,176,010 units; index 7 stays unwon on its exact
trace at 2,152,277→2,151,707 units. Together that is only
1,332 units saved across 4.33 million (0.03%). With negligible
sentinel savings and eight locked same-turn trace changes, V78
stays off and is not a useful gate candidate.

The V77 gate index-2 free-run improvement T6→T5 changes the
bottom: no-cut keeps two Explorations and bottoms Lotus Vale plus
Copperline Gorge; guarded X=6 keeps Copperline and bottoms Lotus
Vale plus one Exploration. Both hands were locked under both arms.
The Exploration-bottom hand is unwon by T8 without the cut but
wins T5 with it (141,731→41,519 units). The alternate Copperline-
bottom hand reveals an in-play regression: no-cut wins T6, guarded
X=6 wins T7 (88,568→115,782 units). Both have the same T1–T5
plays and T6 Revelation X=3 fetch of replacement Revelation,
Lotus Field, and Scorched Ruins. No-cut then casts the already-held
Time Warp before the replacement Revelation and chains a T6 win;
the guarded arm casts Revelation first and defers Warp into T7.
The V79 default-off repair preserves the full wide-package menu
only when the decision root has active Sun, Ruins on board, Time
Warp in hand, and Revelation in hand. This is a root-specific
search-value repair for the visible T6 line; both locked versions
will be retested before any wider screen.

The full true-two-head depth-5/budget-20 seed-2002 gate-shape pair
finished at 18,030,718 charged units with no wide cut versus
17,908,479 with guarded X=6 (−0.68%). The guarded arm wins earlier
at indices 0 (T4→T3), 2 (T6→T5), 13 (T7→T6), and 16 (T6→T5), with
no free-run delayed wins. Index 2's locked-bottom comparison above
shows why free-run win counts alone are insufficient: its alternate
Copperline-bottom hand is delayed T6→T7. Index 22 remains unwon but
changes its bottom; index 26 remains unwon with the same bottom but
changes its played line. This is still far short of the required
performance headroom.

The full V77 two-game gate-tail census confirms that candidate
scoring consumes 40.2% of charged work; rollout consumes 15.7%,
greedy fallback 14.4%, and breakpoint waves 11.9%. A further 44.39%
of all charged units (1,996,999) are passes discarded by the
proportional overrun guard. Reducing that guard would risk losing
the better win it sometimes finds, so the next cost target is the
underlying speculative pre-Sun candidate branches.
The second hot game's largest root (seed 2028/index 26, T4 first
main, in a bottoming trial) holds Dimir Machinations, two Grim Tutors,
two Lotus Fields, and Exploration before Sun. It costs 450,443 units
and scores 426,506 candidates, with 410,235 Ulamog-labelled and
192,799 Grim-labelled node visits (overlapping labels). The first
hot game's two largest T4 pre-Sun Revelation roots cost 450,278 and
364,237 units and score 435,589 and 353,620 candidates. Their
Ulamog-labelled counts are 432,278 and 351,482. These are the
measured cases for the new default-off future-Ulamog cast extension;
its first test must show actual savings here before wider screening.

The V88 default-off extension does show major focused leverage while
keeping the current credited round complete and preserving root-held
Ulamog. In a same-binary pair with V84+V87 enabled on both arms, gate
index 2 retains its exact T5 win and complete trace while falling
2,176,772→1,382,025 charged units (−36.5%). Gate index 26 stays
unwon by T8 with the exact complete trace and falls
2,251,348→1,871,664 (−16.9%). Combined saving is 1,174,431 units
across the two measured hotspots. The 12 saved first-winning-turn
handoffs, both fixed bottoms of index 2, and 14 known locked hands
are now paired; population quality and total gate savings remain
unproven. This is a search-quality heuristic, not a dominance proof.

The V88 known-14 locked pair finished with all 14 winning turns
unchanged and work falling 1,918,051→1,628,797 (−15.1%). Thirteen
complete played traces match. The one changed trace is seed 14819
with Lotus Field and Ulamog bottomed; both arms remain unwon by T8.
The first divergence is a visible T3 land choice, City of Brass under
V88 versus Graven Cairns in control, while both transmute
Machinations for Blood Sun and cast it on T4. On T5 V88 fetches
Fastbond plus two Ruins and deploys many lands; control fetches Time
Warp. This is an in-play search reranking, not a bottom or clairvoyant
draw difference. A fixed-hand turn-10 extension is running to check
whether the setup becomes a later win.
The turn-10 extension of that exact fixed hand finished: both arms
win on T9, with different winning traces. Work is 93,108 units in
control and 83,867 under V88. Thus this visible T3/T5 reranking
does not delay the fixed hand through T10; it still requires broad
population screening before adoption. Both locked bottom versions
were also tested through T10. With Lotus Field plus Golgari Rot Farm
bottomed, both arms win T10 with the *same complete trace* and
578,585 charged units. In the original T8 horizon, both arms won
T7 with the same trace and 295,915 units. The first T8-versus-T10
divergence is a T3 land choice (Rakdos Carnarium in the T8 run,
City of Brass in the T10 run); this is a horizon-dependent search
choice shared by both arms, not a V88 prune delay. The Field-plus-
Ulamog bottom remains unwon in both arms through T8, then wins T9
in both arms through T10. Extending the horizon is therefore useful
for checking eventual wins, but does not give a monotone replay of
the T8 policy for the Rot Farm-bottom hand.

Both fixed bottom versions of gate index 2 pass V88 with exact
complete traces, wins, and charged units: Copperline-bottom T6 at
88,564; Exploration-bottom T5 at 41,519. The free-run index-2 saving
of 794,747 units therefore comes from search inside bottoming trials,
not from shortening or weakening the bottoming policy or changing
either resulting played hand. The 14 known locked hands and the full
30-game true-two-head gate-shape pair are running.

The completed same-settings V88 recensus of those two hot games
isolates the saved work. Decision roots fall 352→347; charged units
4,499,160→3,253,689; candidate-scoring units
1,809,686→611,087; Ulamog-labelled node visits
1,421,289→119,837; Grim-labelled visits 1,202,227→471,867.
Discarded proportional-overrun-pass units fall 1,996,999→0.
Rollout steps and greedy fallback barely change (705,988→701,198;
648,538→642,807). The former 450,443/450,278/364,237-unit T4
roots no longer dominate; the largest remaining root is 99,157
units. This directly verifies that the trial prunes the expensive
speculative candidate branches rather than merely reducing the
overrun budget. All two-game outcomes and complete traces match.

The full same-binary true-two-head gate-shape seed-2002 30-game pair
also finished: 17,837,439→15,994,560 charged units (−10.33%), with
all 30 winning turns unchanged. Twenty-nine complete played traces
match. Index 20 keeps its T6 win and opening seven but changes its T2
main choice from Rakdos Carnarium to Blooming Marsh plus a
Machinations transmute for Blood Sun; this is an in-play reranking,
not a bottom or draw change. The largest savings are index 2
2,176,772→1,382,025, index 22 1,184,350→528,714, and index 26
2,251,348→1,871,664 units. The full gate still needs a measured
core-time comparison with Hinata and likely more headroom before its
3× admission bar; the seed-14900 bottom-choice loss described below
also prevents adopting V88 as-is.

The V88 recensus of the two newly heaviest gate games (indices 6 and
7) accounts exactly for their uninstrumented 2,088,397 and 2,152,277
units. Their candidate-scoring work is 822,098 and 915,312 units;
Ulamog-labelled node visits are 543,258 and 455,276. Index 6 has
895,366 Revelation packages emitted across all roots, but its largest
single root emits only 486: at T6, with Ulamog and Revelation held but
no Sun, it spends 450,010 units, 424,238 on scoring candidates, with
216,874 Ulamog-labelled visits. Index 7 has a similar 450,009-unit T6
root with Sun, Revelation, Warp, and Ulamog in hand, plus a
394,496-unit T5 root with Grim, Warp, Ulamog, and no Sun. These are
now *candidate-scoring and held-Ulamog* tails, not wide-package
enumeration in their largest roots. A future Ulamog cut for roots that
already hold it would need a resource/turn proof or a paired bottom
audit; the mere absence of Sun is not sufficient when Fastbond and
many lands are visible.

The V89 recensus of gate indices 1 and 13 reproduces their
1,612,291 and 1,467,592 uninstrumented units. Index 1 has a
264,372-unit T5 root with Sun active, only Scorched Ruins in hand,
and no tutor held; it spends 138,150 units scoring candidates after
speculative continuations. Index 13 has a different per-node tail:
its 195,798-unit T2 root has two held Time Warps, no Sun or tutor,
only 2,098 candidates scored, and roughly 96,700 rollout steps plus
96,600 greedy fallback steps. That root is expensive to simulate,
not wide to branch. Index 13's *other* roots emit many Revelation
packages (952,312 total across the game), so a general package cut
would need to distinguish the two regimes.

The V79 broad Warp/Revelation root guard passes all 12 saved
first-winning-turn handoffs, but the paired locked hands disprove it.
It restores the Copperline-bottom T7→T6 win (115,782→88,564 units)
and changes the Exploration-bottom T5 win into an unwon-by-T8 run
(41,519→141,321 units). The successful Copperline-bottom Warp-first
root has two active Explorations; the harmed Exploration-bottom T4
root has one. V80 tests a narrower guard requiring two active
Explorations at the decision root, and **both** locked hands must
be checked again before a population run.

V80's paired fixed-bottom test passes both versions at the full
depth-5/budget-20 setting. With the narrower two-Exploration guard,
the Copperline-bottom hand retains the broad guard's T6 win at
88,564 units, while the Exploration-bottom hand recovers the V77
T5 win at 41,519 units. The corresponding broad-guard arm remains
T6/88,564 and unwon-by-T8/141,321. V80 also matches all 12 saved
first-winning-turn reference handoffs. A same-binary V77 versus V80
30-game true-two-head gate-shape pair is running to measure cost and
any free-run quality changes; the fixed-hand result alone is not
enough to adopt a broad search prune.

V80's full same-binary true-two-head seed-2002 30-game pair is
complete: all 30 free-run wins and complete traces are identical,
and both arms use exactly 17,908,479 charged units. The two-
Exploration guard therefore repairs the alternate locked hand at
no measured gate cost, but creates no gate headroom. It remains an
experimental repair for the guarded wide-package variant; the wide
cut itself is still too small to meet the 3× admission target.

A disjoint seed-14900 30-game control check reveals that V80 is
**not yet quality clean**. Seed 14911 keeps the same opening seven,
draws, and T1–T3 first-main line, but moves its win T3→T4 while work
falls 68,597→38,574 units. The first divergence is T3 second main:
V77 plays the two fetched large lands and casts held Time Warp;
V80 passes. Both roots have active Sun, two Explorations, Ruins on
board, Warp and Revelation in hand. Seed 14911 holds **two** further
Scorched Ruins at that root, while the repaired gate-index-2
Copperline-bottom hand holds **one**. V84 will test a root snapshot
that keeps the wide menu only with at most one held Ruins, checking
seed 14911 and both fixed gate hands before any population screen.

V84's same-binary three-hand focus passes. With the held-Ruins guard,
the gate Copperline-bottom T6 line and Exploration-bottom T5 line
retain their exact played digests and 88,564/41,519 charged units.
Seed 14911 recovers V77's exact T3 played digest while the V80 arm
still wins T4; work changes 38,574→68,597 units to find the earlier
win. All 12 saved first-winning-turn handoffs still match. A disjoint
30-game seed-14900 pair and 14 known locked hands are running before
the V84 guard can be considered quality clean.

The V84 seed-14900 30-game pair is complete. Exactly seed 14911
changes: its T4 V80 win becomes the original V77 T3 line with exact
played digest, at 38,574→68,597 units. The other 29 games retain
identical wins, complete traces, and units. Aggregate work is
16,329,185→16,359,208, precisely the V77 level. The separate
seed-14800 30-game pair is still running. The known-14 locked pair
finished byte-identical in every win, trace, and 1,918,051 units.

The disjoint V84 seed-14800 30-game pair also finished: all 30
winning turns, complete traces, and charged units are byte-identical,
22,548,168 in both arms. Combined with seed-14900, V84 has 60
population games, 14 locked hands, and all 12 first-winning-turn
handoffs checked. It restores the two focused alternate-hand wins
without a new observed population delay. Its net wide-package cost
benefit remains well below the 3× admission gap.

The next default-off V81 trial moves one piece of the paired-tutor
plan-list rejection into the cast emitter: while Sun is absent and
Machinations can already transmute, Grim Tutor waits until that
search resolves. Grim remains available when transmute is not payable,
so a land or colour bridge is still possible. Both gate-index-2 locked
bottoms retain their exact V80 winning digests and units (T6/88,564;
T5/41,519); all 12 first-winning-turn handoffs still match. On hot
gate index 26, which holds Machinations and two Grim Tutors before Sun,
the full played trace and unwon-by-T8 result are byte-identical while
charged work falls 2,322,388→2,243,593 (−3.39%). This is a focused
branch saving, not yet population evidence; 14 known locked hands are
running before a wider screen.

V81's 14 locked-hand pair finds a real cost counterexample despite
preserved win turns. Twelve hands have exact digests and units. Seed
13617 with Rot Farm+Vale bottomed keeps its exact T6 line and saves
141,584→136,226 units. The alternate two-Rot-Farm bottom also wins
T6 but changes its line and costs 72,077→146,275 units; total work
rises 1,918,051→1,986,891 (+3.59%). The first difference is visible
on T3: control casts Grim Tutor for Fastbond, then uses Fastbond to
deploy extra lands on T4 before casting Sun on T5. V81 transmuted
Machinations for Sun on T3 even though the Sun could not yet be cast,
then used Grim on T4. Both routes win on T6, but the forced Sun-first
setup doubles search cost for that hand. V82 narrows the early Grim cut
to states that can pay the combined Machinations-transmute and Blood
Sun cast bill **on the current turn**; it retains the Fastbond-first
bridge and is being rebuilt for paired checks. V81's blind30 population
run remains useful as a diagnostic, not as an adoption decision.

V82 restores all 14 known locked hands exactly to their baseline
win turns, digests, and 1,918,051 units, including seed 13617's
Fastbond-first line. It also removes V81's entire gate-index-26
saving: that game returns 2,243,593→2,322,388 units. A narrower
V83 exception tries to preserve Grim when multiple lands are stuck
and no Fastbond/Exploration is available, while keeping V81 elsewhere.
In the first focused pairs it changes **neither** the altered
seed-13617 line nor the hot index-26 line: known-14 remains 1,986,891
units and index 26 remains 2,243,593. This null effect needs a cast-
decision trace before another exception is trusted.

The targeted real-root cast trace explains V83's null effect. At seed
13617 T3, the Machinations+Grim pair is held, Sun is missing, and the
joint transmute/Sun bill is not payable. The proposed exception sees
no land-drop engine but counts only one held land, despite the visible
Lotus Vale, Copperline Gorge, and City of Brass. The trial read
`Card::IsLand()` from hand instances; this engine requires resolving
the card definition before testing land type. V87 corrects that
count and will rerun both known bottom versions and the hot tutor
game. The earlier V83 no-op is thus an implementation error, not
evidence against the bridge exception.

V87 resolves hand-card definitions before counting held lands in the
bridge exception. In same-binary focused pairs, all 14 locked hands
return to the exact no-Grim-prune played traces, wins, and 1,918,051
charged units. The two-Rot-Farm seed-13617 bottom again uses T3
Grim→Fastbond and wins T6. The hot paired-tutor gate index 26 keeps
its exact unwon-by-T8 complete trace while retaining most of V81's
branch saving: no early cut 2,322,388; broad V81 2,243,593;
corrected V87 2,251,348 (−3.06% against no cut). This is a focused
mechanical repair. V87 is now being screened with V84's repaired Warp
guard on all 12 reference handoffs and a disjoint seed-14900 30-game
same-binary pair; neither local result alone justifies adoption.

The V87 seed-14900 population comparison is now complete with an
explicit same-binary **no-Grim-prune** control. All 30 win turns and
complete played traces match; charged work falls
16,359,208→16,302,787 (−0.35%). Only seed 14917 changes work,
509,032→452,611 units. The earlier V87 paired runner compared broad
V81 against the stuck-land repair; those arms happened to be identical
on this population (16,302,787 each), but were not the proper net-cost
control. The separate no-Grim arm supplies that control.

V88's disjoint seed-14900 30-game same-binary screen reduces charged
work 16,302,787→15,668,822 units (−3.89%), but seed 14925 changes
T3→T8. The difference is **bottoming**: control bottoms City of Brass
and keeps its only Grim Tutor; V88 bottoms Grim and keeps City. The
first real draw is Blood Sun. Keeping Grim then lets the control cast
Grim→Diabolic Revelation on T2 and start the winning chain on T3;
the Grim-bottom hand has no tutor, deploys Sun on T1, and does not
find the chain until T8. Both bottom choices were locked and replayed
under both arms at full depth-5/budget-20 search. City-bottom wins T3
with the same complete trace and 33,140 units in both arms; Grim-bottom
wins T8 with the same complete trace and 45,072 units in both arms.
Thus V88 does not damage either fixed hand's in-play search. The
free-run loss is a changed bottom valuation, and the T1 Sun draw was
unknown when bottoming. Whether bottoming Grim is a sound blind choice
remains unresolved: the hand otherwise lacks Sun and Grim is its only
way to tutor one. A narrow sole-tutor exception should be tested rather
than simply dismissing this game as clairvoyance or rejecting V88.

The continuing seed-14800 population screen also changes seed 14813's
bottom from Exploration to Rakdos Carnarium, though both free-run arms
win T5. Both versions were locked and paired. Exploration-bottom wins
T5 with an exact shared trace and 56,841 units in each arm;
Carnarium-bottom wins T5 with an exact shared trace, with work
83,343→74,458 units. This change does not conceal a fixed-hand
in-play delay at the tested eight-turn horizon.
The complete V88 seed-14800 30-game pair costs
22,549,923→22,145,813 units (−1.79%). All 30 win turns match;
seed 14813 is the only different complete trace and is the
same-turn bottom change locked above. This is a separate population
sample from the seed-14900 T3→T8 bottom loss.

V89 tests a default-off exception to V88's future hypothetical Ulamog
cast cut when the decision root holds Grim Tutor but neither Dimir
Machinations nor Diabolic Revelation. On the seed-14925 free run,
same-binary V88→V89 restores the exact control bottom (City), T3 win,
played digest, and 469,752 units from V88's Grim-bottom T8/640,442.
Both locked seed-14925 hands still have identical complete traces and
units between V88 and V89 (City-bottom T3/33,140; Grim-bottom
T8/45,072). This repair is specific to bottom valuation and has not
yet passed the broader screen or cost gate.
All 12 saved first-winning-turn reference handoffs still match under
V89. The 14 known locked hands and a 30-game disjoint seed-14900 pair
are running with the same frozen binary on both arms.
The 14-hand check has now finished: all winning turns and complete
played traces match; total units are 1,628,797→1,629,522 (+725),
with the only cost change in the Sun-bottom seed-14912 hand. The
seed-14900 and gate pairs remain in progress, and a seed-14800 pair
has started.
The V89 seed-14900 30-game pair is complete. Against V88, it restores
only seed 14925's T8→T3 line and full control digest; the other 29
complete traces match. Total work falls 15,668,822→15,550,632 units
(−0.75%). Versus the V84+V87 pre-V88 control, **all 30 complete
traces now match**, and work falls 16,302,787→15,550,632 (−4.61%).
The V89 exception adds 32,745 units in seed 14912 and 19,755 in
seed 14917, offset by seed 14925's 170,690-unit saving. The gate and
second disjoint population pair remain in progress.
The full V89 true-two-head seed-2002 gate pair is complete. All 30
winning turns and full played traces match V88. Charged work falls
15,994,560→15,923,681 units (−0.44%) because indices 1 and 26
become cheaper; versus the V84+V87 control, V89 saves 10.73% of
charged work. It still appears well above the 3× Hinata admission
bar, so mulligan profile generation remains paused.
The second disjoint seed-14800 30-game pair is also complete. V89
restores seed 14813's Exploration bottom and exact pre-V88 T5 trace;
the other 29 traces match V88. Work moves 22,145,813→22,151,323
units (+0.025%) against V88, yet remains 1.77% below the
V84+V87 control's 22,549,923. **All 30 complete traces match the
pre-V88 control** on this second population too. Thus V89 has 90
free-run games across the gate and disjoint populations with no
delayed winning turn versus V84+V87; the gate's same-T6 index-20
in-play reranking remains the only gate trace difference.
V89 also preserves both fixed seed-14813 bottom versions exactly in
played trace and T5 win. Exploration-bottom remains 56,841 units;
Carnarium-bottom returns from V88's 74,458 to 83,343 units. The free
seed-14813 bottom choice under V89 is pending the broader batch.
Two additional blind-search salts on the same real seed-14925 opening
hand and T1 Sun draw chose Blooming Marsh as the bottom in both V88
and V89 arms. At salt 2 both win T3 with identical traces; at salt 3
both win T5 with identical traces. The salt-1 Grim-versus-City
inversion is therefore specific to that sampled blind search path,
while the fixed-hand replay proves its actual five-turn consequence.
It remains a search valuation counterexample, not a reason to alter
bottoming depth or budget.

An existing search-only land-order fold was separately probed with
`MTG_FOLD_LAND_ORDER=1` and
`MTG_BLOODSUN_LAND_ORDER_CLASS=1` under the V89 settings. The two
newly heaviest gate games retain exact played traces: index 6 saves
2,088,397→2,031,694 units, while index 7 grows
2,152,277→2,193,531. Net savings are only 15,449 units (0.36%)
across these two games. Given the prior global fold's known quality
movements and this tiny local benefit, this is not the next gate
candidate; the fold remains off.

V91 probed a more direct held-Ulamog branch cut: in a pre-Sun root
holding Ulamog and a tutor but no Time Warp, omit only hypothetical
later-nominal-turn Ulamog casts. The focused gate indices 6 and 7
retain exact full traces, with work 2,088,397→1,760,953 and
2,152,277→2,135,863 (343,858 units saved together). All 12 saved
first-winning-turn handoffs still match. The 14 known locked hands,
however, find a **fixed-hand T7 loss**: seed 14819 with Lotus Field
plus Golgari Rot Farm bottomed goes T7→unwon by T8, while its other
Field-plus-Ulamog bottom and the other 12 hands keep exact traces.
The lost hand's first divergence is T4 before Sun: both arms
transmute Machinations for it, but control plays City of Brass and
V91 plays Graven Cairns. Control then uses Lotus Field on T6 for the
Revelation chain and wins T7; V91 uses Scorched Ruins on T6 and misses
the win. This is a changed visible land valuation in a fixed hand,
not a bottom-choice or clairvoyance exception. V92 will restrict the
cut to roots no earlier than two turns before the configured search
horizon, preserving that T4 route under the T8 test while retaining
the measured T6 index-6 opportunity. The horizon is passed from the
actual decision root rather than hardcoding turn 6, so a T10 replay
does not inherit the T8 rule.
The V92 same-binary T8 focused replay restores both seed-14819
bottomed hands exactly versus V89: Field+Ulamog remains unwon by T8
at 82,272 units, and Field+Rot Farm wins T7 at 295,915 units. Full
played traces match in both versions. A T10 replay of both versions,
the 12 first-winning-turn references, the 14 locked hands, and the
gate-heavy indices 6/7 are running before a wider screen.
The T10 replay of both versions also matches V89 exactly under V92:
Field+Ulamog wins T9 at 83,867 units, and Field+Rot Farm wins T10
at 578,585 units, with byte-identical full traces across arms. The
Rot Farm hand's earlier T7 win at the T8 horizon remains a separate
horizon-dependent policy effect shared by both arms, as noted above.
V92's 12 first-winning-turn reference handoffs also all match.
The V92 14-hand screen is byte-identical to V89 in every win, trace,
and 1,629,522 units. Yet its focused gate pair has no useful saving:
index 6 moves 2,088,397→2,092,610 units and index 7 stays exactly
2,152,277, with both traces unchanged. The broad V91 saving must
come from earlier roots that the late-only guard retains. A V91
recensus of index 6 is underway to locate those roots before a
different narrow guard is attempted; V92 will not advance to a
population screen on this evidence.
The V91 index-6 recensus explains the discrepancy. Its largest T6
root stays around 450,000 units even when Ulamog-labelled visits go
to zero; the budget refills with other candidates. The useful savings
are earlier T3/T5 roots: five matched roots alone save about 156,000
units, and the game has ten fewer decision roots overall. T5 roots
with Revelation, Machinations, Ulamog, and **two or more** held
high-mana lands shrink from about 35–46k units to 4–15k each. The
seed-14819 T4 counterexample holds only one such land (Lotus Field).
V93 therefore tests requiring at least two held Lotus Field, Lotus
Vale, or Scorched Ruins cards before cutting the future Ulamog cast.
This retains speculative finish credit while the hand depends on its
single high-mana land, and targets the measured T5 repetitions.
The V93 same-binary T8 replay of **both** seed-14819 bottomed hands
matches V89 in winning turn, charged work, and byte-identical full
trace. Field+Ulamog bottoms record no win by T8 at 82,272 units;
Field+Rot Farm bottoms win T7 at 295,915 units. The T10 replay of
both fixed hands is also exactly paired: Field+Ulamog wins T9 at
83,867 units, while Field+Rot Farm wins T10 at 578,585 units. Full
played traces match byte-for-byte at both horizons. The focused gate
indices 6/7 are next to establish whether the narrower condition
still removes enough work.
That focused pair now matches both full traces while saving
2,088,397→1,936,380 units at index 6 and
2,152,277→2,135,863 at index 7: **168,431/4,240,674 units
(3.97%)** combined. This recovers about half of V91's focused
saving while retaining both seed-14819 lines. V93's 14 locked-hand
pairs all match in win, charged units (1,629,522 on each arm), and
byte-identical full traces. All 12 saved first-winning-turn reference
handoffs match. A disjoint free-run population and same-run Hinata
cost gate are still required.
V94 is a separate broadening probe: retain V93's two-held-big-land
rule and also allow the future-cast cut with one held big land when
Fastbond is already active at the decision root. The high-saving T3
index-6 roots have Fastbond on board; the seed-14819 T4 counterexample
does not. Both fixed seed-14819 T8 hands match V93 in full trace,
winning turn, and units. Both T10 versions also match V93 exactly in
full trace, win, and units. The gate-heavy games, locked hands, and
reference handoffs are running before the condition is considered
further.
V94's 14 locked-hand pair is byte-identical to V93 in full traces,
wins, and 1,629,522 charged units; all 12 first-winning-turn
reference handoffs also match. On focused gate index 6, the active
Fastbond guard lowers V93's 1,936,380 units to 1,782,024 with the
same played trace. Index 7 stays at 2,135,863 units with its trace
also identical. Relative to V89, the combined focused saving is
322,787/4,240,674 units (7.61%), recovering most of V91's 343,858
units without its known fixed-hand loss. The disjoint seed-14900
30-game pair is complete: all 30 winning turns and full played traces
are identical, but total work rises 15,311,954→15,322,522 units
(+0.07%). Only indices 5 and 7 change work, by −121 and +10,689;
the latter is a budget-refill effect. The complete gate-seed true
two-head 30-game pair also preserves all 30 winning turns and full
played traces. It saves 15,755,250→15,600,894 units (−0.98%),
entirely in index 6. Relative to V89 the full row saves
15,923,681→15,600,894 units (−2.03%). The focused 7.61% saving
therefore does not represent the whole worst-shape population. A
same-run, full-settings Hinata gate remains necessary.
An independent V95 probe uses the already implemented, default-off
future-Time-Warp cast guard on top of V94. It removes only hypothetical
later-nominal-round Warp casts when the decision root holds neither
Warp nor a tutor; the actual credited round is unchanged. The V89
index-1 T5 root has active Sun but no tutor or Warp and spends 264,372
units with only Scorched Ruins in hand. The rule should reduce its
speculative continuations, while index 13's T2 root holding two Warps
remains exempt. Both seed-14819 fixed bottoms and the two heavy games
are being paired before any broader use.
The focused V95 pair preserves both seed-14819 T8 fixed-hand traces
and both gate-heavy played traces. It lowers index 1 from
1,612,291→1,318,500 units (−18.2%); index 13 rises
1,467,592→1,469,937 because its held Warps keep the relevant
branch available. The net two-game saving is 291,446 units. All 12
first-winning-turn handoffs match. The 14 locked hands show no delayed
win: one improves T5→T4, eleven have identical full traces, and three
change their played trace. Total work grows 1,629,522→1,724,552
units because the two changed seed-14926 bottoms cost more. The first
differences are concrete setup choices: seed 14817 plays an extra
Copperline Gorge after Ulamog on T5; seed 14926's Ruins-bottom line
casts Fastbond and plays two more lands on T1; its Field-bottom line
continues the T3 Sun sequence with more land drops and a second Sun,
then wins a turn earlier. V95 needs a population screen despite its
focused saving; the changed choices are visible, not classified as
clairvoyance.
The V95 seed-14900 true-two-head population screen found an actual
fixed-hand failure at index 1 before the arm finished: control wins
T4, broad future-Warp cut wins T8. Both arms mulligan twice, bottom
the same Copperline Gorge and Grim Tutor, and draw the same Rakdos
Carnarium on T3. At that turn's first main, control plays Lotus Vale,
casts its already-held Blood Sun, and deploys more lands; the trial
plays Vale and Carnarium but leaves Sun uncast. This is an in-play
search valuation loss, not bottom-choice or clairvoyance. A follow-up will
preserve the future-Warp continuation when the root **holds** Sun,
while still cutting it when Sun is only active on board (the
index-1 focused saving). The broad V95 flag remains off.
The completed blind seed-14900 30-game pair confirms that verdict:
charged work falls 15,322,522→14,650,436 units (−4.39%), but the
T4→T8 loss at index 1 outweighs an index-18 T8→T7 gain. Indices 0
and 26 change their played traces without changing win turn. Index
0 casts an extra Revelation on T6 after Sun; index 26 bottoms
Scorched Ruins instead of Lotus Field and wins T5 either way. The
index-18 gain also keeps the same bottom and comes from continuing
the T6 Sun turn with three large-land drops. The narrowed held-Sun
guard must repair index 1; any remaining changed bottoms should be
locked in both arms before quality is attributed to the prune.
The broad V95 **blind-on** ordinary-format seed-2002 50-game pair is
also complete:
25,666,237→25,833,957 charged units (+0.65%), with identical win
turns but five changed played traces. Thus the broad Warp cut loses
the quality screen on seed 14901 and raises cost in this population.
This pair used the ordinary deck/life configuration but blind search;
it does **not** measure the non-blind suite-gate row. The held-Sun
repair remains a diagnostic trial, not an assumed improvement.
The narrowed V98 held-Sun guard repairs the decisive fixed-hand
failure: seed 14901/index 1 keeps the exact T4 played trace and
2,593,930→2,575,138 charged units (−0.72%). The root holds Sun but
cannot pay its red cost before playing Lotus Vale, so speculative Warp
credit must remain available while evaluating that mana-development
line. The seed-14918/index-18 improvement remains T8→T7, at a
13,462-unit cost increase in that one game. A full blind 30-game
quality/cost pair is underway before this guard is considered further.
The seed-14918 comparison uses the same mulligan and first diverges
after both arms cast Blood Sun and draw Emrakul on T6. The trial then
plays Lotus Vale and two Lotus Fields that turn; the control stops.
This visible mana development explains the T7 win, rather than a
bottoming difference or a hidden future draw.
The full V98 blind true-two-head seed-14900 30-game pair has finished.
It preserves the **same mulligan and bottom choices in all 30 games**,
has no delayed wins, improves seed 14918 T8→T7 and seed 14926 T5→T4,
and changes no other played trace. Charged work falls
15,322,522→15,193,946 units (−0.84%). In seed 14926 both arms enter
T3 with the same held second Blood Sun and draw the same City of Brass
from the first Sun; the trial plays City, casts the second Sun, then
plays more mana and Exploration. That is visible in-turn development,
not a bottoming or clairvoyance artifact. The population gain is real
but small against the 3× cost gap; V98 remains a scratch trial until
the ordinary gate shape and broader quality are checked.
Both fixed seed-14819 hand versions were also compared under **blind**
search at T8 and T10 with V98. All four complete played traces and win
turns match: Ulamog-bottom is unwon by T8 and wins T9 at T10;
Rot Farm-bottom wins T7 at T8 and T10 at T10. Charged work is exact
except the T10 Rot Farm-bottom trial adds 2,608 units
(578,585→581,193). This controls both hand versions while testing the
held-Sun guard; the separate V99 pass trial used non-blind fixed-hand
pairs above.
The non-blind ordinary seed-2002 population screen has already found
a **T7→T8 delay at seed 2040/index 38** under V98, with the same
mulligan and draws through T7. Both arms use Grim Tutor for Diabolic
Revelation and choose the **same X=11 package**, including Time Warp.
The control casts that fetched Warp on T7 and continues its extra-turn
win; V98 plays the fetched lands but leaves Warp in hand and wins T8.
This is an in-play search valuation/ordering failure after a visible
fetch, not a bottom-choice or clairvoyance case. The guard remains off;
the next diagnostic is to log exactly which future Warp nodes the
trial removes while this T7 line is being scored, then refine that
condition rather than dismiss the prune wholesale.
The full non-blind ordinary 50-game pair confirms that seed 2040 is
the **only** changed played trace and win turn. Charged work falls
27,137,155→26,798,607 units (−1.25%), but the mean worsens
5.30→5.32 because of that T7→T8 delay. The reduction cannot be
credited toward the gate until the fetched-Warp case is repaired.
The first seed-2040 cut trace shows the trial removes speculative
Time Warp casts in continuations of a **T6** root with active Sun but
no tutor or Warp then visible. The diagnostic's first 2,000 rows all
belong to that T6 root, so it does not yet establish whether the T7
decision itself has a bad root snapshot. A root-T7-filtered trace is
needed; the control and trial singleton faithfully reproduce T7 and
T8 wins respectively, with 78,310 and 111,176 units.
The singleton decision census has **no budgeted T7 root rows**, but
the executor's `MTG_FD_TRACE` shows that a T7 full-depth search does
run. The census omission therefore cannot be used to claim T7 simply
replays a T6 line. Forcing `MTG_FD_ALWAYS_RESEARCH=1` still leaves
the fixed seed's T7→T8 delay, with a fresh T7 search in both arms.
The T7 search must be inspected directly; the visible Grim →
Revelation → Warp line is not dismissed as clairvoyance. A new cut
trace filters to T7 roots so the T6 cuts cannot fill its log cap.

### V94 same-run full-settings suite gate (2026-11-26)

The frozen V94 Release binary ran the eight-row provisional
Blood Sun/Hinata manifest in one otherwise idle 24-worker batch.
This used full play-search bottoming, the real deck profiles, no
deck-specific bottoming depth/budget limits, and the ordinary
non-blind suite setting. The pinned cost rule pools same-shape
Hinata seeds and takes each deck's worst searched shape. Hinata's
ordinary depth-5/budget-30 rows cost
(1,009,851+1,382,997)/300 = **7,976.16 core ms/game**. Blood Sun's
worst row is now ordinary depth-5/budget-20 seed 2002 at
1,847,498/50 = **36,949.96 core ms/game**, or **4.63× Hinata**.
The 3× ceiling is 23,928.48 core ms/game, so this worst shape needs
about 35% less core cost even if Hinata remains unchanged. Blood
Sun's other searched rows cost 33,178.70 (ordinary seed 3003),
28,788.80 (depth 3), and 27,891.17 (true two-head) core ms/game;
they also exceed the ceiling. This is a manual same-batch gate of a
provisional candidate, not official suite admission. Mulligan
profile generation remains stopped. Raw manifest and batch:
`build/scratch/bloodsun/current_full_gate/manifest.json` and the
scratch-worktree `future_cast_no_tutor/v94_same_run_gate_no_blind.*`.
The ordinary seed-2002 row charged 27,137,155 units. Its indices
7, 26, 44, and 49 cost 3,917,572, 3,402,882, 2,878,969, and
2,616,713 units: together **47.2% of that row**. Adding indices
37, 42, and 34 raises the top-seven share to **63.2%**. This is
the next diagnostic target; the earlier true-two-head focus no
longer covers the gated worst shape.

The single-game non-blind replay of ordinary index 7 matched the
gate's T5 win and **3,917,572 units** exactly. Its 88 decision roots
spend 1,475,443 units (37.7%) in rollout steps, 1,396,844 (35.7%)
in horizon greedy fallback, and 922,296 (23.5%) scoring candidates.
Only 19,177 Revelation packages and 859 Revelation-labelled nodes
appear; Ulamog-labelled nodes are zero. This game is a land/Time Warp
setup and future-continuation cost, not a wide Revelation-package
case. Its largest T2 root alone charges 385,255 units with two Lotus
Vales, Scorched Ruins, and Time Warp in hand, and three ordinary lands
plus Exploration on board but no Sun or tutor. B4 excludes the big
lands before Sun, and Warp is not yet payable. A default-off forced
pass trial will check whether the actual action menu is empty and,
if so, return that forced play without searching future draws. It
preserves the no-greedy-inside-search rule: there is no ranking when
no action exists. The trial is not yet measured.

The first forced-pass trial (V97) saved 3,917,572→3,546,949 charged
units (−9.46%) in that ordinary index-7 game and preserved its exact
T5 trace. However, the T8 fixed-hand pair exposed an invalid premise:
`CollectActions` excludes the separate land dimension. With Lotus
Field and Ulamog bottomed, its empty-action result on T5 skipped a
legal Scorched Ruins drop followed by Diabolic Revelation. The
Rot Farm-bottom version was byte-identical at T8; both bottoms were
byte-identical at T10, but that does not excuse the T8 error. V97 is
rejected as written. A narrower trial checks for any provider-offered
land in hand before taking the pass shortcut, then must rerun both
bottoms and the broader quality screens. No cost-gate credit is taken
from V97.
The corrected V99 **non-blind** T8 same-binary pair restores **both** fixed hand
versions exactly: Rot Farm-bottom T6, 81,716 units, and
Ulamog-bottom unwon by T8, 183,258 units. Both complete played traces
are byte-identical between arms. The non-blind T10 pair also matches exactly:
Rot Farm-bottom T6/92,993 units and Ulamog-bottom T9/163,784 units.
Population checks are still running; this focused repair alone is not
adoption evidence.
On the non-blind ordinary index-7 gate replay, V99 fires once and
retains the byte-identical T5 trace while saving
3,917,572→3,761,939 charged units (−3.97%). This is a genuine
forced pass with no provider-offered land, but the saving is modest
relative to the full 50-game gate row.
The V99 reference-handoff sweep finds all **12/12** historical
first-winning-turn lines. Its blind locked-14 screen preserves all
14 win turns and byte-identical complete played traces, while saving
1,629,522→1,619,715 units (−0.60%). The non-blind ordinary seed-2002
50-game same-binary pair is now complete: **all 50 win turns and complete
played traces match exactly**, while work falls
27,137,155→26,935,849 units (−0.74%). The run was contended, so its
core-ms totals are not used as an admission ratio; the deterministic
charged units are the comparison. This is quality-clean but much too
small to close the roughly 35% reduction required by the 3× gate.

Ordinary index 26 was replayed with a full decision census and matched
the gate exactly: T5, 3,402,882 units across **188** budgeted roots.
Its cost is spread across setup and mulligan replay rather than one
giant Revelation menu: turns 1–5 charge 710,426, 788,571,
1,181,866, 622,868, and 99,151 units. The largest individual root
is 122,046 units. Rollout steps account for 893,009 units (26.2%),
greedy horizon fallback 830,273 (24.4%), and candidate scoring
800,238 (23.5%); enumeration charge is only 13,097 (0.4%). This
further points to cutting *search branches* that cannot affect a
nonclairvoyant decision, with the fixed-bottom quality controls kept
in place. Raw census: scratch `future_cast_no_tutor/v100_ordinary_gi26_census.tsv`.
The node-kind counters in that replay attribute 442,623 units to
Grim Tutor, 65,281 to Revelation, 38,456 to Machinations, and
28,454 to Time Warp. Grim search is the largest named card family;
the next targeted prune should inspect which of its pre-Sun targets
are still offered when Machinations or a Sun route is visible, while
preserving setup cases such as seed 13617 where Grim finds Fastbond.

Ordinary index 44 also matches the gate exactly on replay: T7,
2,878,969 units, 89 roots. Candidate scoring dominates at 1,653,669
units (57.4%); rollout steps/fallback together cost 727,964 (25.3%).
Node-kind attribution includes Ulamog 1,332,711 (46.3%), Grim
817,618 (28.4%), Revelation 660,847 (23.0%), and Machinations
341,400 (11.9%); those named categories can overlap. Its largest
single root costs 450,004 units on T2 with no land on board, held
bounce lands and Lotus Vales, and no Sun. The enumerator rejects a
bounce land with nothing to return and the pre-Sun provider refuses
the Lotuses. V102 extended V99's early pass check to mirror that
bounce-land rule, but **neither index 44 nor index 49 changed a unit**
(2,878,969 and 2,616,713 respectively), despite identical traces.
Thus the early `CollectActions` menu is still nonempty at these roots;
the land evidence alone did not prove an exact pass. A plan/action dump
must identify that remaining choice before another shortcut is tried.
V102 still matched both fixed-bottom hands at T8 and T10, all 14
locked hands, and 12/12 reference handoffs, but has no demonstrated
cost benefit over V99 and remains off. Raw census:
scratch `future_cast_no_tutor/v101_ordinary_gi44_census.tsv`.
The subsequent `MTG_PLAN_DUMP=2` replay shows exactly **one** enumerated
main plan, `(pass -- cast nothing)`, and exactly one pass breakpoint
continuation at the heavy seed-2046 T2 root. The cheap action menu is
nonempty before later filtering, explaining V102's miss. V105 now
checks the fully enumerated candidate set for a sole actionless plan
with no pending package wave, and returns that exact plan before
future-turn scoring. The V105 focused same-binary pairs are complete:
ordinary index 44 keeps its byte-identical T7 trace and falls
2,878,969→1,781,435 units (−38.1%, 14 sole-pass returns); index 49
keeps its byte-identical T6 trace and falls
2,616,713→2,267,294 units (−13.4%, six sole-pass returns). Both
seed-14819 fixed-bottom versions also match exactly at T8 and T10,
and the 12 reference handoffs remain 12/12. The blind locked-14
screen keeps all 14 win turns and byte-identical traces while saving
1,619,715→1,598,185 units (−1.33% relative to V99).
The full V105 non-blind ordinary seed-2002 50-game pair is now
complete: **all 50 win turns, mulligans, and complete played traces
match exactly**. Charged work falls 26,935,849→23,007,385 units
(−14.58% versus V99; −15.22% versus V94's 27,137,155-unit row).
The run was contended, so its core-ms figures are not an admission
ratio. This is a substantial, quality-clean branch cut in the gated
worst shape, but the prior 4.63× ratio would still be above 3× even
if core cost scaled with charged units. The disjoint non-blind ordinary
seed-3003 50-game pair also matches all mulligans, win turns and
complete played traces, reducing charged work
22,168,242→19,567,605 units (−11.73%). The blind two-headed
seed-14900 30-game pair likewise matches all win turns and complete
played traces, reducing work 15,305,962→14,576,442 units (−4.77%).
Both seed-14819 fixed-bottom variants were checked at both T8 and T10
against the shortcut-off control: bottoming Lotus Field plus Ulamog
and bottoming Lotus Field plus Rot Farm each preserve their complete
played traces and work counts. The 3× suite cost gate remains unmet;
mulligan generation remains stopped.

V105's residual ordinary index 7 charges 2,732,125 units over 88
budgeted roots. Rollout steps are 39.6% and greedy fallback 37.9%; the
heaviest root is 228,907 units. Index 26 charges 2,938,526 units over
188 roots; rollout steps are 27.1%, greedy fallback 25.5%, and
candidate scoring 20.9%, with a maximum root of 121,129 units. Both
censuses were uncontented and exactly match their game totals. These
are continuation-search costs; package enumeration is a small share
of the remaining work in these two games. Raw files:
`v105_ordinary_gi7_census_census.tsv` and
`v105_ordinary_gi26_census_census.tsv` in scratch.

The broad future-Time-Warp trial's seed-2040 T7→T8 loss is an actual
played-line delay, not a changed bottom or a clairvoyance case. The
control and trial reach the same T7 hand with Grim Tutor; the control
casts the Warp found by Revelation, while the trial holds it. Disabling
the game-line cache or in-window cache separately does not repair the
delay. Disabling the game-persistent breakpoint-enumeration cache, or
limiting it to one decision epoch, restores the exact T7 control trace
in both arms. The breakpoint key verifier found 941 served/fresh
continuation-list content differences in the trial against 8 in the
control. An all-cut trace shows the new Warp rule fired 38,427 times
in earlier roots, but never in the T7 root itself. This isolates
cross-decision breakpoint-cache reuse: the rule consults decision-root
facts, yet those facts are absent from the cache key. A root-context
key fold is under focused test. The broad Warp prune remains off until
that repair passes full quality and cost screens.

V113's root-context fold repairs focused seed 2040: the Time Warp
trial and control both win T7 with byte-identical full traces, and
the verifier reports **0 content differences over 45,194 cache hits**
(798 earlier-decision hits), versus 941/47,110 without the fold. On
the two seed-14819 fixed bottoms, both arms remain identical at T8:
Rot Farm-bottom wins T6/81,716 units, Ulamog-bottom is unwon by T8/
183,258 units. At T10, Rot Farm-bottom remains identical T6/92,993;
Ulamog-bottom stays a T9 win but changes its T9 line from a Revelation
package and Warp to Grim Tutor → Emrakul, with 163,784→163,748 units.
This is a visible same-turn play change, not a bottom or winning-turn
loss. The repaired prune also matches all **12/12** historical
first-winning-turn reference handoffs. Its 50-game ordinary pair is
now complete: 49/50 win turns match, but seed 2040/index 38 still
delays T7→T8 in ordinary play (27,137,155→26,828,963 units overall).
The focused key repair had used `MTG_FD_ALWAYS_RESEARCH=1`; with the
normal full-depth line replay it also delays T7→T8. After T6, the
engine treats the T8 line as verified and commits its future phases.
The T7 Grim Tutor draw makes a freshly searched Warp route visible,
but the replay never asks for that new search. Thus there are two
separate mechanisms: a breakpoint-cache key missing root context,
and a committed line whose root-dependent future restriction has
expired. A default-off trial now commits only the current turn when
the Warp restriction was relevant to a future-nominal-turn win and
the root held no tutor or Warp. It must restore the T7 win under
normal replay and pay for any extra search it creates before the
prune can be reconsidered.

The V105 sole-pass same-run eight-row gate (630 games, 24 workers)
completed with all eight prior play digests unchanged. In this run,
Hinata's two ordinary depth-5 rows totalled 2,735,002 core ms over
300 games, or 9,116.67 per game; Blood Sun's worst ordinary depth-5
seed-2002 row was 1,842,681 core ms over 50 games, or 36,853.62 per
game: **4.04× Hinata**. The 3× ceiling is 27,350.02 core ms/game, so
the measured row still needs about 25.8% less cost. The diagnostic
runner emitted sole-pass trace messages and ran under contention;
therefore this is a distance estimate, not an admission result. Its
deterministic charged-unit totals match the earlier V105 screens.
Raw output: scratch `v113_v105_same_run_gate_arm1.out`.

V81's disjoint seed-14900 30-game pair against its same-binary V80
control is now complete. All 30 winning turns and complete played
traces match between those two arms; only seed 14917 changes charged
work, 509,032→452,611 units. Total work falls 16,329,185→16,272,764
(−0.35%). This is a small population saving beside the known locked
seed-13617 +74,198-unit regression. Both arms also inherit V80's
seed-14911 T3→T4 delay relative to V77, so V81 is not adoptable.

V119 separates the two future-Warp failures under ordinary full-depth
replay. With both the root-context breakpoint key and the narrow
next-turn replan enabled, seed 2040/index 38 returns to the control's
T7 win and byte-identical full played trace; the ordinary focused
run charges 78,310 units in the no-prune arm and 108,210 in the
prune-plus-replan arm. Thus the repair is mechanically sound for this
case but the proposed Warp branch cut does not appear to buy useful
headroom. The broad future-Warp rule remains off. This is a useful
constraint on future root-dependent pruning: cache keys and committed
future line replay must both respect the root information used to
prune.

The next trial (V120) applies the V105 sole-actionless-pass shortcut
to interior rollout solves after full enumeration. The rollout caller
still applies the sole plan and simulates subsequent turns. This may
cut a large part of the residual rollout and greedy fallback costs,
but it changes budget allocation, so it is behind a default-off flag
and will be screened on costly seeds, both fixed bottoms, reference
handoffs, and full populations before any gate claim.

V120's rollout version is not worth pursuing. In an exact same-binary
pair on the two costly ordinary games, seed 2009/index 7 keeps its
T5 played digest and changes 2,732,125→2,731,282 units (−843), while
seed 2028/index 26 keeps its T5 digest and changes
2,938,526→2,938,331 units (−195). The savings are too small to
close the gate; the rollout flag remains off and no broad quality
claim is made for it. V121 instead tests the root case of exactly one
actionable plan after complete enumeration. The normal search cannot
choose differently when there is one plan, but it still scores its
future continuations; the trial is default off pending quality and
cost evidence.

V121's sole-actionable-plan shortcut also has negligible gate value.
The same-binary ordinary index-7 pair is exactly 2,732,125 units in
both arms, and index 26 changes only 2,938,526→2,937,403 units; both
keep their T5 played digests. It fired five times across the two games.
The flag stays off. A V122 turn-3 plan dump for index 26 shows the
concrete early menu behind its costly setup search: with Graven Cairns
on board and Copperline Gorge, two Explorations, Machinations, Grim
Tutor, and Lotus Field in hand, there are nine main candidates but only
three distinct action lists. The main choice is Copperline plus
Exploration, Copperline alone, or pass; six breakpoint variants of the
first plan reach the same post-apply state in this dump. The existing
generic cast-dominance fold can compare the first two safely under a
narrow low-mana premise, so V123 trials that provider hook before
considering any broader breakpoint deduplication.

The existing `MTG_CAND_DEDUP` state-key switch (V124) does not pay for
this population either. On the two focused games it keeps both T5
played digests; index 7 remains 2,732,125 units, and index 26 changes
2,938,526→2,937,532 (−994). Single-process CPU in this contended
pair is within about one percent, so there is no supported CPU gain.
Its hashing cost is not represented by charged units. The switch
remains off.

The first V123 Exploration-dominance trial kept both T5 digests, but
index 26 became *more* expensive: 2,938,526→3,314,884 units. Its fold
counters explain the cause: 4,508 cast-subset plans and 2,694
land-deferral plans were removed. The second count is unintended:
the generic fold's land rule treats an empty action list as vacuously
eligible, even though the Blood Sun provider declared no cast as
land-order independent. This changes budget allocation in a setup
hand with held tutors. V125 blocks the land fold through the existing
provider keep hook and restricts the cast fold to ordinary land
entries; it will be measured separately. No gate credit is taken
from V123.

V125 isolated the intended cast fold: its counters report 4,404
cast-subset plans removed and zero land-deferral plans removed in the
two-game focused pair. Both T5 digests remain exact, but the cost still
rises on index 26, 2,938,526→3,017,301 units (+2.68%), while index 7
is exactly unchanged at 2,732,125. Search work freed from the small
cast fold is spent on deeper continuations. The rule stays off. These
two negative trials show why a plan-count reduction alone is not a
gate win under a saturated per-decision budget. The next diagnostic
profiles CPU hotspots of a full-settings index-26 baseline run, looking
for work inside each search node that can be made cheaper without
altering decisions.

V127 sampled the exact V105 ordinary index-26 full-settings replay with
`perf record -g -e cpu-clock -F 99`: 6,056 samples over 61.3 CPU
seconds, zero lost; the game still reports T5, the same played digest,
and 2,938,526 charged units. The largest self-time functions are
`BuildSimKeyBase` 4.29%, `CollectActions` 3.63%, `operator new` 2.64%,
`CollectActivationKeys` 2.23%, `ApplyPlanDirect` 2.11%, mana-payment
lambda 2.11%, and `GameState` copy 1.95%. The sampled profile agrees
with the census that cost is spread across state keys, action/plan
construction, payment, copying and rollout simulation. No single
micro-optimization among these functions can plausibly close the
roughly 26% gate gap alone. Raw profile: scratch
`v127_perf_gi26.data` (CPU-clock samples), with paired baseline job
`v127_perf_gi26_arm1.out`.

V130 tests a narrow turn-one setup prune suggested by the owner for seed
2009/index 7. Its opening hand contains Copperline Gorge, Blooming Marsh,
Overgrown Tomb, Lotus Vale, Scorched Ruins, Exploration, and Time Warp, with
no Sun or tutor. The owner would play the fastlands before they can enter
tapped, leaving red and black on board; either fastland order is acceptable.
Overgrown Tomb remains flexible later, so it is lower priority as the first
land. A held
bounceland changes the line: with Sun missing from hand it may be worth
playing early to clear its tapped turn, while a Sun held but not yet cast
and three useful one-mana lands can make holding the bounce better. Once
Sun is active, the bounce trigger is suppressed. V130 therefore tests
only the no-bounceland case. It keeps
both first-fastland choices followed by Exploration and drops the other
opening plans; it does not alter bottoming depth or search budget.

In a same-binary ordinary seed-2009 pair, V130 preserves the byte-identical
T5 played trace and reduces 2,732,125→2,342,242 charged units (−14.27%).
Across the ordinary d5 seed-2002 and seed-3003 50-game rows, all 100 win
turns and played digests remain exact. Aggregate work changes
23,007,385→22,613,688 units in seed 2002 and
19,567,605→19,570,058 in seed 3003: net −391,244 units, or −0.92%.
The blind 2HG seed-14900 30-game row also has all 30 win turns and played
digests exact, with 14,576,442→14,565,008 units (−0.08%). The 12 saved
first-win references are all reached on their recorded winning turns with
zero shortfalls. Both seed-14819 fixed-bottom versions preserve their exact
win turns, played digests, and charged units at both T8 and T10. This prune is
locally useful but much too small to close the 3× admission gap by itself;
the V105 measured gate remains the last full same-run bar comparison.

V131 widens the same turn-one Exploration rule to one fastland and to
hands with a bounceland, when no other turn-one spell competes for the
green mana. The first V131 focused pair keeps the complete played traces
for seed 2009/index 7 and seed 2028/index 26 while reducing work
2,342,242→2,100,780 and 2,938,526→2,924,024 units respectively.
The same-binary ordinary 100-game pair has one coupled delayed win:
seed 2017/index 15 moves T7→T8; seed 3003 is identical on all 50
win turns and played digests. Aggregate units move
22,613,688→22,424,438 (seed 2002) and
19,570,058→19,619,739 (seed 3003), a net saving of only 139,569 units
or 0.33%. The reference handoffs still match 12/12.

The seed-2017 delay has a specific hidden-order mechanism. Control holds
Exploration on T1; after playing Golgari Rot Farm on T2, its bounce leaves
eight cards in hand. Cleanup discards Emrakul, which shuffles the
graveyard into the library. The resulting shuffled order happens to
deliver Blood Sun earlier, and the control wins on T7. V131 casts
Exploration and plays the Rot Farm on T1, so the hand is small enough
to avoid that forced Emrakul discard on T2. It wins on T8 in this
coupled run. Under `MTG_SEARCH_BLIND_UNKNOWN=1` with the same starting
hand, both arms take the same complete played line and have the same
outcome; V131 does not remove the blind line. The control advantage in
the coupled run depends on foreseeing a favorable Emrakul reshuffle,
so this delay is classified as shuffle clairvoyance, not a supported
nonclairvoyant quality loss. The broader blind seed-14900 2HG screen
keeps all 30 win turns and played digests exact, while work falls
14,565,008→14,521,652 units. Both seed-14819 fixed-bottom versions
also keep their exact played digests, win turns, and work counts at T8
and T10. Even with these clean checks, V131's current savings are too small
to close the admission gate.

V132 separately tests the same Exploration-first idea on current-turn T2/T3
roots with at most two available mana even after the best land drop, no
other cheap spell, and no Exploration already on board. This admits tutor
hands only when their three-mana cards cannot compete this turn. In the
focused same-binary ordinary pair, seed 2009/index 7 is unchanged at
T5/2,100,780 units and seed 2028/index 26 keeps its byte-identical T5
trace while changing 2,924,024→2,910,137 units (−0.47%). The 100-game
ordinary screen is running; the focused saving is small, so the broader
result will determine whether this branch cut is useful.

The V132 ordinary 100-game screen is complete: every win turn and played
digest matches V131, but aggregate work **increases**
22,424,438→22,464,942 units (seed 2002) and
19,619,739→19,657,887 (seed 3003). Seed 2028 saves 13,887 units,
but other setup continuations spend the freed budget elsewhere. This is
the same budget-reallocation pattern seen in V125. V132 stays off; its
specific premise is sound for the focused hand, but it is not a useful
population cost prune as implemented.

A fresh uncontented V131 census of ordinary seed 2051/index 49 finds
2,267,294 units over 85 decisions. Its heaviest T5 root alone charges
355,826 units (15.7% of the game), with 209,880 candidates scored,
1,130,146 mana-payment solves, and 486,412 Revelation package emissions
inside its searched continuations. Candidate scoring is 59% of that root;
rollout steps and greedy fallback are about 16% each. The root has
Exploration and Rakdos Carnarium on board; Blood Sun, Copperline Gorge,
Diabolic Revelation, Fastbond, Golgari Rot Farm, Grim Tutor, and Ulamog
in hand. Sun is unpayable from the current board but becomes payable
after the Copperline land drop. The played line casts Fastbond and then
Sun on T5, later winning on T6. This points to a precise pre-Sun land
choice or same-turn Sun continuation filter, but the Fastbond-before-Sun
line must remain reachable. A T5 plan-menu dump is in progress before
trying that prune.

The first T5 dump matched a nearby bottoming trial, not the exact census
root: it had Scorched Ruins in place of Grim Tutor. It still showed the
relevant structure: the sole land was Rakdos Carnarium, Copperline Gorge
made the held Blood Sun payable this turn, and both Copperline→Sun and
Copperline→Fastbond were offered. Golgari Rot Farm first would enter
tapped and bounce the only land, giving up the same-turn Sun route. A
default-off V137 provider trial cuts only bounceland-first plans when
one land is on board and an ordinary held land makes a held Sun payable.
It leaves no-Sun setup hands and active-Sun hands alone, preserving the
owner's separate bounceland-order guidance for those states. The same-
binary seed-2051/index-49 focus pair keeps the exact T6 played trace and
falls 2,267,294→2,135,816 charged units (−5.80%). A third diagnostic
hand selector and the 100-game quality screen are pending; the measured
root cost of 355,826 units is not yet attributed to this specific menu.

The third selector found the **exact** 355,826-unit root. It has the
census hand and board above, 36 initial plans, five distinct action
lists, and 16 distinct post-apply states. Six plans start with Golgari
Rot Farm, which enters tapped and bounces the only land. The other
useful first actions are Copperline→Sun and Copperline→Fastbond;
V137 preserves both. Seven Copperline→Sun entries drop the Sun
cast during plan application and collapse to land-only states. These
are payment/plan variants, so the provider's current `PlanView` (land
and actions only) cannot distinguish the valid Sun cast from those
failed variants. The exact menu supports the narrow land prune, while
the 100-game comparison still decides its population cost and quality.

The V137 same-binary ordinary 100-game pair is complete. Every win turn
and played digest matches. Charged work falls 22,424,438→22,290,315
units for seed 2002 and 19,619,739→19,557,286 for seed 3003: a net
196,576-unit saving, **0.47%** of the combined baseline. The seed-2051
focus accounts for 131,478 units of that. The remaining savings are
spread thinly across a few hands. All 12 first-win references pass.
A blind two-head 30-game pair is running. This is a valid narrow
candidate so far, but its population saving alone is far short of the
roughly 26% required to reach the 3× Hinata gate.

The V137 blind two-head seed-14900 30-game pair also keeps all win turns
and played digests exact. Its charged work is essentially flat:
14,521,652→14,521,752 units (+100, or +0.0007%). V137 remains an
experiment: it saves the targeted ordinary tail without harming these
quality screens, but has no demonstrated broad blind cost leverage.
A separate default-off V139 trial keeps the bounceland cut and also
removes pass/land-only initial plans at the same visible sole-land,
held-Sun breakpoint, preserving every spell plan including Fastbond
and payable setup tutors. That stronger rule requires its own paired
quality and cost checks.

The largest seed-3003 ordinary game, seed 3046/index 43, is a different
cost shape from seed 2051/index 49. A corrected one-game census exactly
matches the 100-game row at T5, the same played digest, and 2,331,478
units. It has **221 decision roots**, with a 7,079-unit median and only
47,368 units in the largest root. The slowest 22 roots (10%) account for
31.9% of work, so there is no single package explosion to remove here.
Across the game, charged sites are 26.9% rollout steps, 25.4% greedy
fallback beyond the horizon, 17.8% candidate scoring, 11.6% through
generic `ChargeDecisionUnits` (reported as `equip_route`, including
Revelation package-wave pricing), 9.9% group waves, and 6.9%
breakpoint waves. The top roots
are repeated T1–T3 bottoming-trial setup states with Exploration,
Fastbond and bouncelands, often before Sun. This is the full play search
used by the bottomer; reducing its depth or budget would understate the
gate cost. A useful prune here must apply across many low-mana setup
states while preserving the nonclairvoyant Sun route.

A second corrected heavy-game census, seed 3040/index 37, also matches
its 100-game row exactly at T5 and 1,950,891 units, but concentrates
more sharply: 119 decision roots, with T2/T3 pre-Sun roots at 217,665,
205,590 and 204,204 units (32.2% of the game combined). These roots
have Burgeoning, one or two ordinary lands, a held Lotus Vale and
Scorched Ruins, and often Grim Tutor; Sun is not yet accessible.
They emit roughly 125–140 thousand plans and score about 168 thousand
candidates each in searched continuations. Candidate scoring is
77–82% of their charged cost, while continuation memo hit rates are
88–90%. This is a speculative future-branch fan, distinct from seed
3046's many ordinary small setup roots. The active root-held Grim→Sun
target prune already applies to these Grim hands, so simply enabling
that rule more broadly is unlikely to explain this cost. A targeted
plan-menu dump is running to identify which visible setup branch
creates the fan.

The exact seed-3040/index-37 T2 root menu has only **two** visible
choices: cast the held Exploration, or pass. It has one untapped
Copperline Gorge and Burgeoning on board, with Grim Tutor, Lotus Vale,
Exploration and Scorched Ruins in hand. The Lotus cannot enter with
only one land to sacrifice, Scorched Ruins is already pruned before
Sun, and Grim cannot be paid. Seven of the eight initial plan variants
cast Exploration; the eighth is pass. The roughly 217,000-unit cost
comes from valuing their future continuations, not a wide immediate
menu. A new default-off V144 provider trial removes the empty pass
only when the current pre-Sun T1–T3 one-land menu has no land play or
other spell and at least one Exploration cast; it keeps every other
setup state fully searched. The focused pair and broader checks are
pending.

V144's focused seed-3040/index-37 pair keeps the exact T5 played trace
and reduces work 1,950,891→1,935,657 units (−0.78% of this game).
The 12 first-win references also pass. Despite 445,536 units in roots
that meet its preliminary state test, removing their pass option saves
only 15,234 units once search reallocates its budget. A broad screen is
not justified by this isolated cost leverage; V144 stays off while the
separate bounceland-only setup trial is evaluated.

Separately, V139's stronger held-Sun sole-land trial preserves the
exact seed-2051/index-49 T6 played trace and saves an additional
35,925 units over V137 (2,135,816→2,099,891). This is only a
single-game result; its broader cost/quality effect remains unmeasured.

The separate V145 pre-Sun bounceland-only menu trial passed all 12
first-winning-turn references. Its seed-3046/index-43 focused pair
preserves the exact T5 played trace while cutting work
2,331,478→2,226,037 units (−4.52%). The current-turn plan menu in a
nearby T1 bottoming trial had only Rakdos Carnarium versus pass with
City of Brass tapped, Exploration active, and no Sun. V145 removes
pass only when every available non-pass plan is a bounceland play in
that same visible setup shape; it leaves other land and spell choices
alone. A same-binary ordinary 100-game pair is now running to test
population reach and delayed wins.

Node-kind attribution on the exact seed-3040/index-37 baseline separates
95,471 charged units in the played game from **1,855,419 units in
bottoming trial games**. Within the trial games, 685,518 ordinary
cast/land/pass nodes consume 547,567 units (29.5%); 57,857
extra-turn-cast nodes consume 502,171 (27.1%); 103,117 Revelation
package-cast nodes consume 348,776 (18.8%); and 352,030 breakpoint
continuation variants consume 236,878 (12.8%). The same package or
extra-turn plan can occur in a searched future, so these are inclusive
decision-kind labels, not evidence that a current-turn Revelation is
available. They show why cutting one initial pass in the T2 setup
menu saves little: the repeated continuation fan is mostly ordinary
plans, extra-turn plans and Revelation packages inside the full-search
bottoming replays. The diagnostic run preserves the same 1,950,891
charged units and T5 played digest.

V145's completed same-binary ordinary 100-game pair kept every win turn
and played digest identical. Charged units fell 22,290,315→22,061,243
for the seed-2002 half and 19,557,286→19,319,954 for the seed-3003
half, a combined 466,404-unit (1.11%) reduction. Only eight of the
100 games changed charged work; the focused seed-3046/index-43 game
accounts for 105,441 units of the reduction. This supports the narrow
pre-Sun rule: when the only visible non-pass action is a bounceland
play, take it early. It does not imply that a bounceland outranks three
useful ordinary lands with Blood Sun active. The blind true-two-head
seed-14900 30-game pair also keeps every win turn and played digest
identical, and changes work only in three games: 14,521,752→14,518,319
charged units (−0.02%). V145 is a safe narrow setup prune in these
screens, but it provides little gate headroom.

The next default-off V148 trial targets a different repeat cost. In
seed-3040/index-37, node-kind attribution reports roughly 120,000
speculative Ulamog-labelled visits at each of the three most expensive
pre-Sun bottoming roots. The existing future-Ulamog guard preserves
sole-Grim roots and requires more than 20 opponent life, so it cannot
trim these ordinary solo games. V148 tests omitting hypothetical
later-round Ulamog casts only in T1–T3 roots with Grim as the sole
visible tutor, no active or held Sun, no held Ulamog, and an opponent
at 20 life. Current-round casts and the full play-search bottomer stay
available. The focused same-binary seed-3040/index-37 pair keeps the
exact T5 played digest while reducing 1,950,891→1,559,132 charged units
(−20.08%). Saved-reference and population screens are in progress;
this focused cost alone does not establish a safe general prune.

V148 passes all 12 saved first-winning-turn references. In the
same-binary ordinary 100-game pair, seed-2002 units fall
22,061,243→22,055,181 and seed-3003 units fall
19,319,954→19,204,548: only 121,468 units (0.29%) net. Of the 100
games, 98 keep exact win turns and played digests. Seed 2049/index 47
still wins T4; the control casts a redundant Ulamog after Emrakul on
the winning turn, while the trial omits Ulamog. Seed 3004/index 1
improves T7→T6 but changes its bottom from Grim Tutor to Lotus Field.
That changes the library sequence: the trial draws Blood Sun on T5 and
Emrakul from its trigger, while control reaches Sun on T6. The T6 gain
is therefore not evidence of an improved in-play choice. Both bottom
versions were then locked separately. The Lotus Field-bottom pair keeps
the exact T6 played trace and 62,113 units in both arms. The Grim-bottom
pair exposes a real T5→T6 in-play loss: control plays a visible Blooming
Marsh before Burgeoning on T2, then Grim for Sun on T3 and casts Sun on
T4; the trial skips that Marsh, cannot cast Sun until T5, and wins a turn
later. Both use the same locked bottom and draw sequence. The Ulamog
rule must preserve that early active-Exploration land-development root.
The narrow guard is not adopted; a targeted exception is being built.

V150's default-off repair preserves future-Ulamog continuation credit
at pre-Sun roots with active Exploration and a held nonsacrifice land.
In the same-binary locked seed-3004 pair, it restores the Grim-bottom
T5 played digest exactly (the unguarded arm wins T6), changing
201,049→166,688 charged units. The Lotus Field-bottom pair remains
T6 with the exact same trace and 62,113 units in both arms. A focused
seed-3040 cost recheck and population screen are pending.

The V150 seed-3040/index-37 recheck keeps the original Ulamog-trial
1,559,132 units and exact T5 played digest, so the active-Exploration
exception does not erase that hotspot saving. V150 also passes all 12
saved first-winning-turn references. In its same-binary ordinary
100-game pair, seed-2002 charges 22,061,243→22,055,181 units and
seed-3003 charges 19,319,954→18,974,831 units. Total work falls
41,381,197→41,030,012 (−0.85%). No game wins later. Seed 2049/index
47 still wins T4 but omits a redundant Ulamog cast after Emrakul; the
other 99 winning turns and digests match exactly. The seed-3004
free-run bottom choice and T7 trace are restored by the exception.
A blind 30-game screen is running before the narrow rule is considered
for the active bundle. Its measured reach is still much too small for
the 3× gate.

The V150 blind true-two-head 30-game pair finished with all winning
turns, played digests, and 14,518,319 charged units identical in both
arms. The 20-life rule does not fire in this 30-life configuration.
The repaired narrow rule passes the measured ordinary, blind, saved
reference, and both locked-bottom checks. It remains a trial flag while
the wider early pre-Sun scope is compared for incremental cost reach.

V152 is a new default-off X-prune trial. The current resource-aware
selector already limits speculative later-state Revelation X values
after Blood Sun; before Sun it still admits every X. V152 applies the
same max-X plus resource-reservation rule to later pre-Sun states when
at least four targets can be filled. Current-root X choices, states
with maximum X below four, and all max-X packages remain available.
This targets the
repeated pre-Sun package fan observed in bottoming replay. The fixed
seed-3004 Grim-bottom T5 line and saved first-win references are
required quality controls before a population screen.

V151 widened the repaired 20-life future-Ulamog guard to all early
pre-Sun roots. Its same-binary ordinary 100-game pair saves
41,030,012→40,176,705 units (−2.08%) over the narrow rule, but has
two delayed wins. Seed 3045/index 42 keeps the same bottom and first
diverges on T3: control casts a held Blood Sun and develops Graven
Cairns plus Scorched Ruins, winning T4; the wider trial casts Grim
Tutor instead and wins T5. Seed 3046/index 43 changes its two-card
bottom from Scorched Ruins plus Exploration to Scorched Ruins plus
City of Brass; the control plays City/Fastbond and several lands on
T1 and wins T5, while the trial passes T1 and wins T7. Both bottom
versions are being locked to separate the bottoming and play effects.
The locked seed-3046 comparison shows the mechanism more sharply:
City-bottom wins T7 with exact traces in both arms; Exploration-bottom
control wins T5, while the broad guard is unwon at the checked horizon.
Both versions have the same bottom and draws. On T1 both play City and
cast Fastbond, but the broad arm then stops instead of deploying the
visible Rakdos Carnarium/City land sequence. It therefore loses the
mana development that enables Sun and Revelation. The broad guard
remains off; preserving such Fastbond setup roots and the seed-3045
held-Sun route would erase much of its modest 2.08% saving.

V152 passes all 12 saved first-winning-turn references. In the
same-binary seed-3004 locked-bottom pair, both versions keep their
exact traces and win turns: Lotus Field-bottom T6 at 62,113 units in
both arms, and Grim-bottom T5 at 166,688→166,668 units. Its heavy
seed-3040 cost and population reach are pending.

The focused seed-3040/index-37 pair keeps the exact T5 played digest
but grows 1,559,132→1,561,922 charged units (+0.18%). This is a
budget-reallocation effect or a sign that the pruned X values were
infrequent there; either way the target hotspot provides no saving.
Two other heavy pre-Sun hands, seeds 2028 and 3046, are being paired
before deciding whether a population screen is warranted.

Those two V152 focused pairs finished with exact wins and digests.
Seed 2028/index 26 is byte-identical at 2,823,089 units; seed
3046/index 43 falls only 2,226,037→2,225,607 units (−430). Combined
with seed 3040's +2,790 units, the three heavy hands show no useful
cost reach. V152 remains off and does not warrant a broader screen.

A fresh `perf record -g -e cpu-clock -F 99` profile of the repaired
seed-3040/index-37 run captured 5,491 samples with zero lost. Top
self-time symbols are `BuildSimKeyBase` 3.70%, `operator new` 3.22%,
`CollectActions` 2.99%, `CollectActivationKeys` 2.29%, `memmove` 2.15%,
the shared mana-payment lambda 2.06%, and `GameState` copy 1.82%.
This is the same dispersed per-node shape seen before the Ulamog cut.
The exact played T5 result and 1,559,132 charged units match the
earlier focused run. Raw profile:
`build/scratch/bloodsun/future_cast_no_tutor/v154_perf_s3040.data`.
The remaining gate gap therefore still needs fewer repeated search
continuations rather than tuning one small C++ function.

V153 tests extending only the repaired Grim-only future-Ulamog guard
from T1–T3 roots through T4. The earlier census found just two matching
T4 roots in the seed-2028/index-26 heavy game (32,016 charged units
total), and the same-binary focused pair is entirely byte-identical:
T5, played digest `83849c1183837b89`, and 2,823,089 units in both
arms. This extension has no demonstrated cost reach and remains off.

In V150's ordinary 100-game distribution, the top one, three, six,
ten, and twenty games consume 6.9%, 17.5%, 31.2%, 44.6%, and 68.4%
of the 41,030,012 charged units respectively. A single-hand rescue
cannot meet the 25.8% gate gap; a useful prune needs to apply across
several of these shapes. The top six are seeds 2028 (dual tutors),
3046 (Fastbond/bouncelands), 2051 (held Sun), 2009 (Exploration with
large lands), 2039 (held Emrakul/Revelation), and 2046 (Revelation,
Warp, Ulamog). A fresh turn-level census is running for seed 2046 to
locate its repeated continuation branches.

The V155 seed-2046/index-44 census finishes at T7 and 1,717,405
charged units across 91 roots. Candidate scoring accounts for 869,892
units (50.6% of the game), while Revelation emits 523,299 and
traversal 635,198; the event counts are overlapping work indicators,
not additive charges. The four heaviest roots are T3 pre-Sun states
holding Revelation, Time Warp, Ulamog, Golgari/Rakdos lands, and one
or two Lotus Vales with Exploration active. The heaviest root alone
charges 202,602 units and records 181,598 Ulamog-labelled visits.
The whole run records 742,432 such visits. Raw census:
`build/scratch/bloodsun/future_cast_no_tutor/v155_s2046_gi44_census.tsv`.
V156 therefore probes only future-round Ulamog casts at visible
20-life, pre-Sun T1–T3 roots holding Ulamog, Time Warp, Revelation,
and at least two large lands. It keeps current-round casts; this is
default off until exact paired checks pass.

Land-order clarification: an early bounceland is attractive when Sun
is neither active nor held, because it clears tapped entry. When Sun
is held but not yet cast, three useful one-mana lands that establish
red and black access can make holding the bounceland better. After
Sun resolves, the bounce ability is suppressed. The
existing V145 pass prune applies only before Sun when the sole land
is already tapped, Exploration is active, and every actionable plan
plays a bounceland. It does not force a bounce over three useful land
plays or apply after Sun. Any broader land-order prune must retain
that distinction.

V156's same-binary seed-2046/index-44 pair keeps the exact T7 played
digest `39a2f3b0c73c0573` but raises charged units
1,717,405→2,008,033 (+16.9%). The 91 decision roots align exactly;
only four T3 roots change. In those four, suppressing future-round
Ulamog work sharply reduces Revelation emission, but also removes
the cheap line that lets round-win stopping skip candidates. Across
the game, Revelation emits fall 523,299→434,378 while candidate
scoring rises 869,892→1,157,939 and round-win skipped candidates
fall 813,437→709,310. The heaviest affected root rises
27,251→111,773 units. This is a search-order/cutoff effect,
not a different played line. V156 remains off and will not be
screened on the wider population. Its raw paired census is
`build/scratch/bloodsun/future_cast_no_tutor/v156_s2046_arm1_census.tsv`.

V157 tests a different cut at the same visible bottleneck: in T1–T3
pre-Sun roots holding Ulamog, Time Warp, Revelation, and two large
lands, a Revelation package with X≥2 must fetch searchable Blood Sun
when it is still missing. X=1 setup searches, held/active Sun states,
and all other roots remain unchanged. This is default off pending a
same-binary seed-2046 pair and the saved first-win references.

V157 preserves the exact seed-2046/index-44 T7 digest and lowers its
work 1,717,405→1,703,974 units (−0.78%). All 12 saved first-win
references match. The same-binary ordinary 100-game screen has all
win turns and played digests identical, but only seed 2046 changes:
total work falls 41,030,012→41,016,581 (−0.033%). The package
condition is far too rare to contribute meaningfully to the 3× gate;
V157 remains off, with no need for a blind screen. Raw pair:
`build/scratch/bloodsun/future_cast_no_tutor/v157_ordinary100_rev_sun_held_warp_big_arm{0,1}_logs`.

V158 reruns the six largest ordinary hands under the repaired V150
bundle with a single-worker per-decision census. The 726 retained
roots have zero contention flags; a 1,000-unit row filter omits only
small decisions. Their combined 12,788,370 charged units break down
into 3,623,368 candidate-scoring, 3,028,359 rollout, and 2,817,358
greedy-fallback units (these charged categories are additive).
Revelation package emissions total 5,612,691 events, but they are
work counters rather than charged units. Seed 2009 differs sharply:
805,315 rollout and 767,348 greedy units, only 16,797 Revelation
emissions. Seed 2051 has 1,029,189 candidate-scoring units and
1,366,077 Revelation emissions. Seed 2046 has 869,273 candidate
units and only 207,526 rollout units. The other three mix candidate,
rollout, and package work. A single package restriction cannot close
the full 3× gap because substantial early setup cost lies outside
Revelation. Raw file:
`build/scratch/bloodsun/future_cast_no_tutor/v158_top6_census.tsv`.

V159 probes the owner's corrected bounceland setup preference. On T1
before Sun, after Exploration has spent the sole tapped land, and with
no cheap spell still held, a playable bounceland can enter tapped now
and return that land. The trial keeps all spell plans and every bounce
choice, but cuts empty pass and ordinary second-land plans in that
specific state. Held or active Sun states do not qualify, preserving
the three-useful-one-mana-land case. It is default off pending focused
seed 2039/3018/2017, saved-reference, and population pairs.

V159's same-binary focused pair keeps the exact played digests and
winning turns for all three hands: seed 2017 T8 at 137,612 units in
both arms, seed 2039 T6 at 1,808,863 in both, and seed 3018 T5 at
267,704→252,101 (−5.8%). All 12 saved first-winning-turn handoffs
still match. The ordinary 100-game screen is running; this focused
saving does not yet establish broad reach.

V159's same-binary ordinary 100-game pair preserves every existing
winning turn or improves one: seed 3030/index 27 moves T5→T4 with
the same keep-seven. Its first divergence is the visible T1 second
land: control uses Graven Cairns after City/Exploration; trial plays
Golgari Rot Farm, clears its tapped entry, and can Grim Tutor on T2,
cast Sun on T3, and win T4 with Emrakul. Seed 3008/index 5 keeps its
T7 win but uses the early Rakdos Carnarium instead of Blooming Marsh;
the complete played digest changes and cost rises 87,937→123,633.
All other winning turns and digests match. Total cost falls
41,030,012→40,944,345 (−0.21%), with most savings in seed 2028 and
seed 3018. The blind true-two-head screen is running. This is a
quality-improving local setup prune, not a gate breakthrough.

V159's same-binary true-two-head blind 30-game pair has no delayed
wins and saves 14,518,319→14,424,277 charged units (−0.65%). Seed
14921/index 21 improves T6→T5 but changes its two-card bottom from
Golgari Rot Farm plus Emrakul to Emrakul plus Exploration. Seed
14929/index 29 keeps T4 but changes its T1 second land from Overgrown
Tomb to Golgari Rot Farm, exactly the rule's intended pre-Sun choice.
The seed-14921 result cannot be attributed to the rule's play effect
until both bottom versions are locked and compared; that pair is
running.

The locked seed-14921 pair separates the cause. With the control's
Golgari/Emrakul bottom fixed, both rules win T6 with identical digest
and 204,573 units. With the trial's Emrakul/Exploration bottom fixed,
both win T5; the land rule changes the played digest and lowers that
hand's work 118,520→68,015. Thus the free-run T6→T5 improvement is
primarily the play-aware bottom choice, while the proposed early
bounceland play also saves work without delaying either fixed hand.
V159 passes the ordinary, blind, saved-reference, and both fixed-bottom
checks and can join the active measured bundle; it is still default
off in source until broader gate adoption.

V160 separately probes extending the V159 bounce preference to T2/T3
pre-Sun states with one tapped ordinary land, exactly one active
Exploration, no active Fastbond, no floating mana, and no cheap spell
left in hand. This leaves the V159 T1 behavior active in both arms.
The one-land and zero-floating guards prevent a bounce from cutting a
currently payable three-mana tutor or losing a Lotus-sized mana
source. Seed 2046 has several heavy T3 roots in this shape; focused
paired checks are next. The extension is default off.

V160's focused same-binary pair is a complete no-op on seeds 2039,
2046, and 3046: all three winning turns, played digests, and charged
units match exactly (T6/1,808,863; T7/1,717,405; T5/2,226,037).
The apparent heavy T2/T3 shape usually has no competing ordinary
land plan after Exploration, so V145 already handles its empty pass.
The T2/T3 extension has no demonstrated cost reach and remains off;
no wider screen is warranted.

V161 probes a behavior-preserving go-off ranking fast path. When a
candidate plan casts no creature, extra-turn spell, or Revelation,
its rank can only be 2 if creatures already able to attack are
lethal; otherwise it is 0. Computing that directly skips the full
hand, package, mana, and land-drop scans for common setup plans.
The trial is default off, keeps V159's measured T1 land prune on in
both arms, and will be judged on exact traces/charged units plus
same-binary CPU task-clock pairs. Hardware instruction counters are
not available in this container (`perf stat` reports unsupported),
so CPU work needs repeated nearby controls under contention.

V161's focused same-binary A/B/A bracket on seeds 2028 and 2051
keeps both exact played digests and 2,740,103/2,135,816 charged
units. Per-job CPU core-ms are 57,952/57,425/58,141 for seed 2028
and 61,425/61,095/61,733 for seed 2051 (control/trial/control).
The trial is consistently about 0.5–1% lower, but this is still
small against host noise and the 25.8% gate gap. An ordinary 100-game
same-binary pair is running to check aggregate reach and exact play.

V161's ordinary 100-game pair keeps all winning turns, played digests,
and 40,944,345 charged units exactly. CPU core-ms are mixed:
seed-3003 falls 1,200,744→1,180,626, while seed-2002 rises
1,092,747→1,128,637. Combined CPU work rises 2,293,491→2,309,263
(+0.69%), despite the focused A/B/A bracket's roughly 1% apparent
saving. The host/workload variation is larger than this shortcut's
benefit; V161 remains off and is not a gate candidate.

After V161, the failed V156/V157/V160/V161 default-off code was
removed while their frozen binaries and measurements remain in
scratch. V162 checks a correctness guard on the successful V159 T1
bounce rule. A bounce only dominates the ordinary second land when
the first land is an ordinary one-mana source, exactly one Exploration
is active, Fastbond is absent, and no mana is floating. The unguarded
V159 rule remains the control in the same binary; the guard is a
separate default-off A/B flag until the focused and population checks
show that the known early wins and savings survive.

V162's focused same-binary guard pair is exact on seed 2028
(T5/2,740,103), seed 3018 (T5/252,101), and seed 3030
(T4/58,490), including all played digests. All 12 first-winning-turn
references match. Both fixed seed-14921 bottom versions are also exact
across guard arms: the control bottom wins T6 at 204,573 units and
the bounce-friendly bottom wins T5 at 68,015. The ordinary 100-game
pair is running to check for rare guarded states elsewhere.

V162's same-binary ordinary 100-game pair is exact: both 50-game rows
have the same winning turns, played digests, and charged units in both
arms (18,972,150 for seed 3003 and 21,972,195 for seed 2002).
The guard therefore preserves the observed V159 improvement without
affecting this population. A blind true-two-head 30-game pair is
running before the guarded form is selected for future trials.

The V162 blind 30-game pair is also exact: both arms have the same
per-game winning turns, played digest `aede5e8311349a20`, and
14,424,277 charged units. The guarded version is selected for the
next optimization trials. Its flag remains default off in source
until the bundle clears the full admission gate.

V163 tests the paired-hand tutor restriction with an explicit escape:
when both Machinations and Grim Tutor are held without Sun or
Revelation, Grim may fetch Revelation first if the current mana cannot
pay for both Machinations' transmute and Sun this turn. This matches the
visible role split in seed 12969 while otherwise requiring Machinations
to fetch Sun before Grim is spent. In the first same-binary focused
pair, seed 2028 keeps its exact T5 played digest but rises
2,740,103→2,887,531 charged units (+5.38%); seed 2044 keeps its
exact T6 digest but rises 1,088,756→1,286,079 (+18.12%). The broad
restriction is counterproductive on these heavy dual-tutor hands.
V164 is checking whether limiting the same rule to real decision roots
avoids the speculative-search cost increase.

V164's focused root-only pair does avoid it. Seed 2028 stays T5 with
the exact played digest and falls 2,740,103→2,603,377 units (−4.99%).
Seed 2044 stays T6 and falls 1,088,756→1,083,799 (−0.46%); its play
changes in a visible, favorable way. Both arms transmute Machinations
for Sun on T3. The control spends T4 on Grim Tutor for Scorched Ruins
and only casts Sun on T5; the trial casts the held Sun on T4, then uses
Grim after the engine is active. The trial uses three extra turns to
finish rather than four. A separate seed-12969 two-head replay keeps
its exact no-win result and played digest through the configured limit,
while work falls 84,468→80,584 units. The focused quality evidence is
promising; wider population and reference checks remain necessary.

V168 reruns the 12 saved first-winning-turn handoffs with the guarded
bounce and root-only paired-tutor bundle: all 12 match their recorded
winning turn (seed 5 T3, seed 8 T7, and the others as saved). The
ordinary 100-game paired screen is still running.

V167 ordinary 100-game same-binary pair has no delayed wins: all 100
per-game winning turns match. Charged work falls
40,944,345→40,757,290 units (−0.46%). Only two played digests change.
Seed 2044 is the favorable T4 Sun cast described above. Seed
3049/index 49 remains unwon by the configured limit, but the trial
transmutes Machinations for Sun on T7 and uses Grim for Scorched Ruins
on T8; the control does those in reverse order. Both have the same
keep and draws. Thus the changed no-win trace implements the intended
Sun-first priority rather than hiding a bottoming change. The result
is locally sound but still far below the roughly 26% gate gap.

V169 blind true-two-head 30-game same-binary pair also preserves all
per-game winning turns and the exact played digest; charged work falls
14,424,277→14,412,896 units (−0.079%). The paired-tutor restriction
with the missing-Revelation exception and root-only scope passes the
focused, ordinary, blind, and 12 saved first-win checks. It is a
measured local prune in the trial bundle, with the full 3× admission
gate still unmet.

V170 probes a wider source of speculative branching: in future
pre-Sun states, `MTG_BLOODSUN_X_REFINE_PRE_SUN_FUTURE=1` applies the
existing Revelation X reservation rule instead of trying every X.
Max X remains available, as do X values that reserve mana for
Fastbond/Exploration, Blood Sun, Time Warp, a held Emrakul, or a
small Sun-plus-land setup. The paired-tutor and guarded T1 bounce
rules are on in both arms. The six heaviest ordinary hands are the
first screen; any win-turn loss requires a mechanical trace and a
refined exception before wider testing.

V170 keeps all six winning turns and played digests exact. It changes
only three hands' charged work: seed 2046 1,717,405→1,708,725,
seed 2051 2,135,816→2,135,127, and seed 3046
2,226,037→2,225,607. The six-hand total falls just 9,799 units
from roughly 12.59 million (−0.078%). Seed 2009's large rollout
cost and seed 2028's dual-tutor cost are untouched. Future pre-Sun X
enumeration is therefore not a high-reach gate lever in the current
bundle; the flag stays off without a wider screen.

V171 revisits the previously measured Fastbond/Exploration cast
dominance on the current bundle. It skips an Exploration cast only
when Fastbond is already active in a speculative future round,
preserving the current credited round and the pre-Sun dual-tutor
decision-root exception that repaired prior delayed wins. The first
screen is the same six heavy ordinary hands; any larger population
test depends on both cost reach and exact winning turns there.

V171's six-hand same-binary focus keeps every winning turn and played
digest exact. It saves 88,000 units on seed 2046, 104,366 on seed
2051, 62,109 on seed 3046, and 6,979 on seed 2039, but adds
147,885 on dual-tutor seed 2028; seed 2009 is unchanged. Net work
falls 12,592,278→12,478,709 units (−0.90%). This is larger than
V170 but still modest, with a known cost counterexample. The next
checks are the ordinary population and saved first-win references.

V173's first-winning-turn check passes all 12 saved references under
the V171 cast rule. The ordinary 100-game pair is still running;
the focused and reference results do not settle its population cost
or win-turn safety.

V172 ordinary 100-game pair keeps every per-game winning turn, but
the cast cut fails the cost screen. Seed-3003 work falls
18,928,150→18,565,439 units (−1.92%), while seed-2002 rises
21,829,140→25,325,159 (+16.02%); combined work rises
40,757,290→43,890,598 (+7.69%). Seed 2050/index 48 is the
dominant counterexample: its fixed hand and complete played digest
stay identical at a T5 win, yet work grows 695,678→5,206,852 units.
The earlier six-hand focus missed this tail. The rule stays off while
the exact expensive decision is located; no full gate credit is taken.

V174 isolates seed 2050/index 48 under one worker with a per-decision
census. The control totals 695,678 charged units over 66 retained
roots. The trial's partial census already shows a T1 bottoming root
with Blooming Marsh ×2, Burgeoning, Revelation, and Time Warp but no
visible Fastbond rising from the control's 21,419 units to 452,763;
its candidate-scoring charge reaches 436,639 and the Revelation
round-win stop count falls from one to zero. This is a speculative
future-Fastbond effect in a root that cannot know Fastbond yet, not
work spent executing the played T5 combo. A new default-off
`MTG_BLOODSUN_SKIP_EXPLORATION_FB_ROOT_VISIBLE` guard requires
Fastbond active or held in the real decision root before applying
the future Exploration cut. It is being built for same-binary A/B
checks after the complete census confirms the root distribution.

The completed V174 census isolates the mechanism quantitatively.
Control has 66 retained roots, 695,678 units, 363,035 candidate-scoring
units, and 55 Revelation round-win stops. The cut has 70 roots,
5,206,852 units, 4,262,453 candidate-scoring units, and only 47
round-win stops. Several T1–T4 roots without Fastbond each hit roughly
450,000 units, dominated by about 430,000 candidate-scoring units;
the played T5 win is unchanged. The root-visible guard targets exactly
this speculative-only expansion.

V175's same-binary isolated seed-2050 A/B confirms the repair:
both arms choose the same bottom, play the same T5 win, and charge
exactly 695,678 units. The visible-root guard eliminates the
5,206,852-unit speculative blowup. V176 is checking whether the
guard retains any of V171's savings on the six heavy hands before
spending another 100-game population run.

V176's six-heavy-hand pair keeps all winning turns and played digests
exact. The visible-root guard removes V171's dual-tutor seed-2028
cost increase; that hand returns to 2,603,377 units. It still saves
7,728 on seed 2046, 9,001 on seed 2051, 62,109 on seed 3046,
and 657 on seed 2039; seed 2009 is unchanged. Total work falls
12,592,278→12,512,783 units (−0.63%). The saving is small but
distributed across real heavy shapes, so an ordinary population
screen is justified to check for another seed-2050-style tail.

V178 reruns the 12 saved first-winning-turn references on the
root-visible Fastbond build; all 12 still match. The ordinary
100-game pair is running before the rule can join the active bundle.

V177's same-binary ordinary 100-game pair preserves every per-game
winning turn and saves 40,757,290→39,977,126 charged units (−1.91%).
Seed-2002 falls 21,829,140→21,395,625; seed-3003 falls
18,928,150→18,581,501. Seed 2050/index 48 is byte-identical at
695,678 units, confirming that the visible-root guard removes the
V172 blowup in the full population too. Seven played digests change
at unchanged win turns, all with the same mulligan bottoms. Their
first differences include omitting Exploration after Fastbond or
choosing a different same-turn Revelation land package; none is a
bottoming-choice effect. A blind two-head 30-game pair is underway.

V179's blind 30-game holdout rejects the root-visible-only form
despite a 14,412,896→13,351,485-unit saving (−7.36%). Seed 14901
keeps the same two-card bottom but delays T4→T6: on T2 the control
plays Blooming Marsh and casts Fastbond, while the trial casts
Fastbond without the land; it cannot cast Sun until T4 rather than
T3. Seed 14918 also keeps the same bottom but loses its T8 win:
on T4 the control casts Fastbond, plays two lands, then Exploration;
the trial casts Exploration first, delays Fastbond until T5 and Sun
until T7 rather than T6. Both are real in-play setup losses, not
clairvoyance or changed bottoming. Seed 14926 changes its one-card
bottom from Lotus Field to Scorched Ruins but wins T5 in both;
both bottom versions need a locked replay if a refined cut survives.
V182 locks those versions under the earlier root-visible-only rule.
With Lotus Field bottomed, both arms win T5 with the same played
digest (72,842→81,556 units). With Scorched Ruins bottomed, both
win T5 (30,487→98,404 units), although the trial chooses a
different same-turn line. The free-run seed-14926 bottom switch
therefore hides no win-turn loss, but the rule raises fixed-hand
search cost on both versions; its free-run saving comes from the
bottomer choosing a different hand.
The two losses share a mechanical cause: Fastbond was merely held
at the decision root, so the speculative cast cut changed how the
search valued establishing it. A new active-at-root-only guard is
the next focused repair.

V180 tests that repair by requiring Fastbond to be active at the
decision root before future Exploration casts are suppressed.
This leaves roots merely holding Fastbond complete, including the
two blind in-play losses. The same frozen binary is checking seeds
14901 and 14918 under blind two-head settings, while V181 checks
whether the six heavy ordinary hands retain worthwhile savings.

V180's same-binary focused blind pair restores both exact played
digests and win turns: seed 14901 T4 at 2,544,333→2,542,165 units,
and seed 14918 T8 at 530,089→516,188. The active-only premise is
the needed in-play repair. V181 keeps all six heavy ordinary win
turns and played digests, but saves only 38,870 units out of
12,592,278 (−0.31%): 38,598 on seed 3046 and 272 on seed 2046.
It is too small to affect the bar alone; ordinary population and
saved-reference checks are running to decide whether it is at least
a safe local prune.

V184 passes all 12 saved first-winning-turn references with the
active-at-root guard. The ordinary 100-game pair is still running.

V183's ordinary 100-game same-binary pair preserves all per-game
winning turns and cuts 40,757,290→40,409,584 charged units (−0.85%).
Seed-2002 falls 21,829,140→21,596,149 and seed-3003 falls
18,928,150→18,813,435. Seed 2050 remains exact at 695,678 units;
the seven changed played digests are same-turn lines with identical
bottom choices. This is smaller than the unsafe V177 saving but
has no ordinary cost explosion. A blind 30-game holdout is running.

V185's blind true-two-head 30-game pair preserves all 30 per-game
winning turns and saves 14,412,896→13,351,714 charged units
(−7.36%). The formerly delayed seed 14901 keeps its T4 line;
seed 14918 keeps T8. Only seed 14926 changes its played digest,
again switching the one-card bottom from Lotus Field to Scorched
Ruins while winning T5 either way. V186 locks both bottom versions
under the new active-at-root rule to separate play effects from the
bottomer's preference before adopting the local prune.

V186's locked seed-14926 pair confirms both bottom versions are safe.
With Lotus Field bottomed, both arms keep the exact T5 digest while
work changes 72,842→91,551 units. With Scorched Ruins bottomed,
both keep the exact T5 digest while work falls 30,487→27,335.
The free-run blind saving at this index is mostly a different
bottomer choice, not a faster replay of either fixed hand; the
unchanged full-search bottoming settings remain in force. Excluding
that index, the blind row still saves 490,040 charged units (3.40%
of the original 30-game control total). The guarded rule passes the
ordinary, blind, 12-reference, two known-loss, and both fixed-bottom
checks and may join the active measured bundle.
### Clean active-Fastbond guard check (2026-11-27)

After removing the unsafe held-Fastbond root snapshot, a clean Release build
preserved both known blind losses under the active-Fastbond-only guard:
seed 14901/index 1 stayed T4 with digest `44d09a0da3d2505b`
(2,544,333→2,542,165 charged units), and seed 14918/index 18 stayed T8
with digest `4acce54d7bcbe5f0` (530,089→516,188). The seed 2050/index 48
cost regression stayed T5 with the exact digest `66be55ec69c2a457` and
695,678 units in both arms. All 12 saved first-winning-turn handoffs matched
on the same clean binary. These are spot checks of the cleaned source; the
earlier V183/V185 full screens measured the logically equivalent guarded rule.
Raw files: `future_cast_no_tutor/v187_two_blind_losses_clean_pair_*`,
`v188_s2050_clean_pair_*`, and `v189_active_only_clean_refs12.json`.

A V190 order-only trial promoted ordinary Revelation bridge packages in
speculative future turns only when the real decision root already had active
Blood Sun, active Fastbond, and Revelation in hand. This guarded the earlier
future-bridge blind bottoming counterexample, but had **zero leverage** on the
six most expensive ordinary hands: all six win turns, digests, and every
charged-unit count were identical (12,553,408 total in either arm). The trial
code was removed; the earlier broad future promotion remains unsuitable until
its bottoming/setup loss is mechanically repaired. Raw pair:
`future_cast_no_tutor/v190_future_visible_engine_top6_arm{0,1}_*`.

V191 tested the existing disabled pre-Sun Revelation refusal of packages
that fetch Scorched Ruins while leaving a searchable Blood Sun behind. In the
two package-heavy ordinary hands, seed 2046/index 44 kept its exact T7 trace
and fell 1,717,133→1,692,443 charged units (−1.44%); seed 2051/index 49
kept its exact T6 trace and 2,135,816 units. This prune addresses a sensible
package mistake, but its measured leverage is small. It remains disabled
pending a broader quality screen; it does not close the admission gap.
Raw pair: `future_cast_no_tutor/v191_presun_rev_ruins_focus2_arm{0,1}_*`.
The V193 saved-reference sweep also matched all 12 first-winning-turn
handoffs with the rule enabled. A blind 30-game full-bottoming screen is
running before deciding whether to retain the rule as a candidate.
The V192 blind screen preserved all 30 win turns and exact play digests,
but charged work rose 13,351,714→13,362,540 (+0.081%). Ten games changed
unit counts; the largest rises were seed 14914 (+17,721) and seed 14901
(+13,739), outweighing seed 14906 (−10,932). The prune is safe in this
sample but does not save population search cost, so it remains disabled.
Raw pair: `future_cast_no_tutor/v192_presun_rev_ruins_blind30_arm{0,1}_*`.

The user's clarified seed-2009 setup preference is represented by the V130
T1 Exploration filter: Copperline Gorge and Blooming Marsh are both admitted
as first land, while Overgrown Tomb is deferred. In the current frozen
seed-2009/index-7 trace, the actual T1 line plays Copperline Gorge,
Exploration, then Blooming Marsh. This is a land-order preference for that
specific setup, not an assertion that one fastland must precede the other.

A V195 diagnostic dump of seed 2046/index 44's T3 pre-combat setup root
after City of Brass plus Exploration found just two immediate plans:
Golgari Rot Farm or Rakdos Carnarium. This root holds Revelation, Warp,
Ulamog, Lotus Vale, and both bouncelands. Rot Farm supplies green for a
future Fastbond; Carnarium supplies red for Blood Sun. The high cost is in
their searched continuations, so a blanket colour-based cut of either
bounceland is not justified. The dump is diagnostic only and was not used
for timing or unit comparison; raw file:
`future_cast_no_tutor/v195_s2046_plan_dump_arm1.err`.

The V194 current-bundle same-run eight-row gate completed (630 games, 24
workers), with all eight expected play digests. The two ordinary Hinata
depth-5 rows used 965,052 + 1,333,890 = 2,298,942 process core ms over
300 games, or 7,663.14 per game. Blood Sun's worst ordinary depth-5 row
(seed 2002) used 1,483,587 process core ms over 50 games, or 29,671.74
per game: **3.87× Hinata**, above the 3× ceiling of 22,989.42 per game.
The row needs about 22.5% less core cost at this same-run reference.
Its deterministic charged work is 21,596,149 units versus V105's
23,007,385 (−6.13% across revisions). The V105 and V194 host conditions
differ, so the 4.04×→3.87× ratios are separate same-run observations,
not a measured A/B speedup. The 3× bar remains unmet; mulligan profile
generation remains stopped. Raw output:
`future_cast_no_tutor/v194_active_bundle_same_run_gate_arm1.out`.

V196 tests a default-off early pre-Sun root rule that removes empty pass
when an ordinary one-mana land-only plan is offered, provided Fastbond and
single-target or Revelation tutors are absent from hand. It keeps every land
and spell plan. The six heaviest ordinary hands preserve all exact win
turns and play digests; charged work falls 12,553,408→12,487,516 (−0.52%).
Seed 2009 saves 45,562 units and seed 2039 saves 38,112, but seed 2028
spends 27,615 more after budget redistribution. The local reduction is too
small for the gate. A V197 follow-up is measuring whether the same rule
has more leverage in speculative early turns. Raw V196 pair:
`future_cast_no_tutor/v196_safe_land_pass_top6_arm{0,1}_*`.

V197 extends that same pass cut to speculative early turns. The six-hand
pair again preserves every exact win turn and played digest, but saves only
12,487,516→12,412,386 charged units (−0.60%) relative to V196. Seed 2039
accounts for 63,226 of the 75,130 saved units; the other five hands change
little. The two variants together are still much too small for the gate,
and no broader screen is warranted. Their trial source was removed. Raw
pair: `future_cast_no_tutor/v197_future_safe_land_pass_top6_arm{0,1}_*`.

V198 remeasures exact node-kind attribution under the active V187 bundle
for ordinary seeds 2009, 2028, and 2051. Their bottoming trial searches
account for 6,688,685 of approximately 6.84 million attributed units (97.8%) and open
3,000,000 scored nodes in the diagnostic. Ordinary cast/land/pass nodes
consume 2,450,268 units (36.6%), breakpoint continuation variants
2,178,828 (32.6%), extra-turn casts 958,261 (14.3%), named tutor casts
538,397 (8.0%), and Revelation-package casts 271,334 (4.1%). The
extra-turn nodes average 17.7 charged units each versus 2.3 for ordinary
nodes. Named tutors open 758,974 nodes (25.3%) yet average only 0.7
charged units each; the instrumented wall partition attributes 21.5% of
its own thread time there, so their list/selection overhead may be
underpriced by units. The wall partition includes diagnostic clock cost
and is not a gate timing result. Separate seed-2028/2051 runs are being
collected to locate that tutor volume. Raw file:
`future_cast_no_tutor/v198_top3_nodekind_arm1.err`.

V199 split the same node-kind diagnostic by expensive ordinary hand. Seed
2028/index 26's bottoming trials charged 2,587,833 units: ordinary
cast/land/pass 1,143,733 (44.2%), breakpoints 605,370 (23.4%), named
tutors 289,106 (11.2%), extra-turn casts 259,953 (10.0%), and Revelation
packages 90,061 (3.5%). Seed 2051/index 49 charged 2,135,797 units:
breakpoints 911,139 (42.7%), ordinary casts/land/pass 417,851 (19.6%),
extra-turn casts 296,451 (13.9%), named tutors 248,042 (11.6%), and
Revelation packages 181,107 (8.5%). In seed 2051, named tutors account for
627,745 scored nodes, 41.8% of the 1.5 million-node diagnostic, and 33.1%
of instrumented thread time. The many `has-grim-tutor-cast` markers arise
mostly in speculative continuations. That makes the Grim branch fanout a
candidate for a semantic prune, though the existing narrow target prune
has shown little population leverage. Instrumented wall time includes
diagnostic clock overhead; it is not gate timing. Raw files:
`future_cast_no_tutor/v199_s2028_nodekind_arm1.err` and
`v199_s2051_nodekind_arm1.err`.

The user clarified the bounceland choice at the seed-2046 T3 setup: with
City of Brass as the sole tapped land and Exploration active, either
bounceland is acceptable, but prefer Rakdos Carnarium for the red needed
before Sun. The one-mana-land exception is Graven Cairns: with Cairns
alone, prefer Golgari Rot Farm because its black/green source unlocks
Cairns. This starting-land preference does **not** limit green after
Diabolic Revelation; Revelation may fetch lands to play with Exploration
or Fastbond during the same turn.

V200 tried the narrow City-only, current-turn-only form. In the full
bottoming seed-2046/index-44 pair, both arms kept the same mulligan,
bottomed Lotus Vale, and won T7. The T3 land changed from Rot Farm to
Carnarium, with the two bouncelands played in the opposite order on T4;
the remainder of the visible winning action sequence matched. Charged
work fell 1,717,133→1,525,211 (−11.2%). All 12 saved first-winning-turn
handoffs passed with this rule enabled. The play digest differs because
the land order differs; this is not a delayed win. A broader early
one-land rule covering the Cairns exception and speculative setup states
is being measured next. Raw files:
`future_cast_no_tutor/v200_city_rakdos_s2046_focus_arm{0,1}_*` and
`v201_city_rakdos_refs12.json`.

V202 expanded the bounceland choice to early pre-Sun speculative setup
states with a sole tapped ordinary one-mana land and active Exploration.
Seed 2046/index 44 still won T7 with the same played trace as the V200
Carnarium arm and charged 1,378,782 units versus the original 1,717,133
(−19.7%). V204 tightens the Cairns exception to apply only when no other
usable ordinary one-mana land is available in hand. The refined binary
passes all 12 saved first-winning-turn handoffs; its ordinary 100-game
and blind 30-game full-bottoming A/B screens are in progress. The post-Sun
Rot Farm preference proposed by the user is a separate candidate, because
Blood Sun removes the bouncelands' nonmana entry abilities and the
continuation has different colour needs. Raw focused output:
`future_cast_no_tutor/v202_early_bounce_s2046_focus_arm1_*`.

The V204 refined early bounceland pair is complete with full play-search
bottoming. In the 100 ordinary games, every win turn matched. Seed 2002's
50 games charged 21,596,149→21,192,053 units (−404,096); seed 3003's
50 charged 18,813,435→18,818,999 (+5,564), for a combined reduction
of 398,532/40,409,584 units (−0.99%). In the disjoint 30 blind two-head
games, all win turns **and all play digests** matched; work fell
13,351,714→13,333,106 units (−18,608, or −0.14%). Seed 2046/index 44
accounts for 338,351 of the ordinary savings, with the same mulligan
and T7 win. Seed 2039/index 37 saves 63,824 units with the exact played
digest. Three ordinary digests changed without win-turn changes:

- Seed 2005/index 3 still wins T3 with the same seven-card keep; T2
  reorders Fastbond and Blood Sun, both cast that turn.
- Seed 2046/index 44 still wins T7 with the same one-card bottom; the
  T3/T4 bounceland order changes as intended.
- Seed 3027/index 24 remains unwon by the configured limit with the
  same seven-card keep; it chooses Carnarium over Rot Farm on T1. The
  control casts a T2 Fastbond drawn after that choice, while the trial
  casts it T3. This is a hidden-draw divergence, not evidence that the
  T1 Rot Farm choice was preferable without clairvoyance. Both lines
  have Blood Sun absent through the observed game.

The saving is real but only about 1% of ordinary charged work, far short
of the ~22.5% needed for the 3× gate. The trial remains an admissible
default-off candidate pending same-run CPU cost and any additional
quality checks. Raw pairs: `future_cast_no_tutor/v204_early_bounce_ordinary100_arm{0,1}_*`
and `v205_early_bounce_blind30_arm{0,1}_*`.

The user's optional post-Sun bounceland preference is separately switchable:
when Blood Sun is active and both bouncelands are in hand, a land-only
Golgari Rot Farm plan takes precedence over the corresponding Carnarium
plan. This keeps the green needed by Fastbond/Exploration without giving
up black; no current required spell needs red once Sun is active. The
first two-game focused manifest mistakenly reused the base seed for both
indices. A corrected manifest uses seed `3003 + game_index` for the
ordinary row. In that corrected V208 pair, index 0 keeps its exact T7
digest and saves 100,496→96,377 units; index 28 keeps its exact T6 digest
and saves 1,136,871→1,070,009 units. All 12 saved first-winning-turn
handoffs also match with the post-Sun rule enabled. Ordinary 100-game
and blind 30-game pairs are running before adoption. Raw corrected pair:
`future_cast_no_tutor/v208_postsun_rotfarm_focus2_corrected_arm{0,1}_*`;
reference output `v207_postsun_rotfarm_refs12.json`.

The V209/V210 broad paired screens for the post-Sun Rot Farm preference
completed. With the refined pre-Sun rule fixed on in both arms, all 100
ordinary games kept their exact win turn and played digest. Seed 2002's
row fell 21,192,053→21,153,655 charged units (−0.18%); seed 3003's
row fell 18,818,999→18,620,319 (−1.06%), for a combined reduction of
237,078/40,011,052 units (−0.59%). The disjoint 30 blind games also kept
all exact win turns and digests and fell 13,333,106→13,214,906 units
(−0.89%). This is a modest, reproducible branch cut, not enough to close
the admission gate. Both bounceland preferences are now default on in
source with `=0` comparison switches. The post-Sun rule only drops a
Carnarium **land-only** plan when the corresponding Rot Farm land-only
plan is admitted; it keeps plans that cast spells and the possibility
of playing Carnarium later. Raw paired output:
`future_cast_no_tutor/v209_postsun_rotfarm_ordinary100_arm{0,1}_*` and
`v210_postsun_rotfarm_blind30_arm{0,1}_*`.

Cast-order audit: there is no unconditional “cast Blood Sun first”
restriction. The default-on go-off rank orders promising complete plans,
and the default-on Machinations order puts Machinations→Sun plans at the
front when both Machinations and Grim are held. The trial paired-tutor
bundle ranks a complete Machinations→Sun→cast-Sun plan above stopping
after the search when that combined bill is payable. The broader
`MTG_BLOODSUN_CAST_HELD_SUN_NOW` restriction remains off: fixed-hand
seed 12933 needs Grim→Scorched Ruins before Sun on T3 to win T4, and
seed 13617 needs Grim→Fastbond before Sun to develop its mana. The
`MTG_BLOODSUN_SUN_SETUP_FRONT` broad order-only tier is also off.

V211 repeated the post-Sun A/B with both 100-game arms **concurrently**,
six workers per arm on the same host (the Release unit build was also
running). Exact row digests and charged units matched V209. Process core
time fell 2,076,638→2,067,079 ms (−0.46%) across the two ordinary rows:
seed 3003 was 1,003,270→997,305 ms, and seed 2002 was
1,073,368→1,069,774 ms. This supports a small real CPU gain consistent
with the 0.59% unit reduction; it is not a fresh Hinata admission gate.
Raw output: `future_cast_no_tutor/v211_postsun_rotfarm_concurrent100_arm{0,1}.out`.

V212 repeated the refined pre-Sun bounceland A/B concurrently on the
same 100 ordinary games, again six workers per arm while the Release
unit build ran. The control and trial retained the V204 win turns,
digests, and units. Process core time fell 2,077,289→2,067,756 ms
(−0.46%). Seed 3003 was 1,009,323→1,006,343 ms, and seed 2002 was
1,067,966→1,061,413 ms. The arm therefore has a small CPU saving
despite the seed-3003 unit count rising slightly. With both new
preferences, ordinary charged work is 40,409,584→39,773,974 units
(−1.57%) against the V204 no-preference baseline; this remains far
short of the 3× Hinata admission gap. Raw output:
`future_cast_no_tutor/v212_presun_bounce_concurrent100_arm{0,1}.out`.

The Release `mtg-test` target was built after the two preferences became
default on. The new bounceland guard test passed 27/27 assertions,
including the Graven Cairns exception, preserving the only admitted
land, and retaining a Carnarium plan with a spell. The full Blood Sun
unit subset passed 67/67 cases and 2,472/2,472 assertions.

The rebuilt Release `mtg` binary was then run through all 12 saved
first-winning-turn handoffs with the new bounceland environment flags
**unset**, exercising their default-on settings. All 12 matched the
recorded first winning turn. Output:
`future_cast_no_tutor/v213_default_bounce_refs12.json`.

### Cast and land-order follow-up (2026-11-27)

The first Blood Sun cast-order trial ranked drop-makers, Blood Sun,
Grim Tutor, Revelation, Warp, and finishers across all states. Its
100-game ordinary A/B lost five total win turns and increased charged
work 39,831,901→40,826,173 units. Traces show two different visible
mechanisms: in seed 3003/index 6, Grim Tutor fetched Scorched Ruins
on T2 instead of casting a held, payable Blood Sun, moving T3→T4;
in seed 2002/index 11, a T4 Grim Tutor fetched Scorched Ruins rather
than Revelation, moving T5→T8. Seed 2002/index 15 became unwon by
T8. The broad order remains **off**, and these failures motivated a
held-Sun-only rank trial.

The narrow `MTG_BLOODSUN_CAST_ORDER=1` trial orders only a held Sun
and its land-drop engines; no-Sun and active-Sun states use the generic
cast ranks. All five focused counterexamples returned to their baseline
win turns, all 12 saved first-winning-turn handoffs matched, and the
100 ordinary games had no win-turn changes. Charged work fell only
39,831,901→39,773,386 units (−0.15%). Adding the separate
`MTG_BLOODSUN_SUN_SETUP_FRONT=1` tier did not improve the five focused
win turns. Both switches remain **off** pending a material benefit.

The existing post-apply land-order seen fold was tested with
`MTG_BLOODSUN_LAND_ORDER_CLASS=1`. The key now keeps lands on opposite
sides of a Blood Sun cast in separate classes; a focused unit test
checks that same-side land order is folded and cross-Sun order is not.
The 100-game ordinary trial preserved every win turn and reduced work
39,831,901→38,482,244 units (−3.39%); 12/12 saved first-winning-turn
handoffs matched and all 14 locked bottoming hands were byte-identical
to their exact control. Two ordinary games changed their played trace
without changing win turn. The fold checked 12.27 million candidate
states and skipped 604,829 twins. A simultaneous 12-worker-per-arm
CPU A/B, however, measured 3,002,289→3,012,999 process CPU ms
(+0.36%) even as the trial saved about 3.2% charged units. It is
therefore **not adopted** on that implementation. A provider-declared
uniform-class fast path is being built to remove repeated per-land
class checks and skip key construction entirely before Sun is active;
its CPU comparison is pending. Raw ordinary outputs:
`future_cast_no_tutor/v222_land_order_seen100_arm1.*` and
`v223_land_fold_cpu_{base,trial}_arm1.*`.

#### Land-order follow-up: search quality and guard (2026-11-27)

The provider-declared uniform-class fast path reduced CPU in a matched
100-game trial, but an independent blind two-head 30-game check exposed one
delayed win: seed 14911/index 11, T3→T4. Skip-limit bisection isolated the
19th land-twin skip. The two T3 poststates differed only in the order of a
Lotus Field and Scorched Ruins played after Blood Sun, but the finite-budget
search lost the second-main Time Warp continuation when the later twin was
skipped. The earlier twin's evaluation was recorded as clean, so merely
ignoring cut evaluations does not cover this case.

The active-Sun fold now keeps those twins separate when at least two large
lands entered this turn and Diabolic Revelation remains in hand. It still
keeps the Blood Sun cast as a boundary: land positions on opposite sides of
that cast cannot be folded. A guarded blind 30-game check exactly matched
the baseline win turns and play digests, and all 12 saved first-winning-turn
reference handoffs matched. In a simultaneous 12-worker-per-arm ordinary
100-game A/B after placing cheap guard checks first, CPU fell
2,769,717→2,688,203 process ms (−2.94%) and charged work fell
39,831,901→38,553,439 units (−3.21%). No ordinary win turn changed;
two played digests changed at the same win turn. With the latest blind check
and rebuilt unit suite passing, the guarded active-Sun fold is now
**default on**; `MTG_BLOODSUN_LAND_ORDER_CLASS=0` restores exact order.
Raw outputs: `future_cast_no_tutor/v239_fastguard_cpu_{base,trial}_arm1.*`.

The latest guarded blind check (`v240_fastguard_blind30`) is complete:
all 30 win turns and played digests exactly match the unfolded control;
charged work is 12,926,651 units. The rebuilt Release test binary passes
70/70 Blood Sun cases (2,480 assertions), the three focused cast/land-order
cases, and the two Maze P5b-2 fold cases. The only ordinary play changes
were seed 3014/index 11 and seed 3020/index 17, both at unchanged win turns.

A separate pre-Sun post-apply fold was tested but remains **default off**.
It preserves exact final-state equality and never folds enumeration, because
bouncelands and sacrifice lands can change the intermediate state. All 12
references and 14 locked bottoming hands matched, but the ordinary 100-game
cost rose 39,831,901→39,941,352 units (+0.27%). Seed 2002/index 38 improved
T7→T6: the alternative search found a visible T1 Dimir Machinations→Blood
Sun into Lotus Field, then cast Sun on T2. This is a targeted go-off/order
heuristic lead, not a reason to adopt the general pre-Sun fold.

#### Optionality audit: active-Sun Lotus before small land (2026-11-27)

The existing default-off `MTG_BLOODSUN_SUN_LOTUS_OVER_SMALL=1` rule is
an instance of the user's cast-optionality idea: while Sun is active,
play a held, untapped three-mana Lotus rather than a simple one-mana
land, leaving the smaller land for a later drop. A fresh matched blind
two-head 30-game A/B with full play-search bottoming reduced work
15,813,962→15,680,993 units (−0.84%) and process CPU
1,370,764→1,350,646 ms (−1.47%), but seed 7608/index 8 delayed T7→T8.
The loss came from bottoming: control kept Lotus Vale, trial kept
Blooming Marsh. Correctly locked replays (seed 7608, global index 8)
show the Vale hand wins T7 under both settings and the Marsh hand wins
T8 under both. The prune changes the Vale hand's T3 land order to
Lotus-before-Copperline Gorge while preserving its T7 win; it does not
remove the winning line.

The bottom-trial capture explains the selection. For the Marsh hand the
blind forecast draws a second Blood Sun on T1, City of Brass on T2,
Diabolic Revelation on T3, and Scorched Ruins on T6; under the prune it
finds a T6 Revelation/Time Warp chain, while the control search misses
that chain by its trial cutoff. The actual game's T1 draw is Exploration,
so the forecast is a different hidden future. The trial chooses Marsh
from that optimistic sampled continuation; the realized game takes T8.
This is a sampled-future bottoming evaluation issue, not evidence that
Lotus-first is a mechanically invalid land play. The broad rule remains
**default off** because the current 30-game screen has a real delayed
win and the small cost saving does not justify overriding that result.
Raw files: `future_cast_no_tutor/v243_lotus_current_{control,trial}_arm1.*`,
`v246_lotus_locked_{control,trial}_arm1.*`, and
`v248_{control,trial}_bottom68.json`.

A finer active-Sun Revelation-chain fold then tried classifying Lotus
Field/Vale and Scorched Ruins separately instead of disabling all land
twins in those states. This follows the cast-optionality boundary:
Field/Vale offer three mana of one chosen colour; Ruins offers four
colourless. Unit tests proved a mixed pair stayed distinct while equal
large lands could fold, and 12/12 reference handoffs still matched.
The matched ordinary 100-game A/B had no win-turn or digest change,
but saved just **19 units** (38,553,439→38,553,420) and increased
process CPU 2,902,021→2,978,213 ms (+2.63%). The blind follow-up was
stopped after this decisive cost result. The finer class was reverted;
the simpler guarded fold remains default on. Raw ordinary output:
`future_cast_no_tutor/v250_rev_class_{base,trial}_arm1.*`.

#### Narrow pre-Sun Machinations land-order fold (2026-11-27)

The broad pre-Sun post-apply fold was too expensive on the ordinary sample,
but a focused probe of seed 2002/index 38 showed a visible improvement:
the turn-one hand contains Dimir Machinations and Fastbond, and the folded
search transmutes Machinations for Blood Sun, then plays Lotus Field. Its win
moves T7→T6 with 70,696→54,592 charged units. No future draw is needed to
select that line.

The new guard allows this fold only when the decision root visibly holds
Machinations and lacks Blood Sun. The fold still checks complete post-apply
state identity; it never folds pre-apply land enumeration. In a same-binary
100-game ordinary A/B, seed 2002/index 38 was the only win-turn change
(T7→T6), and work fell 38,553,439→38,529,979 units (−0.06%). A blind
two-head 30-game check kept every win turn and played digest identical while
work fell 12,926,651→12,909,263 (−0.13%). All 12 saved first-winning-turn
references matched; all 14 locked bottoming hands kept identical win turns
and played digests, with work 1,709,557→1,708,373. The narrow guard is now
**default on**. Set `MTG_BLOODSUN_PRESUN_LAND_ORDER_CLASS=0` for exact-order
control; set `MTG_BLOODSUN_PRESUN_ROOT_MACH_ONLY=0` to reproduce the broader
trial. Raw outputs: `future_cast_no_tutor/v254_presun_mach_100_{base,trial}_arm1.*`,
`v255_presun_mach_blind30_arm1.*`, and `v257_presun_mach_locked14_{base,trial}_arm1.*`.

### Proposed full Blood Sun cast and ability order (owner review, 2026-11-27)

This is a **proposal**, not the currently enabled cast order. Each spell or
non-mana activated ability has one position. Tutor targets are choices within
those actions. A tutor or Revelation that adds a card to hand opens a searched
continuation, which runs the order again. The earlier narrow
`MTG_BLOODSUN_CAST_ORDER` trial ranked only Fastbond,
Exploration, Burgeoning, and a held Sun. A new default-off trial ranks the
full spell list below; its paired quality and cost checks are in progress.

| Nominal slot | Play | Placement rule |
| ---: | --- | --- |
| 0 | **Available land drop** | Play an ordinary land before a cast whose payment needs it. Retain the option to hold Lotus Vale, Lotus Field, Scorched Ruins, or a bounceland until after Blood Sun suppresses its entry cost. |
| 1 | **Blood Sun — cast** | Cast first when already in hand and payable. A tutor that finds it opens a continuation where this row is reconsidered. |
| 2 | **Fastbond — cast** | Cast before land plays it opens; move ahead of Sun when those lands are needed to pay for Sun. |
| 3 | **Exploration — cast** | Cast before the land play it opens; move ahead of Sun when that land is needed to pay for Sun. |
| 4 | **Dimir Machinations — transmute** | Prefer the less flexible route to missing Sun over using a held Grim Tutor when payable. |
| 5 | **Grim Tutor — cast** | Search for the missing role; the fetched card is reconsidered in the continuation. |
| 6 | **Diabolic Revelation — cast** | Search for the missing package at an affordable X; the fetched cards are reconsidered in the continuation. |
| 7 | **Burgeoning — cast** | Prepare for the opponent's next land play. |
| 8 | **Time Warp — cast** | After useful current-turn setup, except when taking the extra turn is needed to afford it. |
| 9 | **Emrakul, the Aeons Torn — cast** | Use a payable winning route. |
| 10 | **Ulamog, the Ceaseless Hunger — cast** | Use when it is the reachable faster finisher. |
| 11 | **Dimir Machinations — cast as a spell** | Currently pruned for autonomous play; its top-three manipulation follows setup actions if re-enabled. |

The available drop is a repeated slot, not a one-time turn prefix. Once
Exploration or Fastbond opens another drop, site 10 re-enumerates the next
searched land-and-cast continuation. This supports **land → Exploration → land
→ Exploration → land** when each land pays for the next cast; Maze's End I3
already tests three searched land drops with two Explorations. Land order
still matters across Blood Sun: delaying a Lotus, Ruins, or bounceland can
avoid its entry cost. The land-drop row is not a mana activation.

An alternative land placement is to put the ideal drop **after Blood Sun**
and pull a land forward when its mana is needed to cast Sun or a setup spell.
That preserves the valuable post-Sun entry for Lotuses, Ruins, bouncelands,
and shock/fast lands. Condemnation can only use this as a settled order after
checking what a tutor or extra land-play effect changes: an in-hand land that
was held for the fetched Sun, or for an Exploration/Fastbond drop, cannot be
classified as a declined play at that breakpoint. The trial will compare
same-turn wins on locked hands before any land rank is enabled.

Implementation must account for Dimir Machinations transmute being a trailing
`Channel` action in the current engine, outside the ordinary cast sorter.
Measure the complete order before enabling cast-order-based condemnation.

The full-list `MTG_BLOODSUN_CAST_ORDER=1` trial kept all win turns in the
100-game ordinary pair, but charged work rose 51,146,978→51,318,099 units
(+0.33%) and 54 played digests changed. Both arms also had the same two
shortfalls in the 12-reference committed-policy benchmark (seed 10 T4→T5,
seed 7 T3→T4); they are existing heuristic gaps, not order regressions.
Raw output: `cast_order_full_v1/{base,trial}100.*` and
`cast_order_full_v1/refs12{,_base}.out`. The full order remains default off.

A separate default-off `MTG_BLOODSUN_LAND_POSTSUN_ORDER` trial is staged.
Before Sun it leaves the land slot unsettled, preserving drops held through
tutors and land-play engines. Once Sun is active it puts the open drop at
rank 1, tied with the Sun cast, so Sun's own draw does not condemn a land
saved for after resolution. The spell rank of Sun is stable at 1 in this
trial because the breakpoint checker reads it in the *resolved* state.
This land trial requires both `MTG_BLOODSUN_CAST_ORDER=1` and the general
breakpoint-classification/land-condemnation switches; no shipping default
is changed by it. In the first 30-game paired check, all win turns matched,
but charged work rose 13,238,736→13,448,537 (+1.58%). Nine play digests
changed at the same win turn. Per-game attribution identified seed
3003/index 13 as the main cost increase (149,548→597,046 units, exact played
digest); seed 3003/index 3 saved 281,168 units. A focused branch-shape run
on index 13 showed the greedy solver subset walk expanding from 193,239 to
1,268,283 visits, concentrated around Revelation package continuations.
The land rule did fire (9,257 land condemnations in that focused game), but
the changed branch search more than offset the cut. The generic land
condemnation path lacked the spell filter's default-on searched-decision-space
gate, so it could also cut leaf rollout branches. Aligning that gate and
restoring a redundant second Sun's late *action* rank kept seed 3003/index 13
at 596,109 units; neither detail explains its cost spike. The corrected
30-game pair still kept all win turns, but work rose
13,238,736→13,424,470 (+1.40%). Only one played digest changed, and index
13 still accounted for +446,561 units. The active-Sun land slot remains
**default off**. The branch profile points to search rerouting into wide
Revelation packages, not a missing legal land play. Raw data:
`postsun_land_order_v1/{base,trial}30.*`,
`pergame_{base,trial}.out`, and `focus_3003_i13_stats_{base,trial}.err`.

The fetched-Fastbond bridge priority was revisited because a speculative
Sun-active Revelation with an open drop often needs exactly five roles:
replacement Revelation, Fastbond, two Lotuses, and Time Warp. Promoting that
package at any max X improved seed 3003/index 2 from T6 to T4, but raised
30-game work 13,238,736→14,536,947 units; seed 3003/index 7 alone added
1,367,857 units with an unchanged played line. Limiting the package to
**max X=5 or 6** reflects the real one-mana Fastbond reserve: in the changed
game 11 mana could pay X=6, but X=5 left {G} for Fastbond. This retained the
ordinary T4 result and kept seed 3003/index 7 near baseline. In the 30-game
ordinary pair, all other win turns and digests matched; work fell slightly
13,238,736→13,226,229 units (−0.09%).

The disjoint blind two-head 30-game pair had *identical* win turns and played
digests, while work rose 17,436,832→17,627,663 units (+1.09%). A blind
replay of the supposed T4 gain itself won T7 in both arms with the exact same
digest (242,496→242,498 units). Its ordinary gain depends on hidden future
draws and is treated as clairvoyance, not a quality justification. The
priority remains **default off**. The 12-reference committed-policy bench
is unchanged. Raw files: `postsun_land_order_v1/pergame_fbbridge_xmax6.out`,
`fbbridge_blind_{base,trial}.*`, and `fbbridge_s3005_blind_{base,trial}.*`.

### Revelation wide-package fast-check trial (2026-11-27)

Moving the package-width check ahead of the root exception inventory left all
100 ordinary win turns, played digests, and charged units unchanged
(38,529,979 units in each arm). The first same-seed pair suggested a CPU
reduction from 1,626,803 to 1,532,359 ms, but a repeat of the trial binary
took 1,620,301 ms. Under the current contention, that is indistinguishable
from control. The fast-check code was reverted; there is no gate credit for
this trial. Raw files: `future_cast_no_tutor/v259_rev_wide_fastcheck_100_{base,trial}_arm1.*`
and `v260_rev_wide_fastcheck_100_trial_repeat_arm1.*`.

### Post-Sun land position and condemnation separation (2026-11-27)

The first `MTG_BLOODSUN_LAND_POSTSUN_ORDER` trial declared the land-drop
condemnation slot immediately after Sun (rank 1). In seed 3003/index 13,
land condemnation after Revelation and Grim Tutor removed 9,107 held-land
continuation options in a diagnostic replay. It expanded the solve walk and
raised that game's charged work from 149,548 to about 596,000 units, despite
the same turn-4 win and played digest. Disabling only land condemnation with
the post-Sun rank still active restored 149,546 units. The nominal Sun rank
was not the cause of the spike.

Moving the proposed land slot after the tutors and land-play engines (rank 7,
before Time Warp) restored the same game's 149,546 units and kept all 30
ordinary win turns and played digests identical to control. Aggregate work
was 13,238,736→13,238,633 units, effectively neutral. The focused diagnostic
recorded zero land condemnations with rank 7 versus 9,107 with rank 1. This
is a more coherent order for tutor continuations, but provides no measured
headroom; the experimental switch stays default off. Raw files:
`postsun_land_order_v1/focus_3003_i13_{who,rank7_who}.*` and
`postsun_land_order_v1/rank7_30.*`.

The land rank is only used by breakpoint condemnation. The engine's actual
land-position axis is `Plan::land_slot`; Blood Sun already activates that
axis. A separate default-off `MTG_BLOODSUN_LAND_ENTRY_SPOTS` trial opts the
deck into the existing provider rule that prefers the latest payable spot
after Blood Sun and retains land-first when the Sun cast needs its mana. Its
first 30-game order-only screen kept every win turn and played digest,
but it accidentally omitted `MTG_BP_CLASSIFY=1` from the trial arm, so its
13,244,954-unit reading is **not** a valid order A/B against the 13,238,736
control. The corrected arm matched control at exactly 13,238,736 units and
all 30 per-game win turns/digests. Combining the order with the rank-7 land
condemnation trial matched the rank-7-only arm at 13,238,633 units, with
the same win turns/digests. Thus the position preference is inert under
this paired sample and provides no cost headroom. Raw outputs:
`postsun_land_order_v1/{spots30_aligned,combined30}.*`.

A proposed latest-only prune for Lotus Vale, Lotus Field, and Scorched Ruins
was withdrawn before measurement. The prefix probe proves the same listed
casts are payable, but it does not prove remaining **colour optionality**:
a pre-Sun Lotus can pay Sun while preserving separate red, black, and green
lands untapped, whereas a post-Sun Lotus supplies only one colour per tap.
A later Revelation or drawn card can require several colours at once. Both
land positions must remain searched until a stronger state/mana dominance
proof exists; the unsafe hook and flag were removed.

The exact reason the existing `LandEntrySpotsRule` was inert is the
prefix-probe guard: Blood Sun draws a card, so every plan casting it opens
a breakpoint and `PositionPrefixProbeGuard` returns `Blanket`. The “latest
payable” preference is only applied when that probe runs. A new default-off
`MTG_BLOODSUN_UNPROBED_POSTSUN_ORDER` trial asks the provider to prefer the
already-enumerated land-after-Sun line only when Sun is the first cast and
its exact cost is payable before the land drop. It changes list order only;
the land-first line remains searchable, preserving colour optionality and
a route for newly drawn cards.

The properly aligned 30-game ordinary pair kept every win turn, changed
five played digests, and reduced charged work 13,238,736→13,201,470
units (−0.28%). The expensive seed 3003/index 13 kept its exact T4
digest and 149,548 units. This is too little headroom against the
roughly 22.5% gate gap, and the added exact-payment query has an
unmeasured CPU cost. The ordering remains default off; no blind or
gate credit is claimed. Raw files: `postsun_land_order_v1/unprobed30.*`.

The disjoint blind two-head 30-game pair also kept every win turn, changed
two played digests, and **increased** charged work
17,436,832→17,457,992 units (+0.12%). The ordinary saving does not
generalize to the blind shape. The unprobed order stays default off; it
provides no defensible gate credit. Raw files:
`postsun_land_order_v1/unprobed_blind_{base,trial}.*`.

### T1 fastland setup trial and focused cost census

A full-default-search census of seed 2009/index 7 (depth 5, budget 20)
recorded 3,627,319 charged units and a turn-five win. The most expensive
decision roots were no-Sun/no-tutor setup hands with Exploration, Time Warp,
and Lotus/Ruins; the top eight roots consumed 40.2% of this game's work.
Across 631,043 plan enumerations, 579,515 uncached solve visits and
1,126,591 odometer visits, speculative turns five and six dominated.
The highest final-plan tags were Burgeoning (111,035), Time Warp (109,140),
Exploration (71,962), Diabolic Revelation (61,890), and Grim Tutor (19,287).
The full decision census is in `heavy_reprofile/seed2009_i7.*`.

The user's setup preference suggests a narrow prune: when turn one has an
unspent first land drop, no Blood Sun or tutor in hand, and Blooming Marsh
or Copperline Gorge is held, play a fastland before Overgrown Tomb or City
of Brass. The fastlands may enter tapped later; Tomb and City retain more
flexibility as later drops. `MTG_BLOODSUN_T1_FASTLAND_FIRST=1` implements
that rule in `BloodSunProvider::LandPlayOffered`; it was default off during
the paired trials below and was enabled after the wider screen.
Both fastlands remain eligible because their colours affect the next turn.
Staged or no-land-play fastlands do not trigger the prune.
The focused seed 2009/index 7 kept its exact turn-five win and played
digest while work fell 3,627,319→3,214,393 units (−11.4%).

In an aligned full-default-settings ordinary 30-game pair (15 games each
from seeds 2002 and 3003), **all 30 win turns and played digests matched**.
Charged work fell 13,908,325→13,475,356 units (−3.11%); the entire
432,969-unit saving came from seed 2002's 15 games. This is a local
cost candidate, not enough by itself for the roughly 22.5% admission-gap
reduction. The disjoint blind two-head 30-game pair also kept every win
turn and digest identical, with charged work 17,930,397→17,854,156
(−0.43%). Thus the gain generalizes only modestly to the blind shape.
The aligned 12 saved first-winning-turn handoffs were also identical:
10/12 exact in both arms, with the same existing seed-2 T5→T6 and seed-5
T3→T4 misses under this default-settings run. These misses are search gaps
to investigate, not new regressions from the land prune. Raw files:
`heavy_reprofile/t1fast_{base,trial}30.*` and
`heavy_reprofile/t1fast_blind_{base,trial}.*`,
`heavy_reprofile/t1fast_refs12{,_base}.*`.

The full-default ordinary 100-game pair also preserved **all 100 win turns
and played digests**. Charged work fell 51,146,978→50,666,928 units
(−0.94%). Per-game `.units` show 412,926 of the 480,050-unit saving comes
from seed 2002/index 7; other games have smaller positive and negative
cost changes. Since the exact quality screen, blind pair, and handoffs show
no regression, the narrow first-land prune is now default on; setting
`MTG_BLOODSUN_T1_FASTLAND_FIRST=0` restores the prior menu. It supplies
less than one percentage point of aggregate ordinary headroom and does not
justify restarting mulligan generation. Raw files:
`heavy_reprofile/t1fast_ordinary100_{base,trial}.*`.

Against the explicit V193/V194 admission-bundle flags, an aligned
ordinary 30-game pair also kept all win turns and played digests exact.
Work fell 10,717,586→10,678,178 units (−0.37%), entirely in seed
2002's 15 games. This is the relevant bundle check for the 3× gate;
the default-settings 0.94% saving above should not be projected onto
that gate. No new same-run Hinata ratio is claimed. The 3× ceiling
remains far away. Raw files: `heavy_reprofile/gatebundle_t1first_{base,trial}30.*`.

A separate default-off `MTG_BLOODSUN_T1_FASTLAND_SECOND` trial extends
the same no-Sun/no-tutor fastland preference to the **second** turn-one
land drop opened by Exploration or Fastbond. It does not constrain third
or later drops. Seed 2009/index 7 kept the exact T5 played digest and
fell 3,214,393→3,001,882 units (−6.61% relative to the adopted
first-drop rule). Population and blind checks are pending; raw focused
output: `heavy_reprofile/t1second_focus.*`.

The paired full-default ordinary 30-game check kept every win turn and
played digest identical, with work 13,475,356→13,262,845 (−1.58%);
the saving was confined to seed 2002's 15 games. Blind, references,
and the broader ordinary screen remain to be checked. Raw output:
`heavy_reprofile/t1second_{base,trial}30.*`.

The disjoint blind two-head 30-game pair also kept all 30 win turns and
played digests identical, but increased work 17,854,156→17,935,440
(+0.46%). The cost gain therefore does not generalize cleanly. This
second-drop flag remains default off while saved-reference and larger
ordinary checks continue. Raw output:
`heavy_reprofile/t1second_blind_{base,trial}.*`.

The 12 saved first-winning-turn handoffs were identical to the
first-drop-only control (10/12 under the default-settings script, with
the same seed-2 and seed-5 shortfalls). The ordinary 100-game pair also
kept every win turn and played digest identical, but the 212,355-unit
net saving (50,666,928→50,454,573, −0.42%) came almost entirely from
seed 2002/index 7 (−212,511); the other 99 games netted +156 units.
The blind work increase made that isolated ordinary result insufficient
as a general gate lead, so the second-drop extension was still off at
this stage.
Raw files: `heavy_reprofile/t1second_refs12.*` and
`heavy_reprofile/t1second_ordinary100_{base,trial}.*`.

An aligned 30-game check under the explicit V193/V194 gate bundle
changes the cost interpretation: with the first-drop rule active in
both arms, second-drop pruning kept all 30 win turns and played digests
identical while work fell 10,678,178→10,515,186 (−1.53%). This is
still concentrated in seed 2002, but that is the gate's worst ordinary
row. A bundle-specific 12-reference handoff is running before the
default decision. Raw files: `heavy_reprofile/gatebundle_t1second_trial30.*`.

The bundle-specific first-winning-turn sweep matched **all 12/12** saved
references. Given the exact ordinary and blind win turns, and the
positive gate-bundle ordinary result, the narrow second-drop rule is
now default on; `MTG_BLOODSUN_T1_FASTLAND_SECOND=0` restores that one
land choice. The blind unit increase and the one-hand concentration
remain limits on its expected population benefit. The combined
first/second-drop rules are still incremental relative to the gate gap.
Raw output: `heavy_reprofile/gatebundle_t1second_refs12.*`.

The default-off post-Sun land-position experiments above were removed
from source after their neutral/worse paired results. This removes the
Blood Sun `LandEntrySpotsRule` override and the unprobed ordering hook;
the ordinary land-first and later-position options remain enumerated by
the existing solver. The default-off cast-order/condemnation experiment
is separate and remains recorded above.

### Remaining gate-bundle branch costs after the fastland rules

A corrected, one-worker census of the two largest hands in the 30-game
gate-bundle sample reproduced seed 2002/index 7 at T5/1,337,827 units
and seed 3003/index 3 at T6/1,302,397 units. The first diagnostic run
used the batch base seeds instead of base seed plus game index; it
profiled different games and is excluded. The serial run reports zero
contended per-decision rows. In seed 2002/index 7, turn-one bottoming
and play decisions consume 782,314 units (58.5% of the game). The
largest root is a 122,372-unit bottoming trial with a tapped Copperline
Gorge and Exploration in play, holding Blooming Marsh, Lotus Vale,
Overgrown Tomb and two Scorched Ruins. In seed 3003/index 3, the
largest root is a 232,983-unit turn-four bottoming trial with no board:
Blood Sun, Fastbond, Exploration, Blooming Marsh, two bouncelands,
Lotus Vale and Time Warp in hand. It walks 399,612 odometer positions
and returns 30,443 plans.

Across those two games, the branch report records 796,023 plan-list
calls, 3,266,080 odometer positions and 488,529 final plans. Time Warp
is the largest named optional group (675,828 positions), then Diabolic
Revelation (449,110). Cast tags in returned plans are led by Revelation
(115,687), Time Warp (80,801), Grim Tutor (71,918), Blood Sun (70,799),
Burgeoning (63,447), Exploration (53,403), and Machinations transmute
(49,833). Charged work splits into candidate scoring 32.5%, rollout
steps 25.9%, greedy fallback 23.2%, and lookahead breakpoint waves
12.1%. The `MTG_BRANCH_SHAPE` hypothetical interchangeable-copy ratio
is only an upper bound; existing hand-copy folds already remove some
of those permutations. Raw files:
`heavy_reprofile/gatebundle_heavy2_serial_{census.tsv,out,err}`.

A cost-only go-off rank fast path checked whether each plan could add
an extra turn or Revelation package before doing the normal rank scan.
Two reversed-order 30-game A/B pairs under the gate bundle kept every
win turn, played digest, and charged unit identical at 10,515,186 units,
but process CPU totals were control/trial 449,571/458,794 ms and
455,976/454,971 ms. The extra per-plan predicate did not produce a
stable CPU saving and was removed. Raw files:
`heavy_reprofile/gooff_fastzero_{base,trial}30{,b}.*`.

The follow-up moved the early return after the ordinary cast loop, so
it added no extra pass through selected actions. It too kept every
win, digest and unit exact at 10,515,186 units. In reversed-order
30-game pairs, process CPU totals were control/trial
462,018/465,127 ms and 464,811/465,414 ms. The shortcut again failed
to save CPU and was removed. Raw files:
`heavy_reprofile/gooff_skip_tail_{base,trial}30{,b}.*`.

The narrow Burgeoning-with-active-Sun-and-Fastbond cast prune was also
tested under the gate bundle. Its first 30-game pair kept all win turns
but changed four same-turn traces and saved 1.72% charged units; CPU
rose in both run orders before its predicate was optimized. Moving the
cheap Burgeoning name check first and using hand size as a life bound
left the same search results and units, with mixed CPU results under
reversed run order. The 100-game pair then saved 37,767,028→37,167,915
units (−1.59%) but changed seed 3003/index 40 T5→T4 and index 48
T6→T7. Both kept their opening hand. The delayed index 48 cast
Burgeoning on T2 under the prune, then developed Blood Sun one turn
later; the broad speculative prune redirected the early setup search.
Restricting the rule to a decision root that already visibly has Sun
and Fastbond restored index 48's T6 and index 40's original T5, but
the 30-game cost became 10,515,186→10,515,209 units (+23), with all
plays exact. This removes its useful branch cut. The trial flags and
code were removed. Raw files: `heavy_reprofile/burgeoning_fb_*`.

The same-binary 100-game gate-bundle comparison of **both** turn-one
fastland rules off versus on overturned the smaller sample's cost result.
All 100 win turns matched; one played digest changed at the same win turn.
Charged work rose 37,275,799→37,767,028 units (+1.32%) and summed CPU
rose 2,092,475→2,119,833 ms (+1.31%). Seed 2002/index 7 still saved
171,294 units, but index 36 added 316,693; seed 3003/index 46 added
325,121. The latter two kept Blood Sun in the opening hand and their
first two played turns were unchanged, so the extra work comes from
speculative search, not the direct turn-one land choice. A current-root-turn
restriction is being measured before deciding whether to retain the rules
as defaults. Raw files: `heavy_reprofile/final_fastland_{off,on}100.*` and
`heavy_reprofile/trace_fastland_off_traces/*`.

The same-binary first-drop-only 100-game arm also kept every win turn,
with one same-turn digest change, but increased charged work to
37,865,089 units (+1.58% over both-off). Seed 2002/index 36 still added
316,693 units and seed 3003/index 46 added 256,271. The current-root-turn
guard was inert in four focused games, including both regressions and the
seed 2002/index 7 saving; it does not resolve the bottoming or same-turn
speculative cost. The second-drop-only arm is being checked separately.
Raw files: `heavy_reprofile/final_fastland_firstonly100.*` and
`heavy_reprofile/root_fastland_heavy4_logs/*`.

The second-drop-only 100-game gate-bundle arm preserved **all 100** win
turns and played digests, while work fell 37,275,799→37,128,959 units
(−0.39%) and summed CPU fell 2,092,475→2,078,454 ms (−0.67%). Seed
2002/index 7 saved 162,992 units; the other 99 games netted +16,152.
This isolates the useful cut from the first-drop rule's speculative
regressions. A disjoint blind two-head pair is running before the final
default. Raw files: `heavy_reprofile/final_fastland_secondonly100.*`.

The broad second-drop arm could suppress City of Brass even though no
fastland can supply its blue mana, or could replace Tomb with Copperline
when black is missing. The narrowed trial only prefers a held Blooming
Marsh over Overgrown Tomb on the second T1 drop, while Marsh would still
enter untapped (at most two other lands). The two lands both supply
{B}/{G}; Tomb remains available for a later untapped entry. The focused
seed 2002/index 7 still wins T5 with the exact played digest and uses
1,426,046 units versus the both-off 1,509,121 (−5.5%), though less saving
than the broad second-drop arm's 1,337,827. Population and blind screens
of this color-safe cut follow. Raw focused files:
`heavy_reprofile/narrow_second_focus_logs/*`.

The narrow, tapped-entry-guarded second-drop rule passed the 100-game
gate bundle with every win turn and played digest identical to both-off.
Work fell 37,275,799→37,192,724 units (−0.22%). Exactly one game changed
charged work: seed 2002/index 7 saved 83,075; the other 99 were identical.
Summed CPU fell 2,092,475→2,077,874 ms, but this is less stable under
contention than units. The blind pair and 12 reference handoffs are next.
Raw files: `heavy_reprofile/final_fastland_narrow100.*`.

The disjoint blind two-head 30-game pair was exact: all 30 win turns,
played digests, and per-game charged units matched at 12,919,977 units.
The narrowed second-drop rule did not fire on a played or searched hand
in this sample, so the pair is a safety screen rather than evidence of
population savings. The 12 first-winning-turn handoffs are running.
Raw files: `heavy_reprofile/final_fastland_{secondonly_blind_off,narrow_blind}.*`.

The gate-bundle saved-reference sweep matched all **12/12** first-winning
turns with the narrow second-drop rule. The rule is approved for a
default-on setting after the current experiment finishes; the broad
first-drop arm remains off. Raw output:
`heavy_reprofile/final_fastland_narrow_refs12.{out,json}`.

The narrow second-drop rule is now **default on**; setting
`MTG_BLOODSUN_T1_FASTLAND_SECOND=0` restores the complete Tomb choice.
The broad first-drop rule is **default off** because its 100-game cost
regressed. This is a small measured gain, not a solution to the 3× gate.

The pending-extra-turn Time Warp cast cut was checked under the same gate
bundle with the narrow land rule on. Its 30-game A/B kept all win turns,
but changed 12 played digests and raised work 10,634,511→10,639,900
units (+0.05%). The largest increases were seed 3003/index 11 (+7,374)
and index 5 (+2,845); the cost savings were small and scattered. This
cut has no aggregate headroom in the current search and remains default
off. Raw files: `heavy_reprofile/pending_warp_{base,trial}30.*`.

A new full cast-order/condemnation trial kept land condemnation off to
isolate spell breakpoint cuts. Against the default-order 30-game gate
control (10,634,511 units), full spell order alone kept every win turn
and used 10,155,689 units (−4.50%), though 18 played digests changed.
Enabling `MTG_BP_CLASSIFY=1` on top of that order preserved all 30 win
turns and every played digest relative to the order arm, and used
10,130,621 units (a further −0.25%). This is a short-sample lead only;
the broader gate and blind quality screens are required before changing
defaults. Raw files: `heavy_reprofile/cast_condemn_{base,trial}30.*`.

The 100-game gate-bundle order-only arm reversed the 30-game result.
Against the narrow-land default, charged work rose
37,192,724→37,560,589 units (+0.99%). Seed 3003's 50 games saved
457,609 units, but seed 2002's added 825,474. Seed 2002/index 15
changed from T8 to no win by the T8 cutoff; 52 played digests changed.
The loss is mechanically traceable: both arms keep the same opening hand,
but full order casts two extra Explorations and plays an extra Blooming
Marsh on T1–T2. The default line holds them, reaches eight cards on T3,
discards Emrakul, and shuffles its graveyard into the library. That
reshuffle makes Blood Sun the T6 draw and enables the T8 win. The order
line avoids the discard and draws Scorched Ruins, City, Lotus Vale,
Copperline Gorge, and Revelation instead of Sun through T8. This win
depends on the hidden reshuffle outcome; it is not evidence that the
early-Exploration line is strategically worse, but the measured gate
cost increase is real. A new default-off root-visible-route guard is
being tested to leave no-Sun/no-tutor setup in its existing order.
Raw files: `heavy_reprofile/cast_order_gate100.*` and
`heavy_reprofile/cast_loss_{base,order}_traces/*`.

The root-visible-route guard disables the full cast order for a search
root with no active Sun, held Sun, or held tutor. It restores seed
2002/index 15's T8 win at the control's 131,275 units. On the first
30 gate games, it keeps every win turn and uses 10,160,269 units versus
the default order's 10,634,511 (−4.46%). The 100-game gate screen is
running to determine whether that saving survives the costly later
indices. Raw files: `heavy_reprofile/cast_rootroute_{i15_logs,30}*`.

The root-visible-route guard restored all 100 gate win turns, including
seed 2002/index 15 T8, but did not repair the cost reversal. Work rose
37,192,724→37,552,443 units (+0.97%). Seed 3003's 50 games saved
475,384 units; seed 2002's added 835,103. Serial per-decision census of
the three largest regressions found seed 2002/index 29 adds 357,126
units at its real T6 pre-Sun decision; index 48 adds 284,449 in T1
bottoming trial decisions; index 44 adds 115,743 in T4 bottoming trials.
Index 44's entire played trace remains exact, so its increase is purely
search rerouting. The first two keep the same win turn and differ later
in the played line. Raw data: `heavy_reprofile/cast_rootroute_100.*` and
`heavy_reprofile/cast_heavy3_{base,order}_{census.tsv,traces/*}`.

The 511,561-unit saving in seed 3003/index 14 comes mostly from T3:
bottoming trials save 242,596 units and the real T3 root saves 252,347.
Sun is cast on T3; the opening hand visibly has both Dimir Machinations
and Grim Tutor but no Sun. In contrast, the costly seed 2002/index 29
and index 48 start with Sun held, while index 44 has Revelation but no
Machinations/Grim pair. A new default-off full-order domain is being
tested: an active-Sun decision root, or a root holding both Machinations
and Grim while Sun is missing. This keeps the useful ordered tutor
bridge without imposing the full combo order on other pre-Sun setup.
Raw seed-3003 files: `heavy_reprofile/cast_s3003_i14_{base,order}_*`.

The focused same-binary four-game check supports that boundary. Seed
3003/index 14 remains T4 and saves 512,205 units
(1,226,755→714,550). Seed 2002/index 29 remains T7 with exactly
381,599 units in both arms; index 48 remains T5 at 678,358→678,359;
index 44 remains T7 with an exact played digest and 1,246,427 units in
both arms. Some same-turn play digests differ in the other three, so
this is not a quality pass by itself. The 100-game gate comparison is
running. Raw files: `heavy_reprofile/cast_pair_{control4,focus4}.*`.

The 100-game gate arm for that domain saved
37,192,724→36,819,043 units (−1.00%) and summed CPU
2,077,874→2,026,584 ms. Seed 3003 saved 607,881 units, but seed
2002 added 234,200. One win delayed: seed 2002/index 43 T3→T4;
the charged work for that game was identical at 43,941 units. Both
arms keep the same opening hand and play the same line through the
second extra turn. In the third, control casts a **second Blood Sun**
before Grim Tutor, draws Diabolic Revelation, then tutors with that
information and completes the T3 win. The order arm casts Grim Tutor
first, shuffles, and then its second Sun draws Golgari Rot Farm; its
chain ends and wins T4. This is an actionable cast-order error:
draw before a tutor shuffle. A default-off refinement places a
redundant Sun's draw immediately before Grim Tutor/Revelation in the
full order, while retaining Fastbond/Exploration ahead of it.
Raw files: `heavy_reprofile/cast_pair_gate100.*` and
`heavy_reprofile/cast_pair_i43_{base,trial}_traces/*`.

The redundant-Sun-before-tutor rank restores that focused game to T3
at the exact 43,941 charged units. The repaired third extra-turn
continuation casts Blood Sun, draws, and only then casts Grim Tutor;
it finds the Revelation/Emrakul chain on T3. A same-binary 100-game
control and trial are running to check other hands. Raw focused files:
`heavy_reprofile/cast_pair_drawfirst_i43_{logs,traces/*}`.

The repaired rank's same-binary 100-game gate A/B saved
37,192,724→36,750,720 units (−1.19%) and summed CPU
2,042,679→1,995,139 ms. Seed 2002/index 43 returned to T3, but
index 29 delayed T7→T8; all other 99 win turns matched. Index 29's
work changed by just one unit. The played lines coincide until its
second T7 extra turn. Control casts Revelation X=4 first, shuffles,
then casts a second Sun and **randomly draws Ulamog**; it can cast
Ulamog and Emrakul on T7. The draw-first order casts Sun before the
tutor shuffle and draws City, then finds the same X=4 and X=3
Revelation packages, but lacks Ulamog until T8. The control's T7
witness relies on the hidden post-shuffle Ulamog. A different T7
package has not yet been ruled out; blind and saved-reference screens
are next, with a deeper package check if needed.
Raw files: `heavy_reprofile/cast_pair_drawfirst_{control100,trial100}.*`
and `heavy_reprofile/cast_pair_i29_{base,trial}_traces/*`.

The disjoint blind two-head 30-game pair kept all win turns, but charged
work rose 12,919,977→12,964,749 units (+0.35%) and 25 played digests
changed. This limits the generality of the gate-bundle cost gain. The
12 saved first-winning-turn handoffs are running; the order remains
default off while its quality and package reachability are checked.
Raw files: `heavy_reprofile/cast_pair_drawfirst_blind_{base,trial}.*`.

The repaired order matched **12/12** saved first-winning-turn handoffs
under the gate bundle. This does not settle seed 2002/index 29's
unreferenced T7 shuffle line; a deeper reachability probe is planned.
Raw output: `heavy_reprofile/cast_pair_drawfirst_refs12.{out,json}`.

A focused blind replay of seed 2002/index 29 kept the same opening
hand in both arms. Under blind unknown-card search, the control did
not win by the T8 cutoff while the repaired cast order won T7;
charged work was 214,264→181,236 units. This supports treating the
ordinary control's T7 post-shuffle Ulamog draw as a clairvoyant witness,
not a general quality reason to prefer tutor-before-draw. A depth-8,
budget-0 diagnostic with the repaired order found a different T6 route:
cast held Sun on T5, draw Revelation, and chain from there. Its 5,421
units reflect the different search regime, so this is a reachability
lead rather than a gate cost comparison or proof from the same T7
state. Raw files: `heavy_reprofile/cast_pair_i29_blind_{base,trial}.*`
and `heavy_reprofile/cast_pair_i29_d8b0*`.

With the pair-or-active full order and draw-first second Sun, enabling
spell breakpoint classification (`MTG_BP_CLASSIFY=1`, land condemnation
off) kept all 30 gate win turns and every played digest exact. Charged
work fell 10,065,165→10,043,175 units (−0.22%), while process CPU rose
392,939→397,603 ms under contention. A 100-game arm is running to
assess whether the tiny branch saving persists and justifies the
classification overhead. This remains a trial; the global flag is off.
Raw files: `heavy_reprofile/cast_pair_condemn_{base,trial}30.*`.

The 100-game spell-classification arm also kept every win turn and
played digest exact relative to the repaired cast order. It saved
36,750,720→36,711,090 units (−0.11%) but raised summed CPU
1,995,139→2,007,443 ms (+0.62%). The saved work is too small to
justify this global overhead. `MTG_BP_CLASSIFY` and land condemnation
remain default off; a future provider-scoped classifier could revisit
the result if measured CPU improves. Raw files:
`heavy_reprofile/cast_pair_condemn_trial100.*`.

The **pair-or-active cast order** and the redundant-Sun draw-before-tutor
rank are now default on. Set `MTG_BLOODSUN_CAST_ORDER=0` for the generic
order; `MTG_BLOODSUN_CAST_ORDER_PAIR_OR_ACTIVE=0` reproduces the broad
order; `MTG_BLOODSUN_REDUNDANT_SUN_BEFORE_TUTOR=0` restores the late
second-Sun rank. The default order is limited to roots with active Sun
or with both Machinations and Grim while Sun is missing. The proposal
table above remains a nominal full order: Machinations transmute is a
separate Channel action, and the land drop is still searched in multiple
positions. The ordinary 100-game gate saving is 1.19% charged units;
blind 30 win turns and all 12 saved first-winning-turn references match.
Seed 2002/index 29's ordinary T7→T8 difference is the traced hidden
post-shuffle Ulamog draw; focused blind replay favors the new order.
This remains far short of the 3× Hinata admission bar.

The diagnostic seed 2002/index 29 also exposed a visible setup lead.
At T5 the hand holds a payable Blood Sun, but the default search casts
Grim Tutor and does not play Sun until T7. With the existing default-off
`MTG_BLOODSUN_SUN_SETUP_FRONT=1` plan-order tier, it casts Sun on T5,
draws Revelation, and wins T6 rather than T8. Charged work falls
381,600→205,712 units in the same-binary focused pair. The Revelation
draw is hidden luck, but the decision to cast a payable Sun is visible
and follows the user's standing setup preference. A paired gate sample
is running before any default change. Raw files:
`heavy_reprofile/sunsetup_i29_{base,trial}_{logs,traces/*}`.

In the same-binary 30-game gate sample, enabling the existing Sun-setup
front tier with the newly adopted pair-or-active cast order kept every
win turn, changed three played digests at the same turns, and reduced
work 10,065,165→10,038,293 units (−0.27%). Seed 2002 saved 107,809
units, while seed 3003 added 80,937, led by index 14 (+105,719).
The 100-game gate arm is running before adopting or narrowing this
plan-order rule. Raw files: `heavy_reprofile/sunsetup_{base,trial}30.*`.

The broad Sun-setup front tier's 100-game arm saved
36,750,720→36,502,285 units (−0.68%). It advanced seed 2002/index
29 T8→T6 but delayed index 43 T3→T5; every other win turn matched.
The index-43 trace shows the real resource reason: with Sun in hand,
T2 Grim Tutor fetches **Scorched Ruins**, leaving T3 mana to cast Sun,
play Ruins without its sacrifice cost, and cast Time Warp. The broad
tier instead casts Sun on T2 and must spend T3 mana on Grim, delaying
the chain. This is not merely a hidden-draw difference; the tutor's
mana timing matters. A new default-off refinement fronts a held-Sun
cast only when the decision root already holds Scorched Ruins, Lotus
Vale, or Lotus Field, and only in the current decision turn. It should
retain index 29's Sun-first line while leaving index 43's Grim bridge
available. Raw files: `heavy_reprofile/sunsetup_trial100.*` and
`heavy_reprofile/sunsetup_i43_trial_traces/*`.

The narrowed held-big-land setup tier reproduces both focused
counterexamples on the new binary: seed 2002/index 29 wins T6 at
205,712 units, while index 43 retains its T3 win at 43,941 units.
The 100-game gate check is running. Raw files:
`heavy_reprofile/sunsetup_heldbig_focus2.*`.

The narrow tier's first 100-game gate arm preserved every prior win
turn and advanced seed 2002/index 29 T8→T6. Against the previous
default result, charged work fell 36,750,720→36,532,921 units
(−0.59%); five played digests changed. Seed 2002 saved 265,681 units,
while seed 3003 added 47,882. A same-binary default control is running
to confirm those comparisons, followed by blind and saved-reference
screens. Raw trial files: `heavy_reprofile/sunsetup_heldbig_trial100.*`.

The same-binary 100-game control confirmed that 36,750,720→36,532,921
unit result, with no delayed win turns. The disjoint blind 30-game screen
saved 12,964,749→11,675,998 units (−9.94%) and advanced seed
14929/index 29 T4→T3, but seed 14912/index 12 changed T7→T8. That
game kept the same seven-card mulligan hand, then **bottomed a different
three-card subset**: control bottomed Dimir Machinations plus two
Explorations; trial bottomed Blood Sun plus the two Explorations. Locking
both subsets and replaying both binaries produced identical play digests
and turns under either search order: the Machinations bottom wins T7
at 112,098 units; the Sun bottom wins T8 at 76,759 units. The setup
order did not slow an in-game line.

`MTG_BOTTOM_TRIAL_TRACE=1` found the reason the bottom choice flipped.
The control's best candidate forecast was the Machinations subset at
T6. With the new setup order, the Sun-bottom subset forecast T5 and
displaced it. Capturing that trial showed its blind sampled library
giving Lotus Field on T2 and Blood Sun on T3; the actual locked game
draws Time Warp and Overgrown Tomb, so the forecast's T5 route is not
available there. This is a blind rollout sample miss, not a reachable
play regression; the bottomer still uses full play search settings.
Both hands were tested explicitly, as requested. Raw files:
`heavy_reprofile/sunsetup_i12_locked_{base,trial}.*` and
`heavy_reprofile/sunsetup_i12_{bottomtrace_*,predicted57.json}`.

All 12 saved first-winning-turn references match with the narrow tier.
It is now default on as `MTG_BLOODSUN_SUN_SETUP_HELD_BIG=1`, with `=0`
restoring the previous plan order. The broader `SUN_SETUP_FRONT` remains
default off because seed 2002/index 43 has a real Grim→Ruins setup
bridge that it delays two turns. The narrow order's 0.59% ordinary-gate
saving is useful but still far below the 3× Hinata admission bar; no
mulligan profile generation has been restarted. Raw reference check:
`heavy_reprofile/sunsetup_heldbig_refs12.*`.

A follow-up tried extending the full spell cast order to roots holding
both Sun and a large mana land, with land positions still fully searched.
The same-binary ordinary 30-game pair preserved all win turns but changed
three play digests. With spell condemnation on and land condemnation off,
work fell 9,998,174→9,964,987 units (−0.33%); with condemnation off,
work fell 10,019,995→9,989,443 (−0.30%). CPU rose slightly in both
arms, so the added ordering reach is too small to help the admission
gate. The temporary `MTG_BLOODSUN_CAST_ORDER_HELD_BIG` flag and code
were removed; only the narrower held-Sun plan-front tier above remains.
Raw pairs: `heavy_reprofile/cast_heldbig_{base,trial}30.*` and
`heavy_reprofile/cast_heldbig_order{base,trial}30.*`.

The pre-Sun Grim→Scorched Ruins target cut was also screened under the
current gate bundle. It kept all 30 win turns and played digests, but
raised work 10,019,995→10,211,618 units (+1.91%). Seed 2002/index 6
accounted for +193,374 units. A one-worker census of that fixed game
shows 304,380→490,511 units, 3.54M→7.27M odometer positions, and
336,495→471,843 Revelation package emissions; the extra work begins
in speculative T1 searches, not a changed played turn. Those heavy
states hold Revelation and can use it to find Sun. Enabling the existing
`GRIM_NO_PRE_SUN_RUINS_REV_GUARD` exemption restores that game's exact
67 census rows and 304,380 units. The guarded 30-game screen has no
win-turn or digest changes and only a 4,083-unit cost increase, so this
target cut has no useful reach in this bundle. Both flags stay off.
Raw files: `heavy_reprofile/grim_no_presun_ruins_{trial,revguard}30.*`
and `heavy_reprofile/grim_presun_i6_{base,trial,revguard}_census.tsv`.

A direct plan-list trial excluded a plan casting two Time Warps in one
main phase when its input hand had at most seven cards. The one-Warp
plan remained available to take the extra turn and replan. In the
same-binary 30-game screen, every win turn matched, but eleven played
digests changed and work rose 10,019,995→10,059,028 units (+0.39%).
Seed 3003/index 8 contributed +43,068 units. Its fixed trace still
wins T6 and never plays two Warps in one phase; the first played
difference is only the position of a Lotus Field relative to Grim
Tutor on T6. The per-decision census attributes the cost expansion
to alternate bottoming-trial roots with Sun, Grim, and large lands,
not to executing a duplicate Warp. This prune did not buy useful
headroom and its temporary flag/code were removed. Raw files:
`heavy_reprofile/defer_second_warp_{base,trial}30.*` and
`heavy_reprofile/defer_second_warp_i8_{base,trial}_census.tsv`.

An initial active-Sun Revelation package trial required a land-drop
engine in a six-or-more-card package containing replacement Revelation,
Time Warp, and two Lotuses when none was already held or active. It
preserved all 12 first-winning-turn references and all 30 ordinary win
turns and played digests, but saved only 10,019,995→10,014,031 charged
units (−0.06%). The rule was broadened to other X≥6 two-Lotus packages
with the same no-engine and direct-finisher guards for a reach check;
that broader arm remains default off. Raw strict trial:
`heavy_reprofile/rev_two_lotus_drops_{refs12,trial30}.*`.

Broadening the rule to every active-Sun X≥6 two-Lotus package lacking
a fetched land-drop engine also matched all 12 references and all 30
ordinary win turns, but changed one played digest and raised work
10,019,995→10,077,997 units (+0.58%). The cost change is concentrated
in seed 2002/index 14. Its bottomer switched from bottoming Burgeoning
to bottoming Ulamog; both played lines win T5. Locking each bottom and
replaying both arms produced identical win turns and digests under the
rule on and off, so the cost reversal is in the bottomer's candidate
forecasts. A decision-root-active-Sun guard did not restore the bottom
choice in the focused gate game (baseline 278,673 units, root-guard
trial 343,846). Bottoming rollouts have their own later active-Sun
decision roots; the guard does not prevent their forecasts from
changing. The trial code and flag were removed. Raw screens:
`heavy_reprofile/rev_two_lotus_drops_broad_{refs12,trial30}.*`,
`heavy_reprofile/rev_two_lotus_i14_locked_{base,trial}.*`, and
`heavy_reprofile/rev_two_lotus_i14_rootguard.*`.

The clean final Release build after removing those trial rules reproduces
the adopted held-Sun focused results: seed 2002/index 29 wins T6 at
205,712 units; index 43 retains its T3 win at 43,941 units. The rebuilt
default again matches all 12 saved first-winning-turn references.
`git diff --check` reports no whitespace errors. Raw verification:
`heavy_reprofile/clean_default_{build,focus2,refs12}.*`.
