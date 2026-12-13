# Buyback deck analysis

## Intake (2026-12-12)

Source: the user's new `decks/Buyback/Buyback.cod` in the root checkout, copied
unchanged into the persistent `buyback-analysis` worktree at shared-branch
commit `1261c7c08`. The root copy remains the user's source file.

The 60-card list has Simic Growth Chamber, Island, Breeding Pool,
Exploration, Capsize, Sprout Swarm, Spell Burst, Memory Crystal, Semblance
Anvil, Whispers of the Muse, Brainstorm, Forest, Birds of Paradise,
Windswept Heath, Polluted Delta, and Utopia Sprawl. There is no sideboard.

Stage 1 coverage (`logs/buyback-coverage-initial.json`) reported six missing
cards: Capsize, Sprout Swarm, Spell Burst, Memory Crystal, Semblance Anvil,
and Whispers of the Muse. Stage 2 now covers all 16 distinct deck cards.
Battlefield hold policy for both fetchlands is a separate Stage 4 review.
Analyzer/profile work and Stage 5 verification remain pending.

## Stage 2 implementation and checks

Live Scryfall research established: Capsize `{1}{U}{U}` with buyback `{3}`
returns any target permanent; Sprout Swarm `{1}{G}` has convoke, buyback `{3}`,
and makes a green 1/1 Saproling; Spell Burst `{X}{U}` has buyback `{3}` and
counters a spell only when X equals its mana value; Memory Crystal `{3}`
reduces buyback costs by `{2}` for all players; Semblance Anvil `{3}` may
imprint a nonland card from hand and discounts spells sharing any card type by
`{2}`; Whispers of the Muse `{U}` draws one with buyback `{5}`.

The six entries and their parameters are added to `cards.json`. Source edits
cover optional generic buyback and its return destination, Crystal's
reduction, noncreature convoke variants for Sprout, Capsize any-permanent
targeting, and Anvil's linked imprint and discount. The Spell Burst rider now
selects X equal to its target spell's mana value, offers a buyback choice,
prices both in the shared spell bill, counters the target, and returns the
physical Spell Burst card when buyback is paid. Its target is an own spell
because the passive opponent never casts. Spell Burst cannot be cast alone
without a spell on the stack. The goldfish engine has no opponent-turn
priority window, so its ordinary defensive counterspell use is outside the
timing model; this has no expected effect against the passive opponent.
Viewer reachability needs verification in Stage 5.

The autonomous Buyback provider is selected by Memory Crystal's buyback
reduction or Semblance Anvil's imprint parameter, ahead of the generic
fetchland signature. Generic buyback is unrestricted. Its only deck-specific
cut stops offering paid Sprout Swarm after the creatures already on board have
guaranteed unblocked lethal damage on the next attack against the passive
opponent; human play still offers the paid cast. The hand-entry breakpoint
notices a bought-back physical card even when its ID was in hand at cast start,
so a returned Sprout can be recast in the same turn.

Viewer choices: Capsize targets every targetable permanent on either side;
Sprout offers ordinary/buyback and convoke count variants, then asks for each
physical creature tapped, including available mana dorks; Anvil asks which
nonland card to imprint or allows decline and displays the linked exiled card;
Spell Burst exposes the self-counter rider and optional buyback where the
main-phase stack model can reach it. Crystal has no activated choice. The
viewer decision registry records these paths. The live protocol still needs
Stage 5 verification.

The first linked Release build passed. A control scenario on an unrelated deck
then exposed a mixed-object crash: TurnSolver had started compiling before the
DecisionProvider virtual-hook edit while its object timestamp came afterward.
A clean four-job rebuild passed, the unrelated control scenario passed, and a
second incremental build passed after the Convoke fixes. Sprout's convoke uses
the cast-time payment helper so two casts cannot claim the same tapped body;
human play chooses each physical body, and failed payment untaps its attempted
convoke bodies. The count menu omits taps that would pay no mana. The viewer's
fallback line validator returns Unsupported when it has no enumerated Convoke
plan, because it cannot reconstruct the physical tap set; matched Convoke
plans get a normal accept or choose verdict. Capsize records its target's card
number for resolution and sends a paid-buyback spell to the graveyard if that
target becomes illegal.

Nine targeted scenarios in `test/scenarios/buyback_*.json` pass on the rebuilt
Release binary. With Memory Crystal, three Forests and two Islands, a bought
Sprout in main one returns to hand and the same card is cast again in main two;
the two-token attack wins on turn five. A two-Sprout line with two initial
tokens offers exactly one payable plan, never a second use of either tapped
token. A single green token can pay Sprout's green pip with only an Island
available. The viewer asks for an exact Convoke body and honors a choice of
Birds of Paradise over an interchangeable token. With two Crystals and three
tokens, a zero-mana bought Sprout can recur, create the fifth token, and stop
after the next attack is lethal. Anvil can imprint a chosen Memory Crystal;
the other Crystal is then cast from the one remaining mana. Declining imprint
leaves both Crystals in hand and the second cast unavailable. Capsize bounces
an opponent land, and Spell Burst counters a Sprout on our own stack so Sprout
does not create a token. These exercise the available main-phase Spell Burst
path; opponent-turn priority remains outside the Goldfish timing model.

Static JSON, Python syntax, coverage-only (16/16 full), viewer decision audit
(`--no-sweep`), and `git diff --check` pass. A full dynamic viewer sweep and
multi-depth search convergence remain for Stage 5.

The mandatory live card-cost audit matched all 823 checked cards (exit 0).
The six new field snapshots were fetched; the full offline field audit checked
1,039 cards with zero hard mismatches and zero unfetched entries (exit 0).
The field audit's structural `convoke` keyword mapping is in shared-branch
commit `2e85cfe4e`, because Sprout models convoke through its card parameter.

Normal work uses six threads. A shared-branch push-lease landing may use
twelve. Donate landed as `8513f5506`; its full cast-order review and
main-two-only tuning remain deferred until this deck analysis is complete.

## Stage 4 search cost and policy review (in progress)

The first card-score pass was stopped after depth-five games took 33–79 seconds.
An exact slow replay, seed 4009/game 5 at depth 5 and 20 ms per decision,
lost after 102.66 seconds and 1,117,439 search units. Its early Brainstorm
put-back fan, Capsize target menu, and five-color Utopia Sprawl choice were
large candidate groups. Three separate Buyback provider switches
support measured comparisons: `MTG_BUYBACK_BRAINSTORM_SINGLE`,
`MTG_BUYBACK_CAPSIZE_PRUNE`, and `MTG_BUYBACK_SPRAWL_COLORS`. Brainstorm single
remains default off; Capsize and Sprawl are default on with `=0` restore paths.
The Capsize switch
omits autonomous casts against a passive opponent except when an owned
Semblance Anvil might be bounced for reimprint; human and unpruned play keep
the full menu. The Sprawl switch offers only blue and green mana choices in
autonomous search, the two colors this 60-card list spends; the human viewer
still offers all five colors. Targeted scenarios cover the Capsize exception,
its no-Anvil prune, and the Sprawl search menu. A live viewer protocol check
showed the full five-color Sprawl prompt with the switch enabled.

The first Brainstorm single-choice version used the generic cleanup discard
ranking. A T4 fixture with two Crystals, three Saprolings, and Brainstorm
drawing Sprout Swarm plus two Forests proved it unsafe: full search kept
Sprout, made two paid casts, and won T5; the generic choice put Sprout back
and missed the win. A revised default-off ranking protects a live Sprout,
needed reducers, and one spare instant for Anvil imprint. It passes that
fixture, and on seed 4009 with the other two switches enabled it retained the
loss outcome while reducing wall time from 46.94 to 25.46 seconds.

Held-out games still disagree in both directions. At depth 3/20 ms/max T8,
with Capsize and Sprawl switches enabled, seed 7102 wins T7 with full
Brainstorm put-back search (9.24 seconds) and T8 with the revised single
choice (16.61 seconds). Full search on T1 played Island and Brainstorm,
drew a second Memory Crystal, Spell Burst, and Polluted Delta, then returned
Exploration deep and the Crystal on top for a known T2 draw. The single-choice
run chose Heath and Birds on T1, delayed Brainstorm to T3, and won one turn
later. This is a known-information planning loss. Seed 7105 went the other
way: full Brainstorm search lost by T8 (79.21 seconds), while revised single
won T8 (46.30 seconds). **Keep the Brainstorm switch off by default.** A
second small candidate for a valuable next draw or a conditional full fan
needs its own A/B and per-game quality check before adoption.

A separate six-thread, six-game cohort at depth 3/20 ms/max T8 (seed 7300)
held Brainstorm single off and paired the Capsize/Sprawl switches. Both off
took 85.71 seconds, average 8.6667 turns; both on took 68.67 seconds,
average 8.5000 turns. Games 0, 1, and 4 stayed losses; games 3 and 5 stayed
T8 wins; game 2 improved from a loss to a T8 win. This small cohort showed no
quality regression and about 20% lower wall time, but it is not a pooled cost
gate. Per-game logs are in `/tmp/buyback7300_base` and
`/tmp/buyback7300_variant` in this workspace.

A second six-thread cohort at the same depth/budget/max-turn settings paired
12 games from seed 7400. The both-off arm timed out at 300 seconds with
11/12 games logged; the both-on arm completed 12/12 in 218.53 seconds. All
11 completed pairs had identical outcomes (one T8 win, ten losses). The
remaining variant game won T8 after 218.29 seconds, while its baseline pair
did not finish before the cap. This supports adopting Capsize and Sprawl as
default-on dominance rules, with separate `=0` hatches. The timeout is a
hard cost blocker: the fixed 1,000-game Stage 4 analyzer is not yet viable.
The cohort logs are in `/tmp/buyback7400_base` and
`/tmp/buyback7400_variant`.

A default-off Brainstorm plan experiment grouped put-backs by visible
next-draw role (Crystal, Sprout, Anvil, land, mana setup, draw, or junk) and
scored the deep tuck separately from the top card. Its scores passed the T5
Sprout fixture but missed seed 7102's full-search T7 win, finishing T8. All
plan variants chose Heath into Birds on T1 instead of full search's Island
into Brainstorm. Keeping every Crystal-on-top pair recovered T7 with the exact
full-search T1 pair (Crystal on top, Exploration deep). The T3 Sprawl and T4
Sprout draws then followed a T2 fetch shuffle, so that witness was sensitive
to a search-visible shuffle outcome. A revised score improved seed 7105 from a
loss to T8, but took 85.37 seconds versus 47.73 seconds for full search.

To separate the shuffle artifact, seed 7102 was replayed with different
`MTG_SHUFFLE_SALT` and `MTG_SHUFFLE_SALT_SEARCH` values. With salts 1/1001,
full put-back search won T8 in 29.23 seconds while the role plan lost by T8 in
13.81 seconds. Full search cast Exploration and developed Growth Chamber on
T2; the plan instead cast Brainstorm and delayed both, a real search-budget
quality regression. With salts 2/1002 both won T7 (10.45 and 11.08 seconds).
The role-plan experiment was rejected and removed. Full Brainstorm put-back
search remains the default; the separate single-choice flag also remains off.
The budgeted depth-five branch fan and a stable PGO build are the next cost
investigations. A winless-turn certificate cannot improve the fixed Stage 4
analysis because the budgeted search does not call that proof.

On the adopted Capsize/Sprawl settings, a focused seed 4009/game 5
depth-five/budget-20 trace found the T2 root at 451,292 charged units and
16.83 seconds instrumented wall, essentially the 25× ceiling on its 18,000
unit decision budget. That decision opened 1,453 put-back fans. Across T2,
2,824 base Brainstorm plans made 71,765 ordered-pair variants; T3 made
557,037 variants from 11,072 bases. Thus the fan remains the largest known
budgeted-search cost. The existing generic `MTG_PUTBACK_PRICE=1` with two
extra units per later variant was tested on the same seed. Against the prior
safe-cut census it moved total charged work from 582,759 to 911,245 units and
instrumented wall from 24.15 to 32.14 seconds, with the same loss. Although
the T2 root walk shrank (503,861 to 422,594 visits), later search expanded.
The price lever was rejected for Buyback; it remains off by default.

A fresh PGO+LTO build trained on 12 Buyback and 12 Hinata games completed on
the committed source tree (`a7848c611389b53b49ce29a8af3428371fbdcf6d`).
Both `build/PGO/mtg` and `build/PGO/mtg-analyze` were installed with the
matching `SRC_TREE` stamp. A paired six-worker, depth-5 sample on that same
binary used disjoint seeds 7600–7611, Buyback budget 20 ms, and Hinata budget
30 ms. Hinata finished 12/12 with 78,237 summed per-game elapsed ms
(6,520 ms/game). Buyback
finished 11/12 before the five-minute cohort cap; those eleven consumed
387,540 summed per-game elapsed ms (35,231 ms/completed game), including seed 7611 at 108,168
ms and 611,877 work units. Even if the missing game cost zero, the 12-game
Buyback average would be at least 32,295 ms, 4.95 times Hinata and above the
3-times cost ceiling of 19,559 ms/game. Seed 7609 was still running when the
cohort stopped, so this is a lower bound, not a full pooled gate. The fixed
1,000-game Stage 4 analyzer remains deferred until a measured cost reduction.

The depth-5 seed 7611 census completed with the same loss after 245 seconds of
instrumented wall time. The T1 and T2 full-search roots spent 23.9 and 49.3
seconds respectively while charging only 84,113 and 119,677 work units; their
enumerators entered 26.0 and 59.8 million subcases. Across the game,
Brainstorm put-backs expanded 1,124 base plans into 66,770 variants and were
attributed 74.3 seconds (30.3% of instrumented wall). Capsize still appeared
in 35,491 candidate plans because the existing cast gate permits it whenever
we own Semblance Anvil, after which all permanent targets were enumerated.

A separate, default-off `MTG_BUYBACK_CAPSIZE_TARGETS=1` experiment restricts
autonomous Capsize targets to our Semblance Anvil in those states. Human and
`MTG_UNPRUNED` keep all legal targets. The targeted own-Anvil line and human
opponent-Forest line both passed. On the same Release binary, depth-5 seed
7611 remained a loss and changed from 210.1 seconds / 611,877 units to 174.3
seconds / 907,575 units. Known depth-3 seed 7102 remained a T7 win, and seed
7105 remained a loss with identical work units. The modest and variable cost
effect does not close the cost gate, so the target hook stays default off.

The seed 7611 T2 census also reported 38,015,483 site-1 duplicate-source
rejections, but its initial clause table omitted counter riders. A short
scenario staging that T2 hand attributed every one of 541,228 and 488,868
rejections in two root rows to the `kDupRemand` rule; all other twelve
duplicate-source clauses were zero. This isolates the Spell Burst self-counter
rider's cross-group product. A separate default-off
`MTG_BUYBACK_SELF_COUNTER_PRUNE=1` experiment omits Spell Burst from the
autonomous counter-rider family before target expansion. Human and unpruned
play retain the full legal rider. This is a deck-specific Goldfish dominance
candidate: the passive opponent casts no spells, and none of Buyback's cards
benefits from countering one of our own spells. The exact T2 hand reduced
odometer positions 759,545 to 59,149 in one root and 682,930 to 51,074 in
another, removing all 1,030,096 Remand-clause rejections while preserving
charged units and scored candidates. Seed 7611 through T2 similarly reduced
19,376,644 Remand-clause rejections to zero and odometer positions 26.78 to
2.17 million; instrumented decision wall fell 5.94 to 2.68 seconds. A
sequential full-game depth-5 seed 7611 remained the same loss/digest and
improved 82.22 to 69.43 seconds, although charged units rose 611,877 to
735,692. Known depth-3 seed 7105 improved from a loss to T8. Seed 7102,
however, regressed from T7 to T8: the first replay divergence was T4 main 1,
where the full search cast two paid Sprouts but the rider-pruned search cast
Memory Crystal. The T7 line never uses Spell Burst, so it remains legal; the
change is budget/order sensitivity. The rider prune stays default off.

The existing `MTG_FOLD_SEARCH_ODO=1` exact-copy lever with
`MTG_FOLD_VERIFY=1` did not shrink the staged T2 search: 1,442,739
odometer positions, 9,034 units and 4,325 scored candidates in both arms.
Its strict source-equivalence rule cannot fold Anvil imprint choices or
Sprout buyback/convoke variants, despite the larger theoretical copy-fold
projection in the branch-shape report. No full-game A/B was warranted. A
separate default-off `MTG_REMAND_RADIX_SKIP=1` experiment now hoists only the
existing `kDupRemand` illegal pair rule into the odometer. On one Release
binary, the staged T2 state kept 4,325 scored candidates and 9,034 units in
all arms: normal DFS took 321 ms, ordinary carry 337 ms, and carry with the
Remand skip 279 ms. The skip removed 1,030,268 leaf Remand rejections. Seed
7611 through T2 also kept the same digest (`98d3ab4c3327368e`), 34,511 scored
candidates, and 89,978 units; normal DFS took 5.70 seconds and carry with the
skip 4.70 seconds, removing 19,376,644 leaf Remand rejections. These are
local cost checks. A corrected build that mirrors each walker's selected-card
order preserved the T2 digest and scored count; its T2 time improved 5.43 to
4.28 seconds. Known seed 7102 kept its T7 win and digest, but scored candidates
shifted 33,339 to 33,599; seed 7105 improved from a loss to T8 with candidates
565,970 to 565,571. Skipping illegal subsets changes finite-budget work
accounting, so this is not byte-identical search. The full seed 7611 kept its
loss and digest but slowed 91.90 to 104.95 seconds, with charged units rising
611,877 to 734,427. **Keep this exact-admission skip off by default**; the
local rejection saving did not improve the hard full game.

A staged seed-7102 T1 Brainstorm resolution with the exact opening hand after
playing Island and the exact three draws (Spell Burst, Polluted Delta, second
Memory Crystal) showed why the single-putback rule misses the T7 setup. At one
land, its per-card rank zero puts back **both Memory Crystals**. The full-search
T7 line instead puts Exploration deep and the second Crystal on top, drawing
that Crystal on T2. Protecting one Crystal at one land in the single rule moved
rank zero to Sprout on top / Crystal deep; it did not recover the line, so that
threshold change was reverted. The single rule remains default off.

A separate default-off `MTG_BUYBACK_BRAINSTORM_TWO_PLANS=1` experiment uses the
existing scored cantrip plan hooks. It admits one best present-state discard
pair and one pair that places a Memory Crystal on top for the next draw, with
a different card beneath. The scorer protects one Sprout at one land, one
Crystal when uncast, and Anvil imprint fodder when relevant; against the
passive opponent it sheds Spell Burst or Capsize first. It does not choose
Exploration specifically for seed 7102's future fetch-shuffle result. In the
staged post-Brainstorm hand, its two admitted choices are Crystal top / Spell
Burst deep and the reverse order. A direct probe verified that the fast
`PutBackPickAt` resolver and materialized `PutBackCandidates` agree on both
ranks even with duplicate physical Crystals. The targeted
`buyback_brainstorm_crystal_next_draw.json` and T5 Sprout fixtures pass; the
Sprout line wins on T5.

At depth 3/budget 20, seed 7102 still wins T8 versus full search's T7 under
the original shuffle, while seed 7105 improves from a loss to T8. With
search/execution shuffle salts decoupled, seed 7102 matches full search on
both checked pairs: salt 1/1001 wins T8 and salt 2/1002 wins T7. The unsalted
T7 line's exact deep card was selected before a fetch shuffle and is not a
robust reason to force Exploration into the two-plan representative. A
same-binary depth-5/budget-20 seed 7611 stayed a loss in both arms: full
put-back search took 73.17 seconds / 611,877 units, while two plans took
39.90 seconds / 512,604 units, a 45.5% wall reduction. On that same Release
binary, Hinata depth-5/budget-30 seed 7611 took 4.38 seconds, so this one
Buyback loss is still 9.1 times the control; a one-seed ratio is not the
pooled cost gate. The switch remains default off pending wider quality and
cost checks. A full seed-7611 branch census with two plans took 68.46 seconds
instrumented and charged 467,846 units. Brainstorm fell to 986 branching
appearances; the remaining overlapping action mass was Sprout 52,789, Sprawl
40,207, Anvil 32,948, Capsize 28,045, Crystal 25,698, and Whispers 18,688.
The hottest T6 and T7 main-1 roots took 20.68 and 16.37 seconds and rejected
40.1 million and 33.7 million Spell Burst `kDupRemand` combinations. The T4
and T5 roots rejected another 30.1 million and 21.4 million. The existing
default-off self-counter prune is the next isolated cost/quality experiment;
these counts do not justify adopting it without paired outcomes.

On the same Release binary, combining the two-plan Brainstorm experiment with
the default-off Spell Burst self-counter prune reduced the hard seed 7611 to
25.87 seconds / 316,185 units, still a loss. The matched Hinata seed 7611 took
4.38 seconds at its depth-5/budget-30 setting, making this one Buyback game
5.91 times the control. Seed 7102 remained a T8 win at the original shuffle;
with decoupled salt 1/1001 it remained T8 and with salt 2/1002 it retained the
T7 win. Seed 7105 remained a T8 win, but its cost increased from 18.83 seconds
/ 468,806 units with two plans alone to 27.29 seconds / 689,471 units with
the self-counter cut. Adding the separate Capsize-target restriction to all
three flags made seed 7611 slower again at 29.06 seconds / 456,260 units,
still a loss. Seeds 7102 and 7105 remained T8. With the Capsize-target flag enabled,
the human scenario still offered Capsize targeting the opponent's Forest.
All three experiments remain default off. These paired checks do not establish
the fixed Stage-4 cost gate or wider outcome parity.

A budgeted depth-5 seed-7611 run with `MTG_LASTPLY_NOWIN_CENSUS=1` printed no
eligible last-ply nodes. `WinlessCertificateActive` is limited to label and
unbounded search, so a Buyback winless-turn certificate has no measured cost
benefit for this representative Stage-4 game. A separate default-off
`MTG_BUYBACK_M2_NO_REACH=1` experiment uses the existing
`PostCombatCannotKillOptIn` hook: every card in this 60-card pool can make the
opponent lose only through combat, and Sprout tokens created after combat lack
haste. The hook skips second-main search only at a kill-only horizon or FSL
cutoff; it preserves ordinary main-2 development and human/unpruned choices.
The T5 Sprout recast fixture still wins under this switch. On the hard
depth-5/budget-20 seed 7611, an instrumented run with the switch on kept the
same loss digest and 316,185 units, but reported zero kill-only turns and no
FSL-edge skip. It therefore saved no work in that representative game and
remains default off. The same-binary baseline measured 75.80 seconds versus
77.24 seconds with rollout instrumentation, which is not a clean timing pair.

A live Stage 5h viewer audit on the committed, default-on Capsize/Sprawl
binary used six games from seed 9001 through turn 8. It supplied a nonexistent
temporary profile path, so the engine used its defaults while Stage 4 is
pending. All seven expected decision types surfaced, with no oracle-text gap
or driver failure (exit 0). The profile-backed sweep remains due after Stage 4.

The provider audit skipped Buyback because Stage 4 has not yet written a
profile. A separate one-game depth-1/budget-10 manifest with a nonexistent
temporary profile printed `provider=Buyback` and exited 0, confirming routing.
The repository-wide `provider_audit.py --check` still exits 1 on existing,
unrelated Landfall and Selesnya Lifegain flags.

The paid-Sprout saturation rule was corrected to preserve every legal option
under `MTG_UNPRUNED`, as it already did in human play. The targeted
`buyback_sprout_unpruned_paid.json` menu fixture stages an already-lethal
next-attack board with Memory Crystal. The pre-fix Release binary offered zero
paid-buyback Sprout rows and failed; the corrected profile-use binary offered
three and passed. An autonomous win trace is not a suitable assertion for
this case because the search need not choose an extra legal cast.

Fetch policy was reviewed separately. Autonomous Windswept Heath and
Polluted Delta currently crack on play. Human and unpruned play can hold
them. Heath might profit from staying on the battlefield to shuffle away
Brainstorm put-backs, but that needs a measured case. Delta is legacy
immediate outside Mill, so a provider `ConsiderFetchHold` override alone
cannot enable its autonomous hold. Both remain pending evidence.

### 2026-12-12 policy handoff

The next default-off Buyback policies implement the user's current priorities:
fetch Breeding Pool when legal and life is above 3 (fall back to ordinary
targets if Pool is absent); usually name blue with Utopia Sprawl, switching to
green when at least two blue sources and fewer than two green sources exist;
offer an inert instant for Semblance Anvil before draw spells or an extra
Sprout, while preserving the last Sprout; and share a present-state discard
order across Brainstorm, cleanup, and Anvil. The discard order protects the
needed Sprout and reducer route, about two lands plus one usable accelerator
in an empty tight opener, and one draw spell; extra mana drops in priority
once about four mana is available. Humans and `MTG_UNPRUNED` keep full legal
menus. Separate switches are `MTG_BUYBACK_POOL_FETCH`,
`MTG_BUYBACK_SPRAWL_BLUE_RULE`, `MTG_BUYBACK_ANVIL_FODDER`,
`MTG_BUYBACK_DISCARD_ORDER`, and `MTG_BUYBACK_DISCARD_SINGLE` (all default
off). Existing `MTG_BUYBACK_BRAINSTORM_TWO_PLANS` and
`MTG_BUYBACK_SELF_COUNTER_PRUNE` also remain default off.

The current Release build completed with exit 0, and all 26
`test/scenarios/buyback_*.json` fixtures passed. These include the same-turn
paid Sprout recast, Convoke payment and body choice, human Anvil imprint and
decline, Pool and no-Pool fetches including low life, Sprawl choices, the T5
Brainstorm/Sprout win, early and late discard ranking, and unpruned paid
Sprout. A staged no-green Brainstorm probe put back the unusable Sprawl and
Birds. `git diff --check` passed. The dynamic viewer audit from the earlier
stable binary passed all seven expected decision types in six games; a new
profile-backed audit remains due after Stage 4.

Same-binary Release depth-3/budget-20 seed 7102 control won T7 in 8.699 s /
95,885 units. The full joint switch bundle above plus two-plan Brainstorm
and self-counter pruning won T8 in 16.700 s / 139,596 units. Isolated
Pool-first was the cause of that original-seed slowdown (T8, 35.235 s /
279,051 units); Sprawl-blue alone, Anvil-fodder alone, and discard-order
alone all retained the T7 win and took 7.776 s / 87,150 units, 7.894 s /
89,478 units, and 8.297 s / 97,040 units respectively. The control and
Pool-first win traces both *actually fetched Breeding Pool on T2*; their
first divergence was a T1 Brainstorm putback chosen by finite-budget search.
With search/execution shuffle salts decoupled, control and Pool-first were
identical in both checked pairs: 1/1001 won T8 with the same digest and
2/1002 won T7 with the same digest. Thus the original T7 discrepancy does
not establish that Pool is a bad fetch target.

At seed 7105 depth 3/budget 20, control lost by T8 in 76.647 s / 1,170,464
units, while the joint bundle won T8 in 20.333 s / 300,794 units. At hard
seed 7611 depth 5/budget 20, both arms lost by T8; control took 112.526 s /
611,877 units and joint took 37.396 s / 326,703 units. Same Release binary
Hinata depth 5/budget 30 seed 7611 took 6.057 s, so this one Buyback tail
remains 6.17 times Hinata. This is not a pooled cost gate.

A disjoint three-game depth-3/budget-20 cohort at seeds 7800–7802 took
167.139 s / 3,442,001 units in control and 127.756 s / 2,602,620 units
with the joint bundle. Control lost games 0 and 1 and won game 2 on T8;
joint lost all three. The T8 loss is a quality blocker for the joint bundle.
On a single-game seed-7802 replay, **two-plan Brainstorm alone** lost by T8
in 73.505 s / 1,344,974 units; self-counter pruning alone retained T8 in
78.738 s / 2,204,525 units; the new policy flags without either older cut
retained T8 in 58.505 s / 1,346,434 units. Therefore the two-plan rule,
not the new policy rules or self-counter cut, causes this held-out miss.
Keep two-plan Brainstorm off. The exact first Brainstorm divergence and
decoupled-salt classification for seed 7802 are still pending.

Stage 4's fixed 1,000-game analyzer/profile, formal same-run cost gate,
profile-backed viewer audit, broader quality verification, and landing remain
open. The fixed cost gate previously failed at a 4.95-times-Hinata lower
bound, and no present candidate has established the required pooled 3-times
cost ceiling. The next investigation should measure the surviving branch
families with the new policy flags and two-plan Brainstorm disabled, then
seek a quality-preserving reduction; Sprout phase pruning is not assumed safe
because main-1 can convoke with creatures that will tap to attack.

### Pooled 300-game policy A/B and the true cost gap (2026-12-12, Claude)

The seven default-off Buyback switches (self-counter prune, the five policy
switches, two-plan Brainstorm) now also have `HeuristicArm` slots, so a
manifest `"flags"` block selects them per job and every arm shares one pooled
queue. One six-worker Release batch (`build/scratch/buyback/ab1/`, binary
snapshot `mtg.bin`) paired 30 games per arm at d5 b20 (seeds 8200+g, game
index g) and 30 at d3 b20 (8300+g), max turn 8, with 30 Hinata games per depth
on the same seeds (Hinata profile attached, b30). Arms: control; `sc` =
`MTG_BUYBACK_SELF_COUNTER_PRUNE`; `p5` = the five policy switches; `p5sc` =
both.

| Cell | Arm | Avg turn | Net turns vs control | CPU/game | × Hinata | Max game |
|---|---|---:|---:|---:|---:|---:|
| d5 b20 | control | 8.500 | — | 95.4 s | 32.2× | 956 s |
| d5 b20 | sc | 8.533 | +1 (g7 8→9) | 86.7 s | 29.3× | 925 s |
| d5 b20 | p5 | 8.533 | +1 (g23 8→9) | 80.7 s | 27.2× | 664 s |
| d5 b20 | p5sc | 8.567 | +2 (g7, g23) | 72.0 s | 24.3× | 590 s |
| d3 b20 | control | 8.700 | — | 51.9 s | 13.2× | 201 s |
| d3 b20 | sc | 8.700 | 0 (29/30 same digest) | 42.7 s | 10.8× | 198 s |
| d3 b20 | p5 | 8.733 | +1 (1 better, 2 worse) | 46.6 s | 11.8× | 168 s |
| d3 b20 | p5sc | 8.700 | 0 (2 better, 2 worse) | 37.9 s | 9.6× | 154 s |

Hinata cost 2,961 / 3,941 CPU ms per game at d5 / d3 in this run. The gap is
therefore far larger than the earlier 4.95–6.17× single-tail estimates (those
divided by an unprofiled Hinata). The switches save 10–25% and do not approach
the 3× gate. The cost is heavy-tailed: control d5 median ≈ 30 s, five games
over 200 s, game 23 at 956 s / 16.4M units.

A traced median game (d5 g11, seed 8211, 31.1 s, `MTG_IDPROJ_TRACE`) shows the
structure. It mulliganed to six, and the pre-keep-table bottom decision played
out all six distinct bottoms as full games: **26.7 s of the 31.1 s**
(`[bottom-cost]`). The real game cost ≈116K units. Each game turn is one
top-level decision that completes only a **depth-1 pass**, using 10–36K units
against the 18K-unit decision budget; no deeper pass starts, so d3 and d5 play
almost the same search. The T3 pass had 33 root candidates whose summary plan
strings repeat heavily (eight `Whispers, Sprawl`, eight `Sprawl`, five
`Sprout`, four `<pass>`), differing in land drop, buyback, convoke and colour
details. Per the user's 2026-12-05 ruling, trial-only shortcuts do not count
toward the gate; the route is cheaper play search (fewer root candidates,
cheaper rollouts), which shrinks the bottom trials proportionally.

## PERF, part 1 (Claude perf agent, 2026-12-12/13)

Scratch: `build/scratch/buyback/` (`tr2/` traces, `t4/` self-counter recovery, `ab2/` round-1 A/B; tools
`cand.py` per-candidate decomposition, `agg.py` axis aggregate, `mkab.py` pooled manifest, `ana.py` A/B table).
Six threads throughout. Wall is shared-box CPU time; units are the deterministic measure.

### Decomposition (traces of d5 g3 / g11 / g29 and d3 g13 of the ab1 control, `MTG_IDPROJ_TRACE` +
`MTG_P17_LEDGER`)

The `[idproj]` line now also prints the land drop (`ltp=`) and every action's searched axes (`acts=`: buyback
pin, X / colour pin, convoke split, Aura host, fetch target, remand rider). Print-only; the four traced games
reproduce the ab1 digests and units exactly.

* **Where the units go (all four games, 11.07M units):** `rollout_step` 32%, `greedy_fallback` (the playout's
  per-turn greedy solve) 31%, `la_cand` (nested per-turn candidates inside rollouts) 28%, `la_bp_wave` 3%,
  `enum_charge` 2.5%, everything in the search window itself (`fs_pre`, `fs_main2`, `fs_bp_node`) under 3%.
  A pass-root candidate costs 1 unit when the post-apply dedup or a fold answers it, otherwise ~0.3-11K: one
  rollout from the root turn to turn 8, whose every turn runs a depth-1 nested solve (`la_cand`) and plays each
  nested candidate out greedily (`rollout_step` + `greedy_fallback`, about one of each per playout turn).
  Buyback's games run to turn 8, so its rollouts are long; that, not wider menus, is the per-candidate cost.
* **The bottom trials are 73% of the CPU** (`[bottom-cost]` 821 s of 1,124 s; three of the four games
  mulliganed, 22 trial games). The trials are full games at play settings, so every play saving shrinks them by
  the same factor (USER 2026-12-05: no trial-only levers).
* **Which root axis carries the units** (`agg.py`, 14.5K pass-root candidates, 8.98M units under them; the
  classes overlap): **Brainstorm put-back variants (rank >= 1) 53.2%** (7,632 candidates), Brainstorm bases a
  further 10.5%, paid buyback 8.3% (835), convoke split 2.0% (1,138), Spell Burst rider 0.0% (138 candidates,
  1,592 units; its cost is enumeration wall, not units), plans with no land drop 64% (mostly turns with no land
  in hand; the hold class is not separable from the trace).
* **g11 T3 (real game, 33 candidates, 36.9K units):** the repeated `PlanDesc` strings are three land drops
  (Forest / Simic Growth Chamber / none) x two Sprawl colours (blue `x=2`, green `x=5`) x the spell subset.
  Every green-Sprawl twin of an already-scored blue one cost 1 unit (answered without a rollout), as did the
  pure re-orders; the 4 `<pass>` rows are land-drop choices (Chamber twice, differing in a plan field the trace
  does not name). No identity or dominance fold is left among them: the land drop is a real choice (a land held in
  hand is Brainstorm put-back fodder), Sprawl's colour is a real choice, and the costly rows are distinct
  states.
* **d3 g13 T2 (real game, 450,492 units, cut at the 25x ceiling):** six bases (three land drops x two Sprawl
  colours) with Brainstorm, then base 0's put-back fan, pb = 1..73 (a 9-class hand), each 0.7-9K units; ranks
  44-73 were the clamped duplicates the existing put-back fold answers for 1 unit. The ceiling cut the pass
  before the other bases' fans. **T3 (394,108 units, cut):** five Brainstorm bases (two fetchlands or no land x
  Crystal / Sprout) x ~109 put-back ranks each: 568 put-back rollouts held ~370K of the 394K units.
* **d5 g3 T2 (bottom trial, 182 candidates, cut at 450K):** 140 of the 182 are put-back variants of three
  Brainstorm bases; the ceiling tripped at i = 91, the rest cost 1 unit each.

Identity / dominance check per axis: put-back pairs are already folded by card class (`PutBackCandidates`) and
clamped ranks by `MTG_PUTBACK_FOLD`; two orders of one pair reach different futures (the next two draws), so
nothing there is an identity. Sprawl colour: real. Land drop vs hold: real. Fetch Heath vs Delta: different
cards left in hand. Convoke split: tapping one more summoning-sick body instead of a land is dominant only when
the land it frees can pay what the body could (a green pip); with Islands it is not, and the engine payer is a
heuristic, so it is not a provable fold, and it is 2% of the units. Paid buyback: real. **The one sound
dominance fold available is the Spell Burst self-counter rider** (below).

### Spell Burst self-counter rider: DEFAULT ON (sound dominance fold)

`MTG_BUYBACK_SELF_COUNTER_PRUNE` (commit `82bfb73bb`; `=0` restores the full autonomous rider; human play and
`MTG_UNPRUNED` always keep it). Soundness: against the passive Goldfish opponent the rider's only legal target is
our own spell, and none of the pool's 16 cards has a cast trigger, a graveyard payoff, or any use for its own
spell leaving the stack. "Cast X, counter it with Spell Burst" ends with X in the graveyard and X's bill plus
Burst's `{X}{U}` (plus buyback) spent; the sibling that casts neither keeps X and Burst in hand and every source
untapped, a superset of resources (cleanup can still discard X over seven cards). The rider's cost was wall,
not units: tens of millions of `kDupRemand` odometer rejections per game (Codex's census above).

Evidence. ab1 (seeds 8200/8300, 30 paired games per cell): d3 net 0, 29/30 digest-identical, CPU -18%; d5 net
+1 from g7 alone (8 -> 9), CPU -9%. The g7 recovery check (`t4/`, ab1 snapshot):

| seed 8207 gi 7, d5 | b20 | b100 | b200 |
|---|---|---|---|
| rider kept (control) | T8, 151K units, 8.7 s | T8, 594K, 82.7 s | T8, 901K, 149.0 s |
| rider pruned | T9, 332K, 12.6 s | **T8**, 721K, 55.4 s | **T8**, 952K, 52.8 s |

The pruned arm recovers T8 at b100 and b200, equal to the control at every budget, so the b20 loss is budget
order, not a lost line. The new binary reproduces ab1 exactly (control g11 `0e737214006702ab` / 790,227 units;
pruned g7 `aace140f4b113ebc` / 332,148; the no-flags default run equals the pruned arm). All 26
`buyback_*` scenarios pass (the human self-counter fixture keeps its rider).

### Root put-back rank wave (`MTG_ROOT_PUTBACK_WAVE`, B1): built, DEFAULT OFF

The design's B1 (`cantrip-search-optimization.md` section 3.4), the search-window twin of the adopted
`MTG_NESTED_EXH_PUTBACK`. In FullSearchLine's pre-combat loop, under a FINITE budget, every candidate that is not
a Brainstorm put-back variant of rank >= W runs first (the wave), then the deferred ranks in list order, each
only while the decision budget is not exhausted (a skipped rank books a truncation, so no memo stores the cut
node). W = `MTG_ROOT_PUTBACK_WAVE_W` (default 2, never below 2: the provider's default pair and the next rank
always branch); `MTG_ROOT_PUTBACK_WAVE6` is a second per-job slot with W = 6. Shape: a budget-staged
admission order, inert at an unlimited budget (no reorder), reaching proportionally more of the tranche as the
budget grows; lossy at a finite budget, so it is judged by the held-out A/B. Human play and `MTG_UNPRUNED` keep
the plain order. With the lever on, all 26 `buyback_*` scenarios still pass; off, it is byte-identical.

### Round 1 pooled A/B (`ab2/`, binary `82bfb73bb`, held-out seeds d5 8400+g / d3 8500+g, game index g)

One six-worker batch, 30 paired games per arm per cell, max turn 8, `ignore_play_profile`, Hinata with its
profile at b30 on the same seeds. Arms set every lever explicitly: `ctl` = self-counter rider kept (the old
default), `sc` = rider pruned (the new default), `scw2` / `scw6` = `sc` + the root put-back wave at W = 2 / 6.
Hinata: 4,963 / 6,665 CPU ms per game at d5 / d3 in this run (the box was more contended than ab1's).

| Cell | Arm | Avg turn | Net vs ctl | Better / worse | CPU/game | x Hinata | Units/game | Max game |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| d5 b20 | ctl | 8.767 | — | — | 107.9 s | 21.7x | 737,772 | 1,411 s |
| d5 b20 | sc | 8.767 | 0 | 0 / 0 | 70.5 s | 14.2x | 687,636 | 420 s |
| d5 b20 | scw2 | 8.767 | 0 | 0 / 0 | 65.7 s | 13.2x | 660,418 | 390 s |
| d5 b20 | scw6 | 8.767 | 0 | 0 / 0 | 73.7 s | 14.8x | 667,895 | 466 s |
| d3 b20 | ctl | 8.667 | — | — | 80.2 s | 12.0x | 784,208 | 380 s |
| d3 b20 | sc | 8.633 | -1 | 1 / 0 (g9 9 -> 8) | 68.5 s | 10.3x | 728,713 | 328 s |
| d3 b20 | scw2 | 8.633 | -1 | 1 / 0 | 62.9 s | 9.4x | 687,701 | 342 s |
| d3 b20 | scw6 | 8.633 | -1 | 1 / 0 | 68.3 s | 10.2x | 696,061 | 324 s |

* **Self-counter prune confirmed:** d5 net 0 (25/30 same digest), d3 net -1 (one game faster, none slower);
  units -7% in both cells, CPU -35% at d5 (control g4 took 1,411 s, pruned 420 s: the rider's odometer
  rejections) and -15% at d3.
* **The root put-back wave is play-neutral here and small:** both widths are digest-identical to `sc` in all 60
  games; W = 2 saves 4.0% (d5) / 5.6% (d3) units and 7-8% CPU against `sc`; W = 6 saves less. Its counters on
  two traced games: 2,429 ranks deferred, 2,409 never admitted. The deferred ranks are mostly the cheap ones:
  the heavy root candidates of these games are not put-back variants (below). It stays DEFAULT OFF; W = 2 is a
  candidate for a wider sample, but at 4-6% it does not move the gate.

### Where the residual cost is: the horizon turn (traces `tr3/`, `tr4/`, `sc` + W = 2)

* **d5 seed 8407 gi 7, real-game T7 (450K units, cut at the ceiling):** one candidate, `Sprout Swarm` with paid
  buyback, cost **195,302 units**; two more paid-Sprout rows 116K and 48K. Its nested lists (`[idproj-hist]`):
  on turn 8 (the max_turns horizon) **19,263 main-2 lists holding 164,932 candidates** under 607 main-1 lists
  (47,164 candidates). The second main of the LAST turn is searched under every main-1 candidate of every
  rollout, and the kill-only identity that would skip it stands down exactly there (`cutoff_turn < max_turns`:
  "the natural horizon exit grades the final state"). `slack0_turns kill-only ARMED: n=0` in this game: with no
  win found the cutoff IS the horizon, so kill-only never arms, and `MTG_BUYBACK_M2_NO_REACH` (which only
  extends kill-only and the FSL edge) changes nothing (same digest and units on this game).
* **d5 seed 8400 gi 0 (4.1M units):** the heaviest root candidate, Brainstorm + Crystal + two Sprawls, cost
  278K units, of which `rollout_step` 116K and `greedy_fallback` 115K: long playouts to the horizon under every
  nested candidate. Three passes were cut at the ceiling (T3 twice in trials, T7 230K).

### Horizon-turn main-2 fold (`MTG_HORIZON_M2_NO_REACH`) and the Buyback vouch: built, DEFAULT ON

Commit `6731d29c6`. New `DecisionProvider::HorizonM2GradeInertOptIn` (default false). On the horizon turn
(`turn >= max_turns`) a rollout's answer is its this-turn kill test and, without a kill, the graded no-win leaf
(`leafeval::Quantity`) of the state the turn ends in. For a deck that vouches no post-combat effect can kill
or move that grade (the `PostCombatCannotKillOptIn` contract, no own-life pricing, no progress term) and with
the board terms (`MTG_LEAF_TB_*`) off, the grade is opponent life alone and every searched main-2 candidate
scores exactly what the empty plan scores, so `SolveSecondMainInSearch` returns the empty plan. Gated off for
extra / free turns sharing the round, the m2 fixpoint and human play. The real game's own horizon main 2 becomes
the idle pass, which cannot change a result that turn's combat already decided. Only Buyback opts in.

Buyback's vouch (`MTG_BUYBACK_M2_NO_REACH`, now a heurarm slot, DEFAULT ON; `=0` restores): checked card by
card, nothing in the 16-card pool deals damage, drains, mills, poisons, grants a combat or wins after combat.
The same vouch arms the existing exact skips `MTG_KO_M2_NO_REACH` and `MTG_FSL_EDGE_NO_REACH`.

First check (`id2/`, seed 8407 gi 7 d5, four concurrent jobs): with both flags off the new binary reproduces
round 1 exactly (821,396 units; 822,480 with W = 2). With them on: same digest `ac6d1ceaaf221622`, the fold
fired 900,966 times, units 811,717 (-1.2%) **but CPU 88 s against 62 s** for the off arm run beside it. Units
barely move because the T7 pass is cut at the 25x ceiling either way: the freed units are re-spent on more of
that pass's root candidates. Why CPU ROSE is not yet explained (candidates: the re-spend reaching
wall-heavy candidates, or a lost cache sharing between the old m2 memo and the leaf table). The round-2 A/B
decides it; if the CPU rise holds, root-cause it before keeping the default (the collapse rule judges work
removed and soundness, but a fold that adds CPU on the same units removes no work).

### Round 2 (RUNNING at hand-off): `ab3/`, binary `6731d29c6`

Held-out seeds d5 8600+g / d3 8700+g, 30 paired games per cell, Hinata b30 same seeds. Arms: `sc` (round-1
default: self-counter on, horizon fold and Buyback vouch OFF), `hz` (+ vouch + horizon fold = the committed
defaults), `hzw2` (`hz` + root put-back wave W = 2). Read with `python3 ana.py ab3/out.txt x sc`.

### State of the gate and what remains

Best measured cell so far (round 1, `sc` + W = 2): **d5 13.2x, d3 9.4x Hinata** (from 21.7x / 12.0x control
on the same seeds; ab1's control was 32x / 13x against a less contended Hinata). Far from 3x. The
decomposition says why: Buyback plays to turn 8 in most games (avg turn 8.6-8.8; most games are no-wins), so
every root candidate's rollout is a long playout under a depth-1 nested solve per turn; 73% of CPU is the
pre-keep-table bottom trials, which are those same games. Remaining sound work, in order:

1. Finish round 2; root-cause the `hz` CPU rise on seed 8407 gi 7 (single-job, uncontended, `MTG_P17_LEDGER`
   per pass) and keep or revert the default accordingly.
2. The final-turn MAIN 1 has the same structure: on the horizon turn only combat damage counts, and no card in
   this pool adds damage to a turn's own combat (no haste, no pump), so every cast there is weakly dominated
   by not casting (convoke can only tap attackers). A provider vouch plus an engine fold that scores only the
   idle plan and the attack would remove the 607-list / 47K-candidate main-1 half of the gi 7 hot spot. It
   needs its own soundness check (Exploration / Sprawl / land drops add no damage either; the leaf grade is
   opponent life only) and the same A/B.
3. The long-playout cost (`rollout_step` + `greedy_fallback`, 63% of units) on no-win games: when the pass has
   no incumbent, every candidate is played to the horizon only to be graded by opponent life. That grade is
   USER-adopted (`MTG_LEAF_GRADE_NOWIN`); any cheaper grading of Buyback's no-win rollouts is a USER decision.
4. W = 2 root put-back wave: play-neutral on 60 games, -4 to -6% units. Worth a larger held-out sample and,
   being engine-wide, a cross-deck check (Donate, Cyclone, Niv, Worldfire hold Brainstorm) before any default.
## User prunes ON, bucket discard heuristic, early-win diagnosis (2026-12-13)

USER correction (2026-12-13): *"It doesn't seem like you have made the prunes I mentioned yet?"* The user's prunes
had been built DEFAULT OFF as experiments. They are USER-directed, so they are now DEFAULT ON; `=0` restores each;
human play and `MTG_UNPRUNED` keep every legal option.

| Lever | Default | What it does |
|---|---|---|
| `MTG_BUYBACK_POOL_FETCH` | ON | autonomous fetches take Breeding Pool while life > 3 and a Pool is left |
| `MTG_BUYBACK_SPRAWL_BLUE_RULE` | ON | Utopia Sprawl names blue unless 2+ blue and < 2 green sources |
| `MTG_BUYBACK_ANVIL_FODDER` | ON | Anvil imprints Burst/Capsize when held, else the keep-bucket order's instants; never the last Sprout |
| `MTG_BUYBACK_DISCARD_ORDER` | ON | cleanup: the keep buckets' shed order; the candidate set is the lowest key's TIE SET |
| `MTG_BUYBACK_BRAINSTORM_BUCKETS` (new, replaces `_TWO_PLANS` and `_SINGLE`) | ON | Brainstorm put-back fan = the two most expendable cards by the buckets, both orders, every pair a boundary tie admits (<= 12) |

`MTG_BUYBACK_DISCARD_SINGLE`, `MTG_BUYBACK_BRAINSTORM_SINGLE` and `MTG_BUYBACK_BRAINSTORM_TWO_PLANS` are DELETED
(a one-candidate truncation is the greedy shape; ties now branch).

### The keep buckets (`buybackbuckets::KeepKeys`, DecisionProviders.cpp)

The keys (tier*1000 + in-bucket priority, higher keeps): first Sprout 90; route Anvil 85 / Crystal 80 (always above
a second Anvil once one Anvil is held or on board, USER 2026-12-13); three mana slots 70 (usable drop, an early
accelerator, an early second land), one draw 65 when a piece or Anvil fuel is missing (else 55), the fourth mana
60, further draws 50, Burst/Capsize as fuel for a kept Anvil 45, extra mana 30, extra Sprout 20, inert 15, late
Exploration 10, surplus reducers 5. Ties of different names branch. Consumers: cleanup (lowest tie set searched),
Brainstorm put-back (two most expendable, every boundary tie, both orders), Anvil imprint order. Fixtures re-derived
by hand: `rank_early` puts back Exploration + the Forest/Island tie; `rank_late` Birds + Exploration;
`crystal_next_draw` the surplus Crystal + Spell Burst; new `buyback_cleanup_crystal_over_second_anvil`.
Commit `b5e87bfb4`; all 751 scenarios pass.

### Pooled A/B `up1/` (binary `b5e87bfb4`, 40 paired games per cell, d5 b20 seeds 8800+g / d3 b20 8900+g, max turn 8)

| Cell | Arm | Avg turn | Win turns (7/8/none) | Net turns vs prunes-off | CPU/game | x Hinata | Worst game |
|---|---|---:|---|---:|---:|---:|---|
| d5 b20 | prunes off (`ctl`) | 8.625 | 1/13/26 | -- | 56.5 s | 6.34x | g37 330 s |
| d5 b20 | prunes ON (`up`) | 8.650 | 1/12/27 | +1 (3 better, 4 worse) | 43.4 s | 4.87x | g37 275 s |
| d3 b20 | prunes off | 8.550 | 2/14/24 | -- | 108.2 s | 18.57x | g37 1,140 s |
| d3 b20 | prunes ON | 8.600 | 2/12/26 | +2 (1 better, 3 worse) | 75.7 s | 12.99x | g37 855 s |

Hinata 8.9 s / 5.8 s CPU per game (d5 / d3) in the same run. The prunes cut CPU 23% (d5) / 30% (d3) and units
30% / 39%. Slower games: d3 g1, g20, g32; d5 g11, g27, g35, g36 (each a turn-8 win becoming a no-win).

**This A/B cannot judge the prunes, because the combo never fires in either arm.** Every no-win and every win in
both arms was replayed single-game (84 replays, every outcome identical to the batch; `logs/buyback/repro/`):
**not one Semblance Anvil was ever imprinted, in any game, in either arm.** All wins (turn 7-8) are Saproling
beatdown from one Sprout cast per main phase. So the slower games are beatdown-race noise between two arms that
both lack the deck's engine, and the turn-8 classification below is a classification of that defect.

### Turn-8 classification (prunes-ON arm, 77 games at turn 8 or unwon)

(b) combo assembled but not executed / not assemblable because of engine defects: **all of them** in the sense that
the route (instant-imprinted Anvil + Crystal or a second instant Anvil) was never on the battlefield in any game.
Mulligans to <= 6: 12 games (d3 g8(win 8), g10, g15, g16, g34, g37, g39(win 8); d5 g16(win 8), g18, g25(win 8),
g33, g37(win 8) -- counted from `mulliganSequence`); mana-screw (< 3 mana sources by T4): 7 games (d3 g2, g10, g11, g19; d5 g0,
g17, g18). Neither is the reason a game reaches turn 8: the two defects below are, and (c)/(d) cannot be told apart
until they are fixed.

Two defects found, both reproduced on scenario fixtures (`logs/buyback/repro/`):

1. **Anvil imprint variants were deduped away (FIXED).** CollectActions fans the decline plus one variant per
   imprintable card (`chosen_x` = its number), but the plan-name dedup signature (TurnSolver, beside `#EC`) did
   not key `chosen_x` for `anvil_imprint_nonland`, so every variant collapsed onto the first-ranked one -- the
   decline, pushed first. An Anvil was never imprinted at any budget (the devour lesson again). Fix: `#AV` key in
   both name-dedup signatures, gated on the param. Rollouts now apply imprinted Anvils (184 of 395 Anvil applies
   in `combo1.json` at d5 b20). Same gap, NOT fixed here (other decks' play): `lens_imprint_land` (Extraplanar
   Lens, Snow) and `scepter_imprint_instant` (Isochron Scepter) carry their pick in `chosen_x` too and have no key
   in those signatures, so their imprint variants also collapse to the first-ranked one.
2. **A bought-back Sprout Swarm is cast at most ONCE PER MAIN PHASE (OPEN, the real blocker).** `loop2.json`:
   six Forests, two Memory Crystals (free buyback), Sprout in hand, opponent at 3, max turn 7 -- three casts on
   turn 6 win; the engine casts once in main 2 and never recasts, at d3 b3000 as at d5 b20, and the d0 runner the
   same. The existing fixtures only ever asserted one cast in main 1 and one in main 2, so the same-main recast
   was never tested. Until a returned Sprout is recast in the same main phase, the infinite-token route cannot
   exist, the imprint has no value over the decline (ties -> decline), and every game is beatdown to turn 8.
   Suspects (not yet isolated): the executor's/re-solve's handling of the hand-entry breakpoint after a paid
   buyback (`AIEngine.cpp` ~5970 `rdb_hand`, `put_in_hand_armed` ~6274) and the search's apply (`TurnSolver.cpp`
   ~84095 `hand_at_cast`, `EnterHand(Recur)` ~86818); `MTG_FS_ROOT_DUMP=6` shows the root plan
   `Sprout Swarm>buyback:mana` with `bp=-1` (no breakpoint continuation).

Also landed: **free buyback dominates the plain cast** (`MTG_BUYBACK_FREE_FOLD`, DEFAULT ON, sound; provider vouch
`FreeBuybackDominatesPlain`, Buyback only). When the bought-back bill equals the plain bill (two Crystals, or Anvil
+ Crystal), the plain twin was emitted first and the greedy playout and d0 runner took it, so beyond the horizon a
Sprout was never even bought back. Fixture `buyback_free_buyback_dominates_plain.json` (fails with the fold off).
