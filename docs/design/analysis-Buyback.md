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
Sprout (and every mana-buyback card) shows a `⟲ buyback` badge on the hand
card that declares the bought-back cast on the line (`buyback=<name>`), the
card's own click casting it plain, so no buyback dialog follows; convoke is
paid automatically, free bodies first, with no count dialog and no
per-creature prompt (USER 2026-12-15; this replaced the convoke-count variant
dialog and the per-body picker that once included live mana dorks); Anvil asks which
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

## Same-main recast fix, smoke, A/B `ab5/` and turn-8 classification (2026-12-13, Claude)

### The recast fix (commit `4f28fda34`)

Three defects kept a bought-back Sprout Swarm from being recast in the same main phase. All three are fixed.
1. **Empty-snapshot sentinel.** A paid buyback erases the card from the per-cast hand snapshot. With Sprout as the
   only card in hand, the snapshot became empty, and `HandGainedACard` read "empty" as "no snapshot", so the
   hand-entry breakpoint never armed. `TurnSolver::ForgetReturningCard` now leaves the marker `kEmptyHandSnapshot`,
   at all four erase sites.
2. **The site-10 continuation ran only one pass.** A self-return (the cast card back in hand after it resolves) now
   re-arms from the top of the deferred continuation (Blood Sun 6d nested re-arm). Those passes are exempt from the
   5-pass cap up to `kSelfReturnPassCeiling` = 128; that ceiling only guarantees termination. Beyond the horizon, a
   self-return pass on a `plan.horizon_leaf` plan plays its continuation with the permitted
   `Solve(HorizonLeaf, 0)`. Every other class keeps its empty playout continuation.
3. **Enumeration refused the combo subset.** The `any_reducer` gate in EnumeratePlans now includes
   `reduces_buyback_generic` and `anvil_spell_discount`, so the same-turn Anvil/Crystal credit applies.

Fixtures: `buyback_sprout_recast_last_card`, `buyback_sprout_recast_anvil_combo` (21 Sprouts on T6),
`buyback_sprout_recast_convoke_loop`. Two older fixtures (`buyback_sprout_free_buyback`, `_paid_recast`) now expect
the recast in MAIN_1. **Full scenario suite re-run on the committed tree: 755/755 PASS.**

**How the playout's `greedywindow::Frame _playout_turn(0)` fits the guard (review for the USER, who owns that
rule).** The existing playout turns pass the guard through their host. `SimulateToEnd` opens no frame of its own.
Each playout turn's decision goes through SolveWithLookahead, which opens `Frame _gw(depth)` with its own remaining
depth (<= 0 in a playout) before the `depth <= 0` HorizonLeaf `Solve`. The searched/greedy second main does the same
(`Frame _gw(depth)`), and the FS-line rollouts open `Frame _gw(0)` around `SimulateToEnd`. The new block sits in the
plan applier, after that host frame has closed, so it opens the same `Frame(0)` itself. It follows the established
pattern: it is not a new GreedySite and it does not bypass the guard. The one difference is how it knows it is at
depth 0. Every other host reads its own `depth` parameter; this block reads the plan's `horizon_leaf` label, together
with `g_rollout_nest > 0`. That label is set only on the depth <= 0 leaf (and on the greedy m2 that runs at
depth <= 0), so the claim holds as the code stands today. It would become wrong if `horizon_leaf` were ever set on a
plan that was searched with depth remaining. Not changed.

### Smoke (play-change check)

`MTG_PGO=0 THREADS=6 test/regression.sh --smoke` on the worktree Release build of `4f28fda34`, under the box lock,
no `--accept`: **295 passed, 0 failed. The per-game audit shows 0 configs changed, 0 slower, 0 faster and 0 play
changes, searched and d0 alike.** No suite deck moved. That is expected: Buyback is not in the suite, and no suite
deck holds a self-returning spell or the two reducer params, so neither the re-arm nor the reducer gate is reached
there. Batch makespan 65.5 min at 6 threads.

### Pooled A/B `ab5/` (binary `4f28fda34`; user prunes off = `ctl` vs on = `up`; 40 paired games per cell; d5 b20 seeds 9100+g, d3 b20 seeds 9200+g, game index g; max turn 8; Hinata d5/d3 b30 with its profile on the same seeds; ONE batch, 240 jobs, 6 threads)

Arm flags: `MTG_BUYBACK_POOL_FETCH`, `_SPRAWL_BLUE_RULE`, `_ANVIL_FODDER`, `_DISCARD_ORDER`, `_BRAINSTORM_BUCKETS`
(all five off in `ctl`, all on in `up`; the other defaults are identical). Avg turn counts an unwon game as 9.

| Cell | Arm | Avg turn | Win turns 4/5/6/7/8/none | Net turns vs off | CPU/game | x Hinata | Worst game |
|---|---|---:|---|---:|---:|---:|---|
| d5 b20 | prunes off | 7.675 | 1/7/3/0/11/18 | -- | 71.1 s | 5.90x | g5 302 s |
| d5 b20 | prunes ON | **7.325** | 1/10/2/2/12/13 | **-14** (9 better, 1 worse) | 44.5 s | **3.69x** | g5 334 s |
| d3 b20 | prunes off | 7.550 | 1/3/5/8/10/13 | -- | 70.1 s | 16.49x | g39 339 s |
| d3 b20 | prunes ON | 7.525 | 0/5/4/8/11/12 | -1 (7 better, 4 worse) | 42.4 s | 9.97x | g2 293 s |
| Hinata d5 b30 | | 5.450 | 1/24/11/4/0/0 | | 12.1 s | | g27 111 s |
| Hinata d3 b30 | | 5.525 | 1/19/18/2/0/0 | | 4.3 s | | g3 13 s |

Against `up1/` (the same arms before the recast fix, avg 8.6+), the recast fix is worth about a full turn: the
combo now fires (21 Sprouts in a main is routine). The prunes are better at d5 by 0.35 turns and net neutral at d3,
and they cut CPU by 37-40%. The cost gate is still far off at d3 (10x Hinata).

### Slower games under the prunes (each replayed single-game at b20, b100 and b200, both arms; every b20 replay reproduced its batch result)

| Game | off b20/b100/b200 | ON b20/b100/b200 | Verdict |
|---|---|---|---|
| d3 g36 | 4/4/4 | 7/4/4 | Budget-bound at b20; recovers. T1 diverges: ON casts Utopia Sprawl on Breeding Pool, off casts Birds. With both in hand, Birds on T1 dominates (Birds is sick until T2 either way, while Sprawl's mana is immediate whenever it is cast), so the Sprawl-first line loses a mana on T2. The blue rule shrinks Sprawl's menu to one candidate, which changes the walk order at b20. |
| d3 g20 | 8/8/8 | 9/8/8 | Budget-bound; recovers. T1: Sprawl vs Birds first, the same shape as g36. |
| d3 g25 | 8/8/8 | 9/8/8 | Budget-bound; recovers. Under POOL_FETCH the fetch took a second Breeding Pool instead of an Island. Then on T4 ON held Sprout with 4 lands + Anvil and never cast it; the b20 search did not find the cast. |
| d5 g24 | 6/8/8 | 8/8/8 | **Not a prune loss.** Off reaches 6 only at b20, and is 8 at b100/b200, the same as ON. |
| d3 g2 | 5/5/5 | 7/7/7 | **Real, budget-independent.** The first divergence is the **mulligan bottom** (two mulligans, 7 -> 5). Buyback has no keep table, so the lookahead bottomer plays out each candidate bottom. Off bottoms Whispers + Heath and keeps Forest, Birds, Brainstorm, Sprout, Whispers. ON bottoms **Birds** + Heath and keeps one land, no accelerator and two Whispers, at every budget. The prunes change the bottomer's rollout scores. This is not a prune choice in the game itself. |

**Proposed amendments (src NOT changed, per the parent's stop; each is for the USER):**
- d3 g2: the USER's buckets say *"Early we should keep at least one acceleration source"* and *"keep a couple of
  lands early"*. Under those buckets (`KeepKeys`) this hand keeps Heath/Forest/Birds and bottoms two draws, yet the
  bottomer does not read the buckets. The amendment would be to admit only bottoms that keep the buckets' mana slots
  (an ordering or restriction applied in the provider). **However, the bottom is mulligan policy**, which the USER
  owns (and the 2026-12-05 ruling forbids mulligan changes made for the gate). So this is a question for the USER, not
  a fix. Default: leave the bottomer alone. A root cause inside the rollouts (why the Birds-less 5-card keep scores
  better there) would need a bottomer trace; not run.
- d3 g36/g20 (Birds vs Sprawl on T1): an **ordering** hint (Birds before Sprawl when both are castable, since Birds'
  summoning sickness is paid earlier) would make the b20 search find the right line first, and it restricts nothing.
  This is a cast-order question, which is USER-owned. Default: not applied.

### Turn-8 classification (prunes-ON arm: 48 games at turn 8 or unwon; b20 logs plus a b200 single-game replay of each)

Every one of the 48 b20 replays matched the batch.
- **(a) mulligan to <= 6: 11** -- d3 g12, g13, g17, g20, g37, g39; d5 g0, g5, g14, g21, g24. Mana screw (< 3 mana
  sources on T4): **0**.
- **(b) combo assembled but not executed: 0.** The one candidate, d5 g15, is CORRECT play. It drew the last piece
  (Sprout) on T7, cast 21 Sprouts in T7 main 1, and won T8 because **Saproling tokens are summoning-sick**.
  **The combo always wins the turn AFTER it is assembled**, so a turn-7 win needs every piece by T6 and the mana
  to cast them.
- **(c) found faster at b200 single-game, missed at b20: 8** -- d3 g6 (9->7), g14 (9->6), g25 (9->8), g29 (8->6);
  d5 g25 (9->6), g26 (8->7), g31 (8->5), g34 (9->8). These are budget-bound at the play budget. (d5 g17 went the
  other way: 8 at b20, unwon at b200.)
- **(d) no combo win available by T7: 29.** In 20 of them the hand never held Sprout + (Anvil + Crystal or two
  Anvils) at any point. In 8 the pieces arrived only on T7 (d3 g19, g22; d5 g13, g15) or T8 (d5 g11, g17, g27, g33).
  **One suspect, d5 g1** (unwon at b20 and b200), had the pieces by T6 but misplayed twice:
  (i) the T3 Semblance Anvil was cast **without an imprint while Spell Burst was in hand**, so that Anvil was dead for
  the whole game;
  (ii) on T6 main 2 the **last Sprout was cast without buyback** for one token, leaving no Sprout when the Crystal
  arrived on T7.
  Proposed amendment (USER question; default: not applied): under `MTG_BUYBACK_ANVIL_FODDER`, when Burst or Capsize
  is held, drop the Anvil's decline from the menu. The USER called them *"the obvious choices to imprint on Anvil if
  we have them, since they do nothing in goldfishing"*, and an Anvil's imprint happens only when it enters, so
  declining makes that Anvil dead. This is a USER-directed prune, a restriction made in the provider. (ii) is a
  search judgement at the horizon (the value of keeping the last Sprout is invisible until a reducer is in hand) and
  needs a trace before anyone names a mechanism.

Not done (parent stop, box handed over for landing): the b100/b200 recovery of a fresh-seed amendment check, the
bottomer trace for d3 g2, and traces of d5 g1 and the (c) games. Logs: `build/scratch/buyback/ab5/` (`out.txt`,
`rep/<arm>_d<d>_g<g>_b<b>/`, `rep/summary.txt`, `t8c_b20.txt`, `gdiff.py`).

## USER rulings 2026-12-13 (night): Anvil never blank, Birds over a mana-losing Sprawl (commit 1f9d99f53)

USER, verbatim: "The imprint nothing option should never be used by search. We should either not cast it or
imprint something." and "The T1 play has nothing to do with cast order. But yes, Birds is a better T1 play, just
like Sprawl is a better play later, since it can potentially be cast without losing mana."

* `MTG_BUYBACK_ANVIL_NO_BLANK` (DEFAULT ON): provider hook `AnvilImprintDeclineSearched`; with nothing eligible
  (e.g. only the last Sprout) Anvil is not cast. Human play and MTG_UNPRUNED keep the decline.
* `MTG_BUYBACK_BIRDS_OVER_SPRAWL` (DEFAULT ON): with Birds in hand, Sprawl is not offered unless an untapped Forest
  host plus a second {G} payer can exist this turn (open land drops counted).
* Playout recast hardening: the frame and HorizonLeaf permit carry the rollout turn's recorded depth (guarded
  <= 0), not an assumed 0. No new permit site.
* Fixtures: 6 new menu fixtures; `buyback_anvil_protect_last_sprout` now expects no Anvil cast. Scenarios 765/765.

### ab6 (fresh seeds 9400+ d5 / 9500+ d3, 60 paired per cell, b20, max_turns 8; unwon = 9)

| cell | arm | avg | net | better/worse | cpu/game | x Hinata |
|---|---|---|---|---|---|---|
| d3 b20 | off | 7.683 | | | 22.3 s | 6.04 |
| d3 b20 | on  | 7.617 | -4 | 5 / 3 | 21.3 s | 5.75 |
| d5 b20 | off | 7.467 | | | 33.4 s | 8.03 |
| d5 b20 | on  | 7.467 | 0 (35 vs 34 wins) | 3 / 5 | 28.8 s | 6.93 |

Slower games re-run at b100 / b200 (on arm): d3 g25 recovers at b200, g43 at b100; d5 g11, g16, g17 at b100,
g29 at b200; d5 g14 ends BETTER than off at b100+ (6 vs 9). Only **d3 g29** stays slower (off 5 / on 7 at every
budget). Mechanism: no Birds in hand; T1 off casts Brainstorm, on casts Sprawl (the blank Anvil's removal from
rollouts shifts the d3 valuation). Off later draws Capsize and imprints it on T3 (loop T4); on has only MC MC SA +
the last Sprout, imprints the spare Anvil (the USER fallback order) and loops on T6 when Capsize arrives. Not a
misplay by either rule; a different T1 branch and its draws.

Cost: both arms are far above the 3x gate at b20 on these seeds (5.8-8.0x Hinata). The win rate by T8 is ~57%
(34-35 of 60) in BOTH arms: the deck-level slowness is not from these prunes.

## Horizon main-1 fold and the Stage 4 profile (2026-12-13, Claude)

`MTG_HORIZON_M1_NO_REACH` (commit 715c0af55, default ON): on the last rollout turn the grade is
opponent life only, and nothing Buyback casts in main 1 can add damage to that turn's combat (the
Saprolings made that turn are summoning-sick), so the rollout plays main 1 idle. The deck vouches it
via `HorizonM1GradeInertOptIn`. It is a sound identity fold: at d1/d2 b0, 16 games each, all 32
on/off pairs were byte-identical, and CPU fell from 3,424 s to 2,670 s (-22%).

Stage 4 profile: `scripts/analyze_deck.py decks/Buyback/Buyback.cod --no-rebuild
--no-cost-diagnostic --analyzer-seed 61200` on 715c0af55 (6 cores), 1,000 depth-5 b20 games,
card-scores-only baseline profile (`decks/Buyback/Buyback.profile.json`, 16 cards, no hand-score
gate, default land window). The play viewer needs a profile to offer the deck. The cost-aggregate
diagnostic is UN-RUN (it plays unbounded d3 games, hours on this deck) and is still owed. The
discard analysis was still running at landing; it is report-only, and the user's ruling (keep
buckets) stands regardless.

### ab7: horizon folds with the profile attached (2026-12-13, Claude)

60 paired games per depth at b20, max_turns 8, fresh seeds (d5 9800+, d3 9900+), Hinata on the same seeds as the cost
yardstick, Buyback with its Stage 4 profile. Arms: base (M1 and M2 folds off), m2 (M2 only, the previous default), m12
(both, the shipped default).

| depth | arm | avg | wins | net vs base | cpu/game | x Hinata |
|---|---|---|---|---|---|---|
| d3 | base | 7.633 | 37 | 0 | 32.3 s | 4.16 |
| d3 | m2 | 7.650 | 37 | +1 (g24 5->6) | 31.1 s | 4.00 |
| d3 | m12 | 7.650 | 37 | +1 (g24 5->6) | 27.0 s | 3.47 |
| d5 | base | 7.383 | 36 | 0 | 60.7 s | 7.33 |
| d5 | m2 | 7.383 | 36 | 0 | 53.7 s | 6.49 |
| d5 | m12 | 7.367 | 36 | -1 (g1 6->5) | 42.2 s | 5.10 |

- Shipped (m12) vs base: net 0 over both depths; cost -17% at d3 and -30% at d5.
- d3 g24 at b0: base, m2 and m12 play the SAME game (digest cefea2bdf0d96f4a, T6). The fold is an identity at unlimited
  budget, and the b20 T5 under base is budget luck, not a line the folds removed.
- Cost gate: the max over depths is d5 at 5.10x Hinata, still above 3x. Buyback stays OUT of the suite; perf work toward
  3x continues.
- Discard analysis (Stage 4, analyzer seed 61200): STATUS_QUO_OK.

## PERF, part 2: where the d5 cost goes, and why search folds alone cannot reach 3x (2026-12-13, Claude perf agent)

Scratch: `build/scratch/buyback/perf1/` (`tr1/` pass traces of the heaviest ab7 games, `pr1/` breakpoint probe,
`pr2/` wave probe, `cen1/` per-decision census, `wv/` waves-off diagnostic, `ab8/` the A/B below, `seg.py` trial
segmentation). Six threads throughout. Binary for the diagnostics: HEAD `8d8000f2f` (reproduces every ab7 digest and
unit count it was checked against).

### Decomposition

1. **The tail is the pre-keep-table bottom trials, and the tail is the mean.** In ab7 the ten heaviest of 60 d5 games
   hold 62% of the cell's CPU. Re-traced (`tr1/`, `MTG_ROLLOUT_STATS`): ab7 d5 g1 / g9 / g36 and seed 9801 at d3 spent
   1,098 s in `BottomCards` against 1,073 s of job CPU (69 trial games; a mulligan to five plays C(7,2) = 21 trials,
   each a full game at play settings). Three mid-cost games (`pr1/`, d5 g16 / g22 / g41) spent 199 of 247 s (81%)
   there. Trial-only levers are out (USER 2026-12-05), so every lever below is judged on the play search, which the
   trials then inherit.
2. **Per-unit cost is not the problem.** ab7 m12: Buyback 90 us per unit (d5 and d3) against Hinata's 110-115 us. The
   gap is units: 466K per d5 game against Hinata's 72K (6.4x).
3. **No per-node hotspot.** `perf` (Profile build, d5 g16, 64 s): the top self-time symbol is `BuildSimKeyBase` at
   3.9%; string interning + hashing ~5%; `GameState` copy 2.8%; `CollectActions` 2.8%. Per-node work is engine-wide,
   so a speedup there moves Hinata by the same factor and leaves the ratio where it is.
4. **Units by site** (`cen1/`: 30 games, d5 b20, seeds 30000-30029, 781 decisions, 0 contended): `la_cand` 27.5%,
   `rollout_step` 25.2%, `la_bp_wave` 24.4%, `greedy_fallback` 13.1%, `enum_charge` 6.9%; the search window itself
   (`fs_*`) under 3%.
5. **The nested breakpoint waves are 92% duplicates, but cheap in wall.** `MTG_BP_WAVE_PROBE` on d5 g16 + g22: 640,707
   lookahead wave candidates, 19,087 rolled, 590,417 post-apply duplicates (526,977 of them reached from a DIFFERENT
   base plan with the same breakpoint prefix; 18,477 of 22,651 prefix snapshots were duplicate states), 164 improved.
   `MTG_BP_WAVES=0` (diagnostic only; a completeness loss, never a lever) on g22 kept the digest and removed 149K units
   but only 2.3 of 85 s (~15 us per wave unit against ~200 us for the rest). A pre-apply dedup would save at most a few
   percent of wall, so it was not built. Across six games the waves-off arm was 17% DEARER: the freed budget was
   re-spent on rollouts.
6. **The budget regime.** 57% of decision wall (400 of 703 s) sits in the 105 of 781 decisions that ran past 20K units
   (budget 18K). In the traced heavy games those decisions split into the forced first pass (33% of traced units) and
   later passes that each alone exceeded the whole budget (36%: admitted after a cheap, memo-assisted shallower pass);
   `units_after_budget_spent` = 28% of all units. Every other decision spends about its budget by design (the anytime
   ladder deepens until the next pass does not fit), so a sound fold there buys depth, not wall.
7. **So the arithmetic of the gate:** even deleting every unit spent after a decision's budget ran out would remove
   ~28% of units, about 5.10x -> 3.7x on ab7. Reaching 3x at d5 b20 needs fewer decisions (the trials) or decisions
   that finish under budget (a cheaper leaf: Hinata's per-decision use is low because its value leaf and keep table
   shorten and remove exactly this work). Neither is a search fold.

### Root-candidate axes in the heavy traces (`tr1/`, 6.87M root-candidate units)

No-land plans while a land drop was available and no Brainstorm was cast in the plan: 18.4% (987 candidates); the
same with Brainstorm (fodder, a real choice): 7.3%; Brainstorm put-back variants rank >= 1: 9.0%; paid buyback 4.6%;
convoke splits 4.3%; pure cast-order twins 0.5%. A first-pass deferral of the no-land and put-back-rank>=2 classes
would cut ~9% of traced root units (only the part past the budget is cut).

### ab8: held-land restriction and root put-back wave (fresh seeds 12000+g, d5 AND d3 on the SAME seeds)

Binary `4c37e13e3` (lever default OFF). One six-worker batch, 600 jobs: four Buyback arms x 60 games x two depths, plus
Hinata (b30, profile) on the same seeds. `base` = shipped defaults; `nh` = `MTG_BUYBACK_NO_HOLD_LAND` (first version:
no Brainstorm in hand); `pw` = `MTG_ROOT_PUTBACK_WAVE` (W = 2); `nhpw` = both.

| Cell | Arm | Avg turn | Wins by T8 | Net vs base | Better / worse | CPU/game | x Hinata | Units/game |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| d5 b20 | base | 7.300 | 39 | -- | -- | 27.1 s | **3.87x** | 346,303 |
| d5 b20 | nh | 7.367 | 40 | +4 | 2 / 5 | 25.0 s | 3.56x | 306,691 |
| d5 b20 | pw | 7.300 | 39 | 0 | 60/60 same digest | 28.5 s | 4.07x | 345,108 |
| d5 b20 | nhpw | 7.367 | 40 | +4 | 2 / 5 | 24.7 s | 3.53x | 305,562 |
| d3 b20 | base | 7.300 | 39 | -- | -- | 25.8 s | **3.36x** | 318,818 |
| d3 b20 | nh | 7.367 | 40 | +4 | 2 / 5 | 24.1 s | 3.15x | 288,404 |
| d3 b20 | pw | 7.300 | 39 | 0 | 60/60 same digest | 25.8 s | 3.36x | 317,632 |
| d3 b20 | nhpw | 7.367 | 40 | +4 | 2 / 5 | 24.3 s | 3.17x | 286,985 |

Hinata 7.0 s (d5) / 7.7 s (d3) per game.

* **d3 and d5 play the SAME games.** On the same seeds every Buyback arm is digest-identical between d3 and d5 in
  60/60 games (Hinata 59/60); d5 costs 5% more CPU (8% more units) for no move changed. ab7's d5 5.10x against d3
  3.47x was a seed effect (different seed blocks per depth, a mulligan-driven heavy tail), not a depth effect. On these
  fresh seeds the shipped default is **3.87x (d5) / 3.36x (d3)**. The memory rule "identical depth digests =
  starvation" applies: at b20 the ladder rarely completes a pass deeper than 2, so the d5 setting buys nothing here.
  Whether Buyback's suite cells should be d3 is a settings question for the USER, not a search lever.
* **Root put-back wave (pw) is a play identity here** (120/120 digests) and saves no CPU: the decisions it would cut
  are not the over-budget ones on these seeds. Stays OFF.
* **Held-land restriction v1 (nh): cheaper (-8% CPU, -11% units) and WORSE, net +4 at each depth** (the same seven games
  move at both depths). Mechanisms, from paired single-game replays (`perf1/div/`, all reproduce the batch): g30
  (6 -> unwon) is a lost line: T1 "Forest, Exploration, Forest (the extra drop), Birds" is reached only through the
  no-land family, and v1 dropped it. g23 (5 -> 8), g2 (6 -> 7) and g46 (7 -> 8) diverge at T1 for reasons the fold
  does not touch directly (g2 has Brainstorm in hand, so the fold is off there; g46's bottomed card differs): the
  restriction moves the trial and rollout valuations that choose those T1 plays. **v2 (amended): the family is kept
  while an Exploration (static extra land drop) is in hand.** Measured in ab9 below.

### ab9: held-land restriction v2 (fresh seeds 13000+g, d5 and d3 on the same seeds)

Binary `49fda11c2`. 360 jobs, one batch, six workers. `base` = shipped defaults; `nh` = `MTG_BUYBACK_NO_HOLD_LAND` v2.

| Cell | Arm | Avg turn | Wins by T8 | Net vs base | Better / worse | CPU/game | x Hinata | Units/game |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| d5 b20 | base | 7.183 | 40 | -- | -- | 20.2 s | **3.25x** | 238,462 |
| d5 b20 | nh v2 | 7.217 | 41 | +2 | 5 / 4 | 18.1 s | 2.90x | 210,966 |
| d3 b20 | base | 7.183 | 40 | -- | -- | 18.0 s | **2.74x** | 195,518 |
| d3 b20 | nh v2 | 7.217 | 41 | +2 | 5 / 4 | 16.5 s | 2.50x | 180,179 |

Hinata 6.2 s (d5) / 6.6 s (d3). d5 and d3 again play the same games (58/60 digests).

**Pooled over ab8 + ab9 (120 fresh seeds per cell, the shipped default): d5 3.58x, d3 3.07x Hinata.** With the
held-land restriction (v1 on ab8, v2 on ab9, both net-worse): d5 3.25x, d3 2.85x.

**The held-land restriction stays DEFAULT OFF: it is cheaper (-11% CPU at d5 on ab9, -8% on ab8) and net-worse in
both A/Bs (+4, then +2 after the Exploration amendment).** The worst ab9 movers show why holding a land is a real
choice here, not a dominated one: g28 (7 -> unwon) wins by casting Memory Crystal on T3 while HOLDING Polluted Delta
(the fetch's later shuffle, or the land as later Brainstorm fodder, pays); g1 (5 -> 8) has Brainstorm in hand on T1,
so the fold is off at that root, yet the lever moves the T1 choice from "Heath, Brainstorm" to the idle pass through
the rollouts' later turns. A further amendment would have to keep fetchlands holdable and would leave little of the
saving; not pursued.

### State of the gate after part 2

* **Shipped default, fresh seeds:** d5 **3.58x**, d3 **3.07x** (120 seeds per cell, ab8 + ab9). ab7's 5.10x / 3.47x was
  one 60-seed block per depth on different seeds; a 60-game read of this deck swings 3.25x - 5.10x at d5 because the
  cell mean is set by a few mulligan-to-five games (21 bottom trials each).
* **Nothing changed play in part 2.** The only commits are a default-OFF lever (`4c37e13e3`, `49fda11c2`) and this
  ledger; full scenario suite 765/765 on `49fda11c2`.
* **What remains to 3x at d5: ~16% of CPU** (3.58x -> 3x). Sound folds have nowhere left to take it: the root and
  nested candidate sets are distinct states (cast-order twins 0.5%, nested wave duplicates cheap in wall), the
  within-budget decisions spend their budget by design, and the over-budget work (the forced first pass and the
  later passes admitted after a cheap shallower pass; 28% of units) is the ladder's admission and overrun policy,
  which is engine-wide budget economics measured on other decks (`kOverrunBudgetMult` calibration), not a Buyback
  fold.
* **Questions this leaves for the USER** (data in hand; none blocks the analysis):
  1. **Buyback's suite depth.** At b20 d3 and d5 play the same games (118/120 digests) and d5 costs 5-12% more. The
     gate takes the max cell. Should Buyback's suite rows be d3 (3.07x pooled) rather than d5 (3.58x)? Depth is a
     USER setting; default here: no change.
  2. ~~The held-land restriction~~ -- not a question: an agent's own net-worse lever is deleted (CLAUDE.md "delete,
     don't lever"). Deleted in 523bc2459 (parent session, 2026-12-13); the record above stays.
  3. **The ordering problem itself.** The bottom trials that set the tail exist only until a keep table ships, and
     the keep table is gated behind suite entry. At 3.58x (d5) / 3.07x (d3) the deck is within reach of the gate but
     not under it; `MTG_ALLOW_UNTESTED_DECK` or a d3 suite cell are the USER's levers, not an agent's.

## PERF, part 3 (2026-12-13, Claude perf agent)

Scratch: `build/scratch/buyback/perf3/` (`cen/` axis census, `g1/` the pooled gate A/B, `bbaxis.py` census summary).
Six threads throughout. USER direction for this part: *"I don't see a justification to stop working on Buyback? Even on
the other seeds you still have it above 3x."*

### USER prunes of 2026-12-13 (DEFAULT ON; human play and `MTG_UNPRUNED` keep every legal option)

The USER's words: *"Have we pruned everything at this point? Maybe we are allowing to much unnecessary branching? For
example we could drop Capsize and Spell Burst from the cast list. I think we could also drop casting our last sprout
swarm for a token without buyback."* and, on the Capsize-bounces-Anvil line: *"No, it should not be cast unless it can
imprint an instant. Then you don't need that silly bouncing or useless anvils."* and *"Yes, I wouldn't imprint the last
Sprout Swarm. The only case I could see that being a consideration is if we knew we would draw another off the top.
(because we have been using cantrips, not because of clairvoyance)"*

| Flag (heurarm slot) | What autonomous search no longer does |
|---|---|
| `MTG_BUYBACK_NO_CAPSIZE` | cast Capsize at all (the old `MTG_BUYBACK_CAPSIZE_PRUNE` kept it while an own Anvil was out, for a re-imprint bounce; that exception is gone) |
| `MTG_BUYBACK_NO_SPELL_BURST` | cast Spell Burst at all: `OffersCastNow` false and the counter rider closed even with `MTG_BUYBACK_SELF_COUNTER_PRUNE=0` |
| `MTG_BUYBACK_LAST_SPROUT_BUYBACK` | cast Sprout Swarm WITHOUT buyback while no other Sprout Swarm is in hand (new provider hook `DropsPlainBuybackCast`, asked in CollectActions' buyback block whether or not the paid twin is offered) |
| `MTG_BUYBACK_ANVIL_INSTANT_ONLY` | cast Semblance Anvil unless the hand holds an imprintable instant, or imprint a non-instant (the old fallback imprinted Crystal / a spare Anvil) |

Capsize and Spell Burst stay Anvil imprint fodder, cleanup discards and Brainstorm put-backs.

**Readings the USER may correct:**
* "Last Sprout Swarm" = no OTHER Sprout Swarm IN HAND at the cast; a copy in the library does not count (it may never be
  drawn).
* "An instant it can imprint" = any instant in hand but the Anvil itself, EXCEPT the last Sprout Swarm in hand; Capsize,
  Spell Burst, Brainstorm, Whispers and a spare Sprout all qualify.
* The USER's one exception (imprint the last Sprout when another Sprout is KNOWN to be drawn next, e.g. put back by
  Brainstorm) is **not implemented**: the Library's known-position mask is read only by the blind search and is folded
  into no cache key (`Library.h`, "nothing else in the engine reads these fields"), so a candidate set that read it could
  be shared between states the caches do not tell apart (the caches-must-not-change-units rule). It would also need the
  rollout's clairvoyant order kept out, which that mask does guarantee. If the USER wants it, the route is to fold the
  known-top mask into the enumeration-context key first.

Fixtures (all default flags unless noted): `buyback_no_capsize_anvil`, `buyback_capsize_prune_anvil` (now pins the old
exception under `MTG_BUYBACK_NO_CAPSIZE=0`), `buyback_no_spell_burst` (a weak guard: the menu shows no Spell Burst row), `buyback_last_sprout_plain_pruned` /
`_two_in_hand`, `buyback_anvil_instant_only_none`.

### USER land rulings of 2026-12-13 (DEFAULT ON; human play and `MTG_UNPRUNED` keep every land and every hold)

The USER's words: *"I would probably heath before delta while we have breeding pools, since extra Islands are typically
more useful to fetch. Is play no land actually ever better than playing without the shuffle? I don't think it would be.
The only effect that is relevant in most situations is whether we play a fetch or a regular land. Unfortunately, this
case is not super simple because of breakpoints. We may benefit from holding the land if it is a different type (fetch
or regular or bounce being the primary differences, the colours are relevant as well, but the best decision there could
be considered in the heuristic, so really only the 3 types are important to differentiate)"*

| Flag | Reading (the agent's; the USER may correct it) |
|---|---|
| `MTG_BUYBACK_HEATH_FIRST` (A) | while a Breeding Pool is in the library, Polluted Delta is not the land drop when Windswept Heath is in hand |
| `MTG_BUYBACK_LAND_TYPES` (B) | three types: FETCH (Heath, Delta), REGULAR (Forest, Island, Breeding Pool), BOUNCE (Simic Growth Chamber). The drop branches over at most one land per type in hand (`LandPlayOffered`). The colour pick within a type: Breeding Pool first; between Forest and Island, Island only when blue is missing (no own blue source, a Brainstorm / Whispers in hand) and green is not (an own green source, and no Utopia Sprawl waiting for a Forest host); the fetch type takes Heath while a Pool is left (A), else the fetch that can still find a land, else the same colour rule |
| `MTG_BUYBACK_HOLD_NEEDS_DRAW` (C) | with a REGULAR land in hand and a drop open, a plan that casts something but plays no land is offered only when it casts a draw spell (Brainstorm, Whispers: the breakpoint may draw a land of another type) or Exploration (it changes how many drops the turn can still use; added by the agent, see the g30 check below). With only fetches in hand every hold is kept (the USER compared holding only against "playing without the shuffle"). `PlanListFilterLive` / `PlanListAdmit`, so it applies at every enumeration: roots, breakpoint continuations and rollout turns |
| (D) | the pure idle pass (no land, no cast) is never touched |

Fixtures: `buyback_heath_first_delta_pruned` / `_heath_kept`, `buyback_land_types_regular_pick` / `_pool_kept`,
`buyback_hold_needs_draw_pruned` / `_land_kept`.

### Buyback card names interned once (byte-identical speedup)

Lead from the previous perf agent's inclusive profile (Profile build, d5 g16): `buybackbuckets::KeepKeys` 9.2% of CPU and
`InternedName(const char*)` 7.1%: KeepKeys and the rest of BuybackProvider interned ~50 string literals per call through
the name registry, one of them once per library card in the Breeding Pool scan. Every literal in the Buyback provider
code is now `BB_NAME("...")`, a function-local static `InternedName` (the same canonical pointer, so byte-identical).
Hinata never runs this code, so the saving lowers the ratio directly.

### Identity of the off path, and the two land games the USER's reading was checked against (`perf3/id/`, `perf3/g30/`)

* **Byte identity** (commit `b1df9e3fe`): with all seven new prunes OFF, the new binary plays 10 fresh d5 b20 games
  (seeds 16000+g) with the same digests and units as the ab9 binary (`49fda11c2`) in 10 of 10. That covers the name
  interning (unconditional) and the new hooks' off paths. CPU on those 10 games, the two binaries run side by side:
  298.1 s -> 247.3 s (**-17%**, the interning alone).
* **ab8 g30** (seed 12030, the "Forest, Exploration, Forest, Birds" game the deleted held-land lever lost): with all
  seven prunes ON it is T8 (old default T6). The land prunes are not the cause: the four card prunes alone give the same
  digest as all seven. Isolated one at a time, only `MTG_BUYBACK_LAST_SPROUT_BUYBACK` moves it (T6 -> T8); Capsize,
  Spell Burst and Anvil-instant-only each leave the old digest. Mechanism (game logs `perf3/g30/logs_{on,off}`): the
  game diverges at the T1 ROOT. The old line is "Forest, Birds; T2 Forest, Brainstorm, then Sprout Swarm WITHOUT buyback"
  (Brainstorm had drawn a second Sprout, so that cast stays legal under the prune), then buyback Sprouts and a
  T6 Crystal/Anvil loop. Under the prune the T1 root picks "Forest, Exploration, Forest" instead: the rollouts that
  price T1 can no longer plain-cast the only Sprout for an early Saproling, so the Birds line is valued lower. A
  valuation change in the rollout policy, not a removed root line. Recovery: b100 T7 (off T6), b200 T7 (off T8).
* **ab9 g28** (seed 13028, holding Polluted Delta while casting Memory Crystal on T3): T7 in every arm (old default,
  card prunes only, all seven); the land prunes change the digest (a different line) but not the win turn.

### Axis census (`perf3/cen/`: `MTG_BB_AXIS_CENSUS` + `[idproj]`, 30 fresh d5 b20 games, seeds 15000+g, all seven prunes ON = `up` vs OFF = `pre`)

`MTG_BB_AXIS_CENSUS=1` (print-only, never read by play) charges every candidate of SolveWithLookahead's loop (the nested
per-turn solves inside rollouts, `rnest` = rollout nest) the decision units spent from its binding to the end of its
iteration, tagged by land and cast axes; `bbaxis.py` summarises it. Rollout nest 1 holds 67-71% of the attributed
units. On these 30 games (traced, two arms side by side): **`up` avg 6.933, 20.1 s and 189,607 units per game; `pre`
avg 7.467, 25.5 s and 268,586 units** (-21% CPU, -29% units, and faster wins on this small sample).

Rollout-nest-1 unit shares, `up` arm (tags overlap; `pre` in brackets where the prunes moved it):

| Axis | Share | Note |
|---|---:|---|
| no land in the plan (incl. the idle candidate and hands with no land) | 54.3% (59.9%) | the idle candidate alone 23.6% |
| Sprout Swarm with paid buyback | 29.5% (21.9%) | the deck's engine |
| **convoke split** (Sprout tapping g Saprolings / sick Birds) | **18.4%** (17.8%) | see proposal 1 |
| Brainstorm | 15.7% (14.4%) | put-back ranks >= 1: 7.8% (6.6%) |
| Whispers of the Muse | 9.0% (9.3%) | |
| land: Forest / Chamber / Pool / Island | 11.8 / 10.7 / 7.4 / 6.1% | one regular pick per plan list under B |
| land: Heath>Pool / Delta>Pool | 5.3 / 4.1% (4.5 / 3.6%) | Delta remains when Heath is not in hand |
| Utopia Sprawl (blue, x=2) | 7.4% | |
| Sprout Swarm without buyback | 6.1% (17.0%) | the last-Sprout prune |
| Semblance Anvil / Memory Crystal | 4.5 / 4.4% (5.7 / 5.9%) | see proposal 3 |
| Karoo (Simic Growth Chamber) return-choice variants | 2.5% (1.5%) | see the fetch/land list below |
| Exploration | 2.3% | |
| Capsize (plain + buyback) | 0 (1.4%) | pruned |

**Fetch / land axes the USER asked about** (root candidates via `perf1/axes.py`, and the rollout census above):
* Fetch crack TIMING: no hold-uncracked variant exists; every fetch cracks on play (no `ltp=<fetch>` without a target
  in any trace). Nothing to prune.
* Breeding Pool pay-2-life vs enter tapped: not searched (`SearchesShockLandPay` is false for Buyback; the engine's
  `LandEntersUntapped` heuristic pays when the mana is needed). Nothing to prune.
* The life <= 3 full fetch fan: never reached in these games (no life that low in a goldfish game that pays at most 1
  per fetch and 2 per Pool).
* Fetch-vs-fetch twins (Delta vs Heath both to the Pool): 1.8% + 1.8% of root units before; now folded by A (Heath
  first while a Pool is left).
* "The same land twice in one decision" (`('-', 'Simic Growth Chamber', 'Simic Growth Chamber')`, 2.1% of `pre` root
  units): these are the Karoo RETURN-choice variants (`Plan::bounce_choice`, `MTG_BOUNCE_SEARCH`, USER 2026-10-08):
  the same Chamber drop returning a different land. Not an identity: the returned land differs (a tapped one already
  used for mana vs an untapped one, or a fetch). 2.5% of rollout units.
* Root land variants per spell line, `up`: 66% of root units are spent on a second or third land choice for an
  otherwise identical spell line (73.5% `pre`): regular-vs-fetch-vs-bounce (the three types the USER kept) and the
  holds kept by C.

**Candidate prunes for the USER (deck knowledge; NOT implemented):**
1. **Convoke with free bodies first (18.4% of rollout units, 313K candidates in 30 games).** Sprout Swarm offers every
   count g of convoke taps. A summoning-sick Saproling (or one after combat) has no other use this turn, so tapping it
   instead of a land keeps strictly more mana. Proposal: offer only g = min(free bodies, bill) and the taps beyond it
   that cost an attacker (the real trade). Not a provable identity in the engine (the land payer is a heuristic and
   colour-blind tie-breaks can differ), so a USER prune, not a fold.
2. **Whispers of the Muse without buyback while Sprout loop pieces are short** (9.0%): no concrete rule proposed; listed
   as a large axis only.
3. **Reducers beyond need (Anvil 4.5% + Crystal 4.4%):** once Sprout Swarm's paid buyback already costs its minimum
   (two Crystals, or one Crystal and an instant-imprinted Anvil), a further Crystal or Anvil adds nothing to the loop.
   Proposal: do not cast a third reducer.
4. **Exploration with no land left in hand** (2.3%): an extra drop with nothing to drop is wasted {G} this turn
   (it may matter later after draws, so a USER call).
5. **Karoo return choice** (2.5%): return the Chamber's land by a rule (a tapped basic first) instead of searching it.

### The pooled fresh-seed gate `g1` (binary `b1df9e3fe`; seeds 14000+g, 120 games per cell, d5 b20 and d3 b20 on the SAME seeds, max_turns 8; Hinata b30 with its profile on the same seeds; ONE batch, 960 jobs, six workers)

Arms: `pre` = all seven USER prunes OFF (the previous default); `up` = all seven ON (the new default); at d5 also `c4` =
the four card prunes only and `c4h` = `c4` + the hold rule (C), to isolate the land rulings. Read with
`python3 build/scratch/buyback/ana.py perf3/g1/out.txt x pre`. Hinata: 8.9 s (d5) / 9.0 s (d3) per game in this run.

| Cell | Arm | Avg turn | Wins by T8 | Net vs pre | Better / worse | CPU/game | **x Hinata** | Units/game |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| d5 b20 | pre | 7.575 | 76 | -- | -- | 34.6 s | 3.90x | 371,778 |
| d5 b20 | c4 | 7.317 | 90 | -31 | 29 / 7 | 31.7 s | 3.57x | 290,117 |
| d5 b20 | c4h | 7.300 | 93 | -33 | 30 / 6 | 28.7 s | 3.23x | 269,276 |
| d5 b20 | **up** | **7.267** | **92** | **-37** | 33 / 9 | 28.3 s | **3.18x** | 263,631 |
| d3 b20 | pre | 7.575 | 76 | -- | -- | 29.8 s | 3.31x | 316,209 |
| d3 b20 | **up** | **7.267** | **92** | **-37** | 33 / 9 | 25.8 s | **2.86x** | 219,367 |

* **The USER prunes are better AND cheaper:** net -37 game-turns at each depth (33 games faster, 9 slower), 16 more
  wins by T8, CPU -18% (d5) / -14% (d3), units -29% / -31%. d3 and d5 again play the same games (the changed-game lists
  are identical).
* **Isolation (d5):** the four card prunes: net -31, CPU -8%. The hold rule (C) on top: net -2 more, CPU a further -10%
  (the largest single cost cut). Heath-first + one land per type (A + B) on top: net -4 more, CPU -1%.
* **Gate: d5 3.18x, d3 2.86x Hinata.** d3 is under 3x; d5 is still above. On ab8 + ab9's seeds the previous default
  read 3.58x / 3.07x; this seed block reads the previous default at 3.90x / 3.31x, so the block is ~9% heavier than
  ab8 + ab9 (the cell mean is set by a few mulligan-to-five games). The same relative cut on ab8 + ab9 would be ~2.9x
  at d5, but that is an inference, not a measurement.
* **Slower games (d5, `up` vs `pre`):** g0 5->6, g23 5->6, g29 7->8, g48 4->5, g59 5->7, g70 7->8, g91 6->8, g109
  5->6, g114 8->9. Recovery replays at b100 / b200: `perf3/rec/` (below). ab8 g30's mechanism (above) is the
  last-Sprout prune changing a T1 root valuation.

**Recovery of the 9 slower d5 games (`perf3/rec/`, single jobs at b100 and b200, both arms):**

| game | b20 up / pre | b100 up / pre | b200 up / pre | verdict |
|---|---|---|---|---|
| g0 | 6 / 5 | 6 / 6 | 5 / 6 | recovers at b200 |
| g23 | 6 / 5 | 6 / 5 | 5 / 8 | recovers at b200 |
| g48 | 5 / 4 | 5 / 4 | 4 / 4 | recovers at b200 |
| g91 | 8 / 6 | 6 / 6 | 6 / 9 | recovers at b100 |
| g109 | 6 / 5 | 5 / 5 | 5 / 5 | recovers at b100 |
| g114 | 9 / 8 | 9 / 8 | 8 / 8 | recovers at b200 |
| **g29** | 8 / 7 | 8 / 7 | 8 / 7 | **does not recover** |
| **g70** | 8 / 7 | 8 / 7 | 8 / 7 | **does not recover** |
| **g59** | 7 / 5 | 7 / 5 | 7 / 7 | **does not recover** to T5 |

Six of nine recover (budget order). g29, g70 and g59 lose a turn at every budget tried: a line one of the prunes removes
(they are lossy by design; the USER's prunes stay ON unless the USER says otherwise). Their mechanisms are NOT yet
named: the next step is the per-prune isolation used for ab8 g30 (one flag on at a time) and a game-log diff at the
first divergent turn. ab8 g30 (above) is the one named so far: the last-Sprout prune moving a T1 root valuation.

### State after part 3, and what next

* Shipped default now: **d5 3.18x, d3 2.86x Hinata** on 120 fresh seeds (g1). d5 is still above 3x by ~6%.
* Next steps, in order: (1) name the mechanisms of g29 / g70 / g59 and bring them to the USER with the prune each
  traces to; (2) a Profile run of the new default (the interning removed the top Buyback-only hotspot; re-profile before
  caching KeepKeys per state); (3) the USER proposals above, the convoke one first (18% of rollout units); (4) the
  full scenario suite and smoke (THREADS=6) for the engine hook `DropsPlainBuybackCast` before landing.

## PERF, part 4 (2026-12-13/14, Claude perf agent)

Scratch: `build/scratch/buyback/perf4/` (`iso/` per-prune isolation, `logs/` logged single games, `tools/glog.py` the
log differ, `prof/` the Profile run). Six threads (or two lane slots) throughout. Binary `b1df9e3fe` (= the g1 gate's).

### The three d5 games slower at every budget (perf3/g1 g29, g70, g59): which prune, and what it removed

Method (`perf4/iso/`, one pooled batch, 48 jobs, d5 b20, the g1 seeds 14000+g): per game the old default (`pre`, all
seven USER prunes of 2026-12-13 off), the new default (`up`, all on), each prune ALONE on (`only_*`), and each prune
alone OFF (`minus_*`); then the named arms re-run as single games with `--log-dir` (`perf4/logs/`, same digests and win
turns as the batch) and diffed turn by turn.

| game | pre / up | the prune it traces to (isolation) | what changed (log diff) | a removed winning line? |
|---|---|---|---|---|
| **g29** | 7 / 8 | `MTG_BUYBACK_ANVIL_INSTANT_ONLY`: `up` minus it = 7 (the pre win turn); it alone, with the last-Sprout prune off, = 9 | T2, hand Heath, Delta, Island, Anvil, Anvil, Sprout (the last one): the T7 line casts **Semblance Anvil imprinting the spare Anvil** (an artifact imprint): Memory Crystal then costs {1} (T4) and the third Anvil {1} (T6, imprinting Whispers), and T6 makes 12 Sprouts. Under the prune T2 casts nothing (the only instant is the last Sprout, so no Anvil; the plain last Sprout is pruned too), and no Anvil is ever cast (T7 spends its one instant, Whispers, as a draw) | **YES** -- the T2 Anvil-on-Anvil cast is exactly what the USER rule removes |
| **g70** | 7 / 8 | `MTG_BUYBACK_HEATH_FIRST` (rule A; `LAND_TYPES` carries A inside its fetch pick): either alone = 8, `up` minus both = 7 | The two arms differ from the T1 ROOT (pre: Delta, Brainstorm; pruned: Delta, Sprawl), where the prune cannot fire (no Heath in hand). The pre line's only pruned action is T2's Delta while Heath is in hand and a Pool is in the library; both fetches take a Breeding Pool there, so the Heath version of that turn reaches the same board but for which fetch stays in hand until T3 | **No**: a valuation change at the T1 root (the prune fires inside the rollouts that price it). The pre line's one pruned action has an exact twin: Heath on T2 takes the same Breeding Pool, the crack shuffles at the same ordinal, and `Library::ShuffleByKey` orders each card by (seed, card number), so the library is identical; T3's other fetch then takes the next Pool either way. From the end of T3 the twin's state equals the pre line's, so the line is still reachable; the search just does not choose it at T1 |
| **g59** | 5 / 7 | three prunes each move it: `LAST_SPROUT_BUYBACK` alone 8, `NO_CAPSIZE` alone 6, `ANVIL_INSTANT_ONLY` alone 6 (same digest as Capsize alone) | Every arm diverges at the T1 ROOT (pre: Heath and hold Brainstorm; last-Sprout: Heath, Brainstorm; Capsize or Anvil: no land at all, Whispers discarded). Every action of the pre T5 line stays legal under each prune (its plain Sprout casts hold a second Sprout; its Anvil imprints Brainstorm; it casts no Capsize) | **No**: a T1 root valuation change in all three, the ab8 g30 mechanism. And the pre T5 is itself budget-local: `pre` at b200 is T7 too (perf3/rec), so at b200 the two arms tie |

So of the three, **only g29 is a line a USER prune removes**; g70 and g59 are root valuations moved by the rollout
policy (the prunes apply inside rollouts too), as for ab8 g30.

**Proposed amendment for the USER (NOT implemented; `MTG_BUYBACK_ANVIL_INSTANT_ONLY` stays as ruled):** g29 is the
shape the rule's wording excludes: with two Anvils and no instant to spare, Anvil imprinting the other Anvil makes
every later artifact two cheaper (Memory Crystal {1}, a third Anvil {1}), and the turn it is cast had nothing else to
do. A narrow exception would be: *an Anvil may imprint a spare Semblance Anvil when the hand holds no imprintable
instant* (still never Crystal, never blank). It re-opens one cast in hands with two Anvils only. Whether that is worth
offering is the USER's call; the USER's ruling was *"No, it should not be cast unless it can imprint an instant. Then
you don't need that silly bouncing or useless anvils."*

### Profile of the new default (`perf4/prof/`: Profile build of `b1df9e3fe`, perf cpu-clock 99 Hz with DWARF stacks, the 2nd- to 5th-heaviest g1 `up` d5 games g11 / g14 / g100 / g31 (147-178 s each; g106 at 445 s left out for size) in one 2-thread batch, digests and units identical to g1)

The profile is now FLAT and almost entirely generic engine work: the top self entries are `CollectActions` 4.6%,
`BuildSimKeyBase` 2.9%, `operator new` 2.6%, `ApplyPlanDirectBody` (three clones) 4.7%, the `GameState` copy 1.5%;
inclusive, plan application 37%, the lookahead 20%, the mana payer (`TapForCostShared`) 9.0%, plan enumeration 9.7%,
`SimulateToEnd` 7.1%, combat 3.2%. Every Buyback-only function together is ~2.5% inclusive:

| Buyback-only function | inclusive | self |
|---|---:|---:|
| `BuybackProvider::OffersPaidBuyback` (the lethal-next-attack projection, a `Permanent` copy per own permanent) | 1.32% | 0.19% |
| `buybackbuckets::KeepKeys` (was 9.2% before the names were interned) | **0.62%** | 0.19% |
| `BuybackProvider::PutBackRanking` | 0.37% | -- |
| `BuybackProvider::CantripPlanOf`, `DropsPlainBuybackCast`, `OffersCastNow`, `BuybackSpellCost` | < 0.2% each | |

* **KeepKeys is no longer hot (0.62%), so the per-state memo was NOT built**: a memo key must read the same hand,
  battlefield and library fields KeepKeys reads, so it could save at most a fraction of 0.6%.
* **`OffersPaidBuyback`**: the per-permanent copy-construct is replaced by a thread-local scratch assigned per
  creature, and a non-creature that is not animated is skipped before the copy (it is `CanAttackFull`'s first test, on
  fields the projection never changes). Byte-identical by construction; proved below.
* **What this means for the gate:** the Buyback-only per-node overhead is exhausted (~2.5% left in total). What is left
  of the d5 ratio is the AMOUNT of generic search the deck's branching creates, so the remaining levers are branching
  ones: the USER proposals in part 3 (the convoke one is 18% of rollout units) and any sound fold.
* **Identity proof** (`perf4/id/`): 12 fresh d5 b20 games (seeds 16100+g), the `b1df9e3fe` binary and the new one
  side by side (3 threads each): **12 / 12 identical digests and units**. CPU on those games 184.8 s -> 170.4 s, but the
  per-game ratios scatter 0.72-1.19 on the shared box, so the real saving is the profile's bound (<= ~1.3%), not -8%.
  Commit `a61010cdd`.

### Sound identity folds (task 3): none found this round

The part-3 census (`perf3/cen`, `[idproj]`) was re-read for exact duplicates among each search root's candidates: 359
of 8,716 root candidates print the same fields as an earlier sibling. They are not identities: they differ in what the
trace line does not print, the Exploration second drop and its breakpoint slot (`bp=0/1` under slot 1<<20 and again
under 1<<21) and the Karoo return choice, and they are cheap (memo hits, 1 unit each in the traced roots). The Karoo
return already folds identical lands (`BounceSearchCandidates`: same name, tapped state and counters), and g70 above
shows Heath-vs-Delta-to-the-same-Pool is already folded by the USER's rule A. Nothing was built.

### The gate on new fresh seeds (`perf4/g2/`: binary `a61010cdd`, the shipped default; seeds 18000+g never used before, 200 games per cell, d5 b20 and d3 b20 on the same seeds, max_turns 8; Hinata b30 with its profile on the same seeds; ONE batch, 800 jobs, six workers)

| Cell | Avg turn | Wins by T8 | CPU/game | Hinata CPU/game | **x Hinata** | 90% bootstrap CI | Units/game | median / max game |
|---|---:|---:|---:|---:|---:|---|---:|---|
| d5 b20 | 7.120 | 157 / 200 | 25.8 s | 9.11 s | **2.83x** | 2.34-3.48 | 209,258 | 14.2 s / 186 s |
| d3 b20 | 7.120 | 156 / 200 | 24.8 s | 8.58 s | **2.90x** | 2.37-3.59 | 190,732 | 14.1 s / 146 s |

* **Both searched cells are under 3x on this block** (d5 2.83x, d3 2.90x). Read with
  `python3 build/scratch/buyback/ana.py perf4/g2/out.txt`.
* **The block matters as much as the code.** The same default on g1's block (seeds 14000+g, 120 games, binary
  `b1df9e3fe`) read 3.18x / 2.86x; g1's block was already ~9% heavier than ab8 + ab9's. The cell mean is carried by
  the tail (top 10 games = 26% of d5 CPU here, 49% in g1, where one game took 445 s). The CI above is wide for the
  same reason. Pooling g1 + g2 (320 games, the two binaries differ by <= ~1.3% CPU) gives **d5 2.96x, d3 2.88x**.
* So the honest reading is: the shipped default sits AT about 3x, inside the noise of a 120-200 game block, at d5
  and d3 alike. The remaining Buyback-only per-node cost is ~2.5% (profile above); any further real cut has to come
  from branching, i.e. the USER proposals (part 3) and g29's amendment (above).

### Validation and state after part 4

* Scenarios on `a61010cdd` (`perf4/scen/`): the 49 `buyback_*` fixtures pass; the full suite (`SCEN_JOBS=6 bash
  test/scenarios.sh`) **776 passed, 0 failed**.
* Commits (local on `buyback-analysis`, for the parent to land): `0e22077c7`, `cd503a028` (ledger: the three games),
  `a61010cdd` (the byte-identical `OffersPaidBuyback` change + profile notes), and this section.
* Gate on fresh seeds 18000+g: **d5 2.83x, d3 2.90x Hinata** (pooled with g1: 2.96x / 2.88x).
* **For the USER:** (1) g29's amendment to the Anvil rule (above): allow Anvil to imprint a spare Anvil when no
  imprintable instant is in hand? (2) the part-3 proposals (convoke free bodies first, no third reducer, Exploration
  with no land, Karoo return rule) remain the only levers left that cut real work; the Buyback-only per-node cost is
  down to ~2.5%.
* Next steps if the USER wants a margin under 3x rather than a reading at 3x: the convoke proposal first (18% of rollout
  units), measured as a held-out A/B with recovery at b100/b200, then a larger pooled gate (the 120-200 game blocks
  swing ~10% on their tails).

## PERF, part 5: the USER's branching proposals, built DEFAULT OFF and measured (2026-12-14, Claude perf agent)

Scratch: `build/scratch/buyback/perf5/` (`id/` default-off identity, `g3/` the pooled gate, `rec/` slower-game
recoveries). Six threads throughout. Each proposal is its own heurarm slot read with `EnvOn` (DEFAULT OFF), lives in
`BuybackProvider` only (restrict, never pick), and is inert in human play and under `MTG_UNPRUNED`. None is turned on:
**which (if any) ships is the USER's call.** Commit `24da6393b`.

| # | Flag | What autonomous search no longer does (the agent's reading; the USER may correct it) |
|---|---|---|
| 1 | `MTG_BUYBACK_CONVOKE_FREE_FIRST` | offer a Sprout Swarm convoke arm that leaves a FREE body untapped while the bill could still take it. Free = cannot attack this turn: summoning-sick or power 0 (`ClassifyConvokeBodiesEx`'s free lists), or ANY untapped body once combat is over. Arms that go further and tap would-be attackers (the real trade) all stay; with no free body the no-convoke cast stays. Engine side: one new hook, `DecisionProvider::OffersConvokeArm` (default true), asked per (green, other) arm in CollectActions' noncreature convoke pass, the no-convoke base being arm (0, 0) |
| 2 | `MTG_BUYBACK_NO_SPARE_REDUCER` | cast Memory Crystal or Semblance Anvil while Sprout Swarm's paid-buyback bill (`BuybackSpellCost` on the current board) has no generic left, i.e. is already {G} (Crystal + an instant-imprinted Anvil, or two such Anvils). It still forgoes the extra discount on Whispers of the Muse's buyback {5}; the proposal accepts that |
| 3 | `MTG_BUYBACK_EXPLORATION_NEEDS_LAND` | cast Exploration while the hand holds no land |
| 4 | `MTG_BUYBACK_KAROO_RULE` | search Simic Growth Chamber's return. **The rule:** return the front of the bounce order (`BounceLandCandidates`, the same pick the d0 runner and the playout beyond the horizon already make): never another Chamber and never the Forest under a Utopia Sprawl; a land already tapped for mana this turn (or an untapped one that floats its mana in response) before one still holding mana; one that re-enters untapped; the USER's 2026-10-08 bounce-rule pick (spent, re-enters untapped, its colours still made by a kept land) first whenever one qualifies; else the oldest such land |
| 5 | `MTG_BUYBACK_ANVIL_SPARE_ANVIL` | (an AMENDMENT, it adds rather than removes) with no imprintable instant in hand, cast Semblance Anvil imprinting a SPARE Semblance Anvil (never a Crystal, never blank). The copy twin ("cast #a imprinting #b" / "cast #b imprinting #a", the same line under different card numbers, which the engine's copy fold does not see) is folded to the lowest-numbered cast copy |

Fixtures: `buyback_convoke_free_first_on` (2 variants: both sick Saprolings tapped, plain and bought back) /
`_off` (6), `buyback_exploration_needs_land_on` / `_off`, `buyback_anvil_spare_anvil_on` (1 variant) / `_off` (the
USER's rule: not cast). Proposals 2 and 4 have no fixture: the scenario harness cannot place an imprinted Anvil, and the
Karoo return has no single-line validation form; their effect is read off the gate's changed-game counts below.

### Default-off identity (`perf5/id/`)

The part-5 binary with every new flag at its default and the part-4 binary (`a61010cdd`) side by side on 12 fresh d5
b20 games (seeds 16200+g, 3 threads each): **12 / 12 identical digests and units.** The new engine hook's default and
every off path are byte-identical. All 54 `buyback_*` fixtures pass.

### The pooled held-out gate `g3` (binary `24da6393b`; seeds 22000+g never used before, 200 games per arm per cell, d5 b20 and d3 b20 on the same seeds, max_turns 8; Hinata b30 with its profile on the same seeds; ONE batch, 3,248 jobs, six workers, about 3 h)

Arms: `base` = the shipped default; `cv` / `nr` / `ex` / `ka` / `an` = proposals 1-5 each alone on top of it; `all4` =
1-4 together. "Paired" CPU is against `base` on the same 200 games. Read with
`python3 build/scratch/buyback/perf5/g3/rep.py build/scratch/buyback/perf5/g3/out.txt` (full output in
`perf5/g3/report.txt`). Hinata: 8.69 s (d5) / 7.26 s (d3) per game.

| Cell | Arm | Avg turn | Wins by T8 | CPU/game (paired vs base) | **x Hinata** | Net game-turns vs base | Better / worse | Same digest as base | Units/game |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d5 b20 | base | 6.940 | 163 | 21.9 s | **2.52x** | -- | -- | 200 | 204,707 |
| d5 b20 | cv (1) | 6.930 | 163 | 22.6 s (+3.2%) | 2.60x | -2 | 3 / 1 | 188 | 203,467 |
| d5 b20 | nr (2) | 6.955 | 162 | 21.1 s (-3.5%) | 2.43x | +3 | 0 / 2 | 176 | 202,682 |
| d5 b20 | ex (3) | 6.925 | 163 | 21.6 s (-1.1%) | 2.49x | -3 | 3 / 0 | 180 | 204,861 |
| d5 b20 | ka (4) | 6.935 | 163 | 21.2 s (-2.9%) | 2.44x | -1 | 1 / 0 | 195 | 200,763 |
| d5 b20 | an (5) | 6.940 | 162 | 21.6 s (-1.2%) | 2.49x | 0 | 1 / 2 | 190 | 204,677 |
| d5 b20 | all4 (1-4) | 6.930 | 162 | 21.2 s (-3.0%) | 2.44x | -2 | 6 / 3 | 146 | 200,639 |
| d3 b20 | base | 6.940 | 163 | 20.6 s | **2.83x** | -- | -- | 200 | 191,240 |
| d3 b20 | cv (1) | 6.930 | 163 | 20.9 s (+1.7%) | 2.88x | -2 | 3 / 1 | 188 | 190,545 |
| d3 b20 | nr (2) | 6.955 | 162 | 20.1 s (-2.2%) | 2.77x | +3 | 0 / 2 | 176 | 189,618 |
| d3 b20 | ex (3) | 6.925 | 163 | 20.9 s (+1.6%) | 2.88x | -3 | 3 / 0 | 180 | 191,364 |
| d3 b20 | ka (4) | 6.935 | 163 | 20.2 s (-1.5%) | 2.79x | -1 | 1 / 0 | 195 | 188,203 |
| d3 b20 | an (5) | 6.940 | 162 | 20.4 s (-0.7%) | 2.81x | 0 | 1 / 2 | 190 | 192,012 |
| d3 b20 | all4 (1-4) | 6.930 | 162 | 20.1 s (-2.2%) | 2.77x | -2 | 6 / 3 | 146 | 188,636 |

* **None of the five moves the cost materially.** Every arm is within +3.2% / -3.5% CPU of `base`, units/game within
  2%, and the sign of the CPU change is not even consistent between d5 and d3 for `cv` and `ex`. At b20 the search is
  budget-bound: a pruned branch frees units that the same budget spends elsewhere, so wall barely moves (the
  collapse-wasted-search rule's expected shape). The census shares behind the proposals (convoke split 18%, reducers 9%,
  Exploration 2.3%, Karoo 2.5%) were shares of units SPENT on candidates carrying those tags, not units a prune could
  remove: most convoke candidates already tap every free body, or tap would-be attackers (which proposal 1 keeps).
* **Quality is a wash.** Net game-turns over 200 games: cv -2, nr +3, ex -3, ka -1, an 0, all4 -2; wins by T8 move by
  at most one game. d3 and d5 again play the same games (identical changed-game lists).
* **This block is light:** the default reads 2.52x (d5) / 2.83x (d3) Hinata here, against 2.83x / 2.90x on g2's block
  (18000+g) and 3.18x / 2.86x on g1's (14000+g). Pooling all three blocks (520 games: g1 120 + g2 200 + g3 200) puts
  the shipped default at about 2.8x at both depths; the tail decides each block.
* **Candidate 1 is NOT a proven identity.** d2 `--budget-ms 0`, 24 games (seeds 22500+g, pooled into the gate batch):
  **22 / 24 identical digests, 24 / 24 the same win turn**, CPU -3.0%. g13 (T7 both) and g16 (T8 both) play different
  lines at unlimited budget. So it stays lossy and DEFAULT OFF; it has not been shown to remove a winning line either.

**Slower games** (identical at d5 and d3):

| Arm | Game (seed 22000+g, gi g) | b20 base -> arm |
|---|---|---|
| cv | g171 | 8 -> 9 |
| nr | g77 | 7 -> 9 |
| nr | g146 | 5 -> 6 |
| an | g17 | 7 -> 8 |
| an | g118 | 8 -> 9 |
| all4 | g77, g146, g171 | the `nr` and `cv` games above (nothing new) |

`ex` and `ka` have no slower game.

**Recovery of the slower games** (`perf5/rec/`: single jobs, base vs the lever's arm, the gate's seeds and game
indices; d5 b100 / b200 in one batch, then d8 `--budget-ms 0` in another, `perf5/rec/outB.txt`; that batch was
stopped (rc 143) after four of its eight jobs finished, so g171 and g17 have no d8 b0 row; both already recover at a
finite budget):

| Arm | Game | b20 base / arm | b100 base / arm | b200 base / arm | d8 b0 base / arm | Verdict |
|---|---|---|---|---|---|---|
| cv | g171 | 8 / 9 | 9 / 9 | 8 / 8 | not finished | recovers at b200 (budget order) |
| nr | g77 | 7 / 9 | 7 / 9 | 7 / 9 | 7 / 7 | recovers only at d8 b0 (2.7x the base's CPU there); slower at every finite budget tried |
| nr | g146 | 5 / 6 | 5 / 6 | 5 / 6 | 5 / 5 | recovers at d8 b0 only |
| an | g17 | 7 / 8 | 8 / 8 | 8 / 8 | not finished | recovers at b100 (the base's T7 is budget luck: base is T8 at b100 and b200) |
| an | g118 | 8 / 9 | 8 / 9 | 8 / 9 | 8 / 8 | recovers only at d8 b0 (1.9x the base's CPU there); slower at every finite budget tried |

### Recommendations (the USER decides; nothing is turned on)

1. **Convoke free bodies first (`MTG_BUYBACK_CONVOKE_FREE_FIRST`): do not adopt as a cost lever.** It does not cut CPU
   (+3.2% d5 / +1.7% d3, units -0.6%), quality is net -2 over 200 games (3 better / 1 worse; the worse game g171
   recovers at b200), and at d2 b0 it changes 2 of 24 lines (same win turns), so it is not a proven fold. It is the
   most defensible of the five on deck knowledge (a sick Saproling has nothing else to do this turn), so if the USER
   wants it for search legibility it is harmless; it buys no gate margin.
2. **No spare reducer (`MTG_BUYBACK_NO_SPARE_REDUCER`): do not adopt.** The only arm that is worse on quality (net +3,
   0 better / 2 worse), and g77 (T7 -> T9) stays slower at b100 and b200 (it recovers only at d8 b0). CPU -3.5% d5 / -2.2% d3. Most likely
   mechanism (not yet traced): the extra Crystal / Anvil the rule refuses still cheapens Whispers of the Muse's
   buyback {5}, i.e. the draw engine, which the proposal treated as worthless.
3. **Exploration needs a land in hand (`MTG_BUYBACK_EXPLORATION_NEEDS_LAND`): neutral-to-good, no cost effect.** Net -3
   (3 better, 0 worse), CPU -1.1% d5 / +1.6% d3. Adoptable on quality grounds if the USER wants it; it does not move the
   gate.
4. **Karoo return by the bounce order's front (`MTG_BUYBACK_KAROO_RULE`): neutral-to-good, small cost cut.** Net -1
   (1 better, 0 worse), CPU -2.9% d5 / -1.5% d3, units -1.9% / -1.6%; 195 of 200 games unchanged. Adoptable; it is the
   cleanest of the four. The rule it uses is stated in the table above (the d0 runner's own pick).
5. **The Anvil-on-Anvil amendment (`MTG_BUYBACK_ANVIL_SPARE_ANVIL`): do not adopt.** It was proposed because perf3/g1 g29
   won T7 with it vs T8 without. On these 200 fresh seeds it is net 0 (1 better / 2 worse), and g118 (T8 -> T9)
   stays slower at b100 / b200 (it recovers only at d8 b0). The USER's rule ("No, it should not be cast unless it can imprint an instant") measures
   no worse than the amendment on held-out games, so the rule stands as ruled.
6. **All of 1-4 together:** net -2 (6 better / 3 worse, the three worse games being the `nr` and `cv` ones), CPU -3.0%
   d5 / -2.2% d3. Without `nr`, the combination's worse games reduce to g171, which recovers.

**State of the gate:** the shipped default reads **2.52x (d5) / 2.83x (d3) Hinata** on this block, and about 2.8x at
both depths pooled over g1 + g2 + g3 (520 games). The branching proposals do not change that by more than ~3%: the d5
cost at b20 is budget-bound search, and pruning a branch hands its units to the rest of the tree. The budget-0 rows
show the work each prune removes (cv: -3.0% CPU at d2 b0), but at b20 that work is re-spent, not saved.

Commits: `24da6393b` (the five levers, the hook, fixtures) and this section.

## PERF, part 6: USER rulings of 2026-12-14 (Claude perf agent)

Scratch: `build/scratch/buyback/perf6/` (`id/` identity, `g/` the gate, `rec/` slower-game recoveries, `fx/` fixture
drafts). Six gate workers; small jobs in the box lane (2 slots).

### The rulings (verbatim)

On the part-5 candidates: *"1. I would probably turn on 4. I don't think this deck cares about the convoke decision
much as long as it isn't searched, but your rule in 1 is fine if you want to make it. I would not do 5 as that just
seems bad. What is that used for? Playing mutliple cost reducers in one turn later is possible, but this seems really
weak. Maybe in a hand with 2 extra anvils (beyond the anvil + Memory Crystal you need to go off) I could see doing
this, but it's so rare it's not really worth considering. In any other hand it would be clairvoyance at best."*

On the blank-Anvil hole (below): *"Yeah, I see. That is definitely not something we care about. Let's disable any
non-instant imprint and the cast of Semblance Anvil when we have none."*

### What changed

| Lever | Before | Now |
|---|---|---|
| `MTG_BUYBACK_KAROO_RULE` (4) | default off | **DEFAULT ON** (`EnvOn(..., true)`; `=0` searches the Chamber's return again) |
| `MTG_BUYBACK_CONVOKE_FREE_FIRST` (1) | default off | **DEFAULT ON** (`=0` restores every convoke arm); `DecisionProvider::OffersConvokeArm` stays |
| `MTG_BUYBACK_ANVIL_SPARE_ANVIL` (5) | default off | **deleted** (code, heurarm slot, `_on` fixture). Its `_off` fixture is kept as `buyback_anvil_instant_only_two_anvils`: it pins the USER's instant-only rule with a spare Anvil in hand |
| `MTG_BUYBACK_NO_SPARE_REDUCER` (2) | default off | **deleted** (the agent's own proposal; measured worse, g77 T7 -> T9 at every budget tried) |
| `MTG_BUYBACK_EXPLORATION_NEEDS_LAND` (3) | default off | unchanged, default off (no USER ruling yet) |
| Two Anvils on one imprint card | allowed (blank Anvil) | **rejected** (`SubsetOverclaimsAnvilImprints`), see below |

Fixtures: `buyback_convoke_free_first_off` now sets the flag to `0` explicitly; `_on` relies on the default.

**Why candidate 5 is bad (the parent's trace of g118, seed 22118 gi 118).** The hand holds only TWO Anvils. With
candidate 5 the T3 Anvil imprints the second Anvil, so when Capsize is drawn on T7 there is no Anvil left to imprint an
instant; the {G} Sprout loop slips to T8 and the win to T9. The base holds both Anvils and on T7 loops 15 Sprouts at
{G} (an Anvil imprinting Capsize + Memory Crystal), winning T8. g29, the game candidate 5 won (perf3/g1), had THREE
Anvils: the USER's "2 extra anvils" case.

### The blank-Anvil hole (found by the parent in the same g118 base game) and its fix

On T7 the base arm's MAIN_1 cast BOTH Anvils ({3} each) from hand Anvil #34, Anvil #36, Chamber #40, Sprout #47 (the
last), Capsize #15. Afterwards the hand was [Forest #18, Sprout #47] and only Capsize had been exiled: one Anvil
entered imprinting NOTHING. Mechanism (confirmed): a plan's casts are enumerated on the PRE-plan hand, so both Anvil
casts passed the "instant in hand" gate and both carried `chosen_x` = Capsize #15. On apply the first exiled it, and the
second's resolution (`SpellEffects.h`, the `anvil_imprint_nonland` block) found no #15 in hand and silently entered
blank. The scratch payability walk (`SeqWalkFixedOrder`) never removes the imprinted card from its hand, so it could
not see the conflict either. The pre-fix binary offers the two-Anvil plan on a one-Capsize board (menu row
`cast: Semblance Anvil, Semblance Anvil`).

Fix (engine-general, sound; only Semblance Anvil carries `anvil_imprint_nonland`, and only Buyback plays it):
* `SubsetOverclaimsAnvilImprints` (TurnSolver, both plan walkers in lockstep, behind a `SubsetFilterPre` bit raised
  only with two or more Anvil imprint candidates): a subset is rejected when its Anvil casts imprint one card NAME more
  times than the hand holds that name, or name a card not in hand. The plan without the surplus Anvil is enumerated
  anyway, so nothing findable is lost.
* The resolution takes another copy of the same name when the planned number has already left the hand (an earlier
  Anvil of the plan imprinted it), so two Anvils on two Capsizes stay a fully imprinted plan rather than a blank one.
* Fixtures `buyback_anvil_two_anvils_one_instant` (no two-Anvil plan offered) and `..._two_instants` (still offered).

### Validation

* **Identity of the rulings change alone** (`perf6/id/`, binary `0ab379dc7` = the rulings without the Anvil fix, with
  `MTG_BUYBACK_KAROO_RULE=0 MTG_BUYBACK_CONVOKE_FREE_FIRST=0` as per-job flags): 12 d5 b20 games of perf5/g3's
  `bb_base` (seeds 22000+g; g0, 3, 62, 71, 77, 81, 86, 118, 149, 167, 171, 175, the games the cv or ka arms changed in
  g3): **12 / 12 identical digests and units.** The deletions and the new defaults are the only play change of that
  commit.
* **Full scenario suite** on `c27d8ce91` (rulings + Anvil fix): **783 passed, 0 failed** (782 - the deleted `_on`
  fixture + the two new Anvil fixtures).
* **Ground truth:** Buyback is not in the regression suite (`regression.sh --smoke --deck=Buyback` and `--deck=Buyback`
  regression both exit 2, "matched no cases"), so there is no Buyback GT to accept. No suite deck can move: every change
  is in `BuybackProvider` or gated on `anvil_imprint_nonland`.
* **Part-5 d8 b0 recoveries** (`perf5/rec/outB.txt`; the batch was stopped by the parent so this gate could start):
  g77 base 7 / no-spare-reducer 7 (recovers at d8 b0), g118 base 8 / spare-Anvil 8 (recovers at d8 b0). The g171
  (convoke) and g17 (spare-Anvil) d8 b0 replays were cancelled as superseded: spare-Anvil is deleted by the USER, and
  g171 already recovers at b200.

### The gate on the new default (`perf6/g/`, binary `c27d8ce91`; perf5/g3's seeds 22000+g, 200 games per cell, d5 b20 and d3 b20, max_turns 8; Hinata b30 with its profile on the same seeds in the SAME batch; 1,000 jobs, six workers)

"Old default" is perf5/g3's `bb_base` (same seeds, same job shape, binary `24da6393b`); its x Hinata uses g3's own
Hinata rows. Read with `python3 build/scratch/buyback/perf6/g/rep.py build/scratch/buyback/perf6/g/out.txt
build/scratch/buyback/perf5/g3/out.txt` (output in `perf6/g/report.txt`).

| Cell | Arm | Avg turn | Wins by T8 | CPU/game | **x Hinata** (same batch) | Net game-turns vs old | Better / worse | Same digest as old | Units/game |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d5 b20 | old default | 6.940 | 163 | 21.9 s | 2.52x | -- | -- | -- | 204,707 |
| d5 b20 | **new default** | 6.930 | 163 | 24.8 s | **2.82x** | **-2** | 3 / 1 | 182 | 199,533 |
| d3 b20 | old default | 6.940 | 163 | 20.6 s | 2.83x | -- | -- | -- | 191,240 |
| d3 b20 | **new default** | 6.930 | 163 | 23.1 s | **2.79x** | **-2** | 3 / 1 | 182 | 187,519 |

* **Quality: net -2 game-turns at both depths** (faster g3 8->7, g62 9->8, g149 7->6; slower g171 8->9), the sum of the
  `cv` and `ka` arms of part 5. d3 and d5 again play the same changed games.
* **The Anvil fix alone** (`bb_fixonly_d5`: the fix with KAROO / CONVOKE pinned off, same batch) moves 4 of 200 d5
  digests, all at the same win turn: g17 7->7, g83 9->9, g115 9->9, g118 8->8 (g118's blank Anvil is gone; it still
  wins T8).
* **CPU across runs is not comparable on this box.** The 196 games the fix alone leaves byte-identical (units ratio
  0.999) cost **+8.0% CPU** in this batch against g3, and Hinata's identical games +1.2% (d5) / +13.7% (d3): the host
  was shared with another container's load throughout. Read cost only within a batch, i.e. the x Hinata column. Within
  this batch the new default costs **+5.1% CPU against the fix-only arm at d5 while doing 2.4% fewer units**, which
  points at a per-node cost in the convoke hook: `BuybackProvider::OffersConvokeArm` reclassifies the convoke bodies
  (`ClassifyConvokeBodiesEx`) once per (green, other) ARM rather than once per cast. Hoisting it is a byte-identical
  follow-up (not done here).
* **Gate state:** 2.82x (d5) / 2.79x (d3) Hinata on this block, under 3x at both depths; the old default read 2.52x /
  2.83x on the same block, so the new default is about level with it once the d5 cross-run drift is allowed for.

**Slower game and recovery** (`perf6/rec/`: single jobs, old default = the g3 binary, new default = the gate binary,
d5, the gate's seed and game index):

| Game | b20 old / new | b100 old / new | b200 old / new | Verdict |
|---|---|---|---|---|
| g171 (seed 22171, gi 171; d5 and d3) | 8 / 9 | 9 / 9 | 8 / 8 | recovers at b200; the new default plays the old default's exact game at b100 and at b200 (identical digests) |

### Commits

`0ab379dc7` (the rulings: KAROO / CONVOKE default ON, spare-Anvil and no-spare-reducer deleted), `c27d8ce91` (the Anvil
fix + fixtures), and this section. Local on `buyback-p6`; the parent lands.

## Regression suite entry (2026-12-15, Claude): official gate FAIL at 3.23x Hinata, NOT added

Scratch: `build/scratch/buyback/suite/` (`hoist/` identity + CPU, `bs/` backstop screen, `cost/` the gate). Kept on the
host drive: `logs/buyback/suite-rows.patch` (the drafted rows, ready to re-apply), `suite-cost-gate.log`,
`batch.log` and `regression_result_regression.txt` of the gate run, `suite-cost-2026-12-15.diff` (the
`test/suite_cost.json` entries the gate wrote, reverted with the rows).

### Convoke classification hoisted (byte-identical), `a40770285`

`DecisionProvider::OffersConvokeArm` now takes the cast's `ConvokeClasses`, which CollectActions' noncreature convoke
pass already computes once per cast under the same rules; `BuybackProvider` no longer re-runs
`ClassifyConvokeBodiesEx` per (green, other) arm. Identity: 60 games (perf6 `bb_new` shape, seeds 22000+g, d5 g0-39 and
d3 g0-19, b20, max_turns 8) give **60 / 60 identical digests and units** against the perf6/g binary, run concurrently
(3 + 3 threads, same manifest), and against `perf6/g/out.txt`. CPU new / old in that run: **d5 0.981, d3 1.036, all
0.995**, which is inside the noise. The reclassification does not account for part 6's "+5.1% CPU at 2.4% fewer
units" reading. That reading was cross-arm within one batch, where the fix-only arm ran with different flags, so the
per-node cost, if real, is somewhere else in the convoke-on path.

### Rows drafted (NOT committed: the gate failed)

The Donate / Keep Mana pre-artifact ENTRY shape at the deck's play setting (no `value_play` block, so the play rows are
d5 b20): smoke `0 1001 1000`, `3 1001 10 b10`, `5 1001 40 b20`, `buyback2hg 5 1001 20 b20` (smoke-only 2HG canary,
as the skill prescribes for a deck with no opponent-scaling card); regression `0 2002 1000`, `3 2002 15 b10`,
`5 2002 60 b20`, `5 3003 60 b20`; overnight ENTRY `0` x4 seeds x2000, `3 4004 25 b10`, `5 4004..7007 300 b20`.

**Unbudgeted backstop screen** (`bs/`): 28 blocks (30001..30541 step 20) x 3 games x d3 + d5, budget 0,
`abandon_units 2000000`, `MTG_SLOW_GAME_MS=5000`. Budget-0 play is **degenerate on this deck: 87 of 168 games hit
the 2M-unit cap**, and a finishing game costs up to ~320 core-s. gi0 finishes at both depths only in blocks 30081,
30241, 30301, 30361, 30381 and 30501. 30361 is the only block where all six games finish. Drafted: regression
`30081 x2` (d3 314k + 32k units, d5 25k + 15k), overnight `30241` gi0 and `30361` gi0 at both depths.

### The official cost gate (`suite_gate.py --cost decks/Buyback`)

This is ONE pooled regression run, `regression.sh --deck=buyback,hinata,hinata2hg`, on binary `a40770285` (Release,
`MTG_PGO=0`), 24 workers, with the box otherwise idle (the push queue was empty). Batch makespan 711 s. The tier
passed: 7 Hinata keys PASS and 6 Buyback keys NEW. Seeds were pooled per searched depth and budget; budget-0 rows
are excluded from the cost metric.

| Cell | Games | Wall ms/game (the gated metric) | CPU ms/game | Units/game | Wall x Hinata d5 b30 |
|---|---:|---:|---:|---:|---:|
| Hinata d5 b30 (s2002 + s3003) | 300 | 12,083 | 9,101 | 71,142 | 1.00x (the yardstick) |
| Hinata d3 b10 | 75 | 9,797 | 6,650 | 49,647 | -- |
| hinata2hg d5 b30 | 75 | 12,018 | 8,649 | 63,356 | -- |
| **Buyback d5 b20** (s2002 + s3003) | 120 | **39,028** | 28,791 | 277,989 | **3.23x** |
| Buyback d3 b10 | 15 | 17,941 | 14,661 | 120,634 | 1.48x |

**VERDICT: FAIL.** Buyback is 3.23x Hinata (limit 3x). Each seed is over the limit on its own: s2002 39,408 ms/game
(3.26x) and s3003 38,649 (3.20x). CPU reads 3.16x and units 3.91x, so no reading of this run is under 3x. Per the
standing rule, Buyback is **not** added to the suite, no GT was accepted, and `test/suite_cost.json` is left
unchanged. Getting the deck under 3x stays the first goal, ahead of the mulligan profile and the value leaf.

**Why the ad-hoc gates read about 2.8x and this one reads 3.23x.** The shape is the same (d5 b20 against Hinata b30,
max_turns 8). The seeds and the load are not. The suite's Buyback d5 seeds average **278k units/game**, against 199k
on the perf6 block (22000+g). The s3003 block is the heavy one, at 327k units/game against 229k for s2002. Hinata does
71k units/game here. The ad-hoc gates also read thread CPU at 6 workers, where this one reads thread wall at 24
workers. Those are different contention regimes, though the CPU column (3.16x) shows contention is not what puts the
deck over. The perf work has so far been measured on blocks lighter than the suite's.

Unusual: Buyback d0 at s2002 averages 8.637 (1,000 games), which is near the max_turns+1 = 9 ceiling. The greedy
runner rarely wins by T8, so d0 rows on this deck measure very little.

## PERF, part 7: the suite's own seeds, and the beyond-horizon leaf (2026-12-15, Claude perf agent)

Scratch: `build/scratch/buyback/perf7/` (`cen/` per-decision census, `tr/` + `h1/` ladder pass traces, `prof/` flat
profiles of Buyback and Hinata, `sm/` solve-memo cap probe, `g0/` the baseline gate mirror, `lf/` the leaf A/B on the
suite seeds, `ho/` the held-out leaf A/B, `rec/` slower-game recoveries, `gate/` the official gate re-run,
`tools/` the manifest builder and readers). Six workers (or lane slots) throughout. Binary: HEAD `2ba6a3413`
(src = `a40770285`).

### Where the suite's units go (`cen/`: `MTG_TURN_CENSUS`, the regression rows' own games: d5 b20, seeds 2002+g and 3003+g, g = 0..59, six single-thread processes, 120 games, 0 contended rows)

The census reproduces the official gate's unit count exactly (277,989 units per game; 4,558 decision roots, 38 per
game).

| Slice | Units | Note |
|---|---:|---|
| **pre-keep-table bottom trials** (`probe=1`) | **68.9%** | 29 of 120 games mulligan; they carry 69% of all units. The ten heaviest games hold 46% |
| real-play decisions (`probe=0`) | 31.1% | 10.8 decision roots per game, 86k units per game: about Hinata's whole game (71k) |
| main 1 / main 2 | 95.5% / 4.5% | main 2 roots are cheap |
| breakpoint re-solves (`site=2`, every hand-entry / draw re-solve) | 3.0% | **the Sprout loop does NOT re-solve per iteration**: late turns are cheap (T5+ is 23% of units, T6+ 9%) |
| turns 1-4 | 76.8% | the expensive decisions are early main-1 setup turns |
| FullSearchLine host (`root=2`) | 72.3% | of which decisions over their 18,000-unit budget hold 47.8% of all units |
| units past a decision's budget | 15.4% | |

Pass trace (`tr/`, `MTG_IDPROJ_TRACE`, 24 of the games): the over-budget decisions are a near-free pass 1 (17-400
units: its leaves are constant-leaf or memo hits) followed by a pass 2 the start gate admits on that tiny cost, which
then runs to completion at 2-3x the budget (e.g. s3006 gi3 T2: pass 1 17 units, pass 2 51,864). Inside pass 2 each
root candidate's leaves are scored by the **1-ply horizon leaf** (`MTG_FD_LEAF_DEPTH` default 1): a full candidate
list (26-133 candidates) plus one greedy rollout per candidate on EVERY simulated turn of EVERY leaf (`h1/`,
`[idproj-hist]`: 16-39 lists and 200-1,500 candidates per root candidate per simulated turn).

**Profile** (`prof/`: Profile build, perf cpu-clock, six suite games vs twenty Hinata games, same binary): flat and
almost the same as Hinata's. The largest Buyback-over-Hinata self-time gaps are the combat projection's board-width
scans (`ComputeLordBonus` 1.18% vs 0.23%, `CreatureHasDoubleStrike` 0.67% vs 0, `PendingAttackDamageImpl`,
`EquipBonusFor`, `BuildAttackTapCtx`: ~3.5% together vs ~1%) and `CollectActions` (5.6% vs 4.2%, spread over many
battlefield loops; no single hot line). No per-node fix there is worth more than ~2-3%.

**Solve-memo capacity** (`sm/`, `MTG_BIG_SOLVE_MEMO` per job, 16 paired games before it was stopped): CPU 1.016x, so no
gain; and NOT unit-identical: s2002 gi9 (a mulligan game) kept its digest but read 827,532 units against 827,571. A
cache size moved units, which the USER's 2026-10-30 rule ("caches must not change units") forbids. Recorded here as a
finding; not pursued (no gain to buy).

### The baseline at six workers (`g0/`: the gate's rows mirrored as one job per game, d5 b20 seeds 2002+g / 3003+g, 120 games; Hinata d5 b30 on the regression rows' 300 games in the same batch)

Buyback **17.37 s CPU per game, Hinata 5.67 s: 3.06x** (units 277,989 per game, identical to the official gate's).
The official gate's 3.23x was read as wall at 24 workers on 24 hardware threads (hyperthreads), where Buyback's longer
games share cores for longer; at six workers wall equals CPU and the deck is just over the line.

### The beyond-horizon leaf: `search_leaf_depth: 0` (`lf/`, suite seeds, one batch: base, leaf 0, leaf 0 with a 1-ply first rollout turn; Hinata interleaved)

The profile key `search_leaf_depth` (MulliganProfile.h; Melira Pod and Landfall ship 0) replaces the 1-ply lookahead
at every simulated turn of every horizon rollout with the greedy playout. It is the playout policy BEYOND the horizon,
so the search window is untouched (the no-greedy rule's permitted greedy). `search_leaf_first_turn_depth: 1` keeps one
searched ply on the outermost rollout's first turn.

| Arm (d5 b20, 120 suite games) | Avg turn | CPU/game | **x Hinata** | Units/game | vs base: net game-turns, better / worse |
|---|---:|---:|---:|---:|---|
| base (shipped) | 6.842 | 16.5 s | **3.09x** | 277,989 | -- |
| **leaf 0** | **6.508** | **10.9 s** | **2.05x** | 212,094 | **-40 (mean -0.333, se 0.066), 27 / 1**; CPU 0.66x |
| leaf 0, first turn 1 | 6.558 | 25.6 s | 4.78x | 369,744 | -34, 28 / 7; CPU 1.55x (dominated: dropped) |

The one slower leaf-0 game, s2002 gi17 (T6 -> T7 at b20), **recovers at b100** (`rec/`): leaf 0 wins T6 at b100 and
b200 (base T6 at b20, b100, b200).

### Held-out A/B of leaf 0 (`ho/`: fresh seeds 50000+g never used before; d5 b20 200 games and d3 b10 100 games per arm; Hinata d5 b30 on the same 200 seeds; ONE batch, 800 jobs, six workers)

| Cell | Arm | Avg turn | CPU/game | x Hinata (4.38 s) | Units/game | Net game-turns vs base | Better / worse | CPU ratio |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| d5 b20 | base | 6.930 | 14.7 s | 3.37x | 249,237 | -- | -- | -- |
| d5 b20 | **leaf 0** | **6.605** | **11.2 s** | **2.57x** | 196,162 | **-65 (mean -0.325, se 0.051)** | **52 / 6** | **0.76** |
| d3 b10 | base | 7.080 | 8.2 s | -- | 127,374 | -- | -- | -- |
| d3 b10 | **leaf 0** | **6.660** | **5.4 s** | -- | 93,222 | **-42 (mean -0.420, se 0.078)** | **31 / 2** | **0.66** |

Better and cheaper at both depths, on the suite seeds and on fresh ones. The unbudgeted backstop rows drafted for the
suite (s30081 x2, budget 0) under leaf 0: d5 byte-identical to the shipped setting (digest `96f9ef81bcf5242d`, 39,683
units; the lazy leaf owns an unlimited search), d3 finishes in 22,110 units (avg 5.0) against 345,717 (avg 5.5).

**Slower games** (`rec/`: single jobs, the held-out seed and game index, both arms; 50000+g): every one TIES the base at
b100 and at b200, so each is budget order, not a lost line.

| Game | Cell | b20/b10 base / leaf 0 | b100 base / leaf 0 | b200 base / leaf 0 |
|---|---|---|---|---|
| g29 | d5 / d3 | 6 / 7 (both) | 7 / 7 | 6 / 6 |
| g32 | d5 | 7 / 8 | 6 / 6 | 6 / 6 |
| g32 | d3 | 7 / 8 | 8 / 8 | 8 / 8 |
| g82 | d5 | 5 / 6 | 6 / 6 | 6 / 6 |
| g103 | d5 | 7 / 8 | 8 / 8 | 7 / 7 |
| g163 | d5 | 7 / 8 | 8 / 8 | 8 / 8 |
| g193 | d5 | 6 / 7 | 7 / 7 | 7 / 7 |
| s2002 g17 (suite seeds) | d5 | 6 / 7 | 6 / 6 | 6 / 6 |

### The OFFICIAL cost gate with leaf 0 (`gate/`; host copies `logs/buyback/perf7-gate-leaf0*.{log,diff}`)

`git apply logs/buyback/suite-rows.patch`, `"search_leaf_depth": 0` written into `decks/Buyback/Buyback.profile.json`
(temporarily), then `THREADS=6 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Buyback` under the box lock,
binary = HEAD's Release build. Afterwards `test/suite_cost.json`, `test/regression_cases.sh` and the profile were
restored with `git checkout --` (the tree shows only this ledger modified). The tier passed (every Hinata key PASS).

| Cell | Games | ms/game (gated) | Units/game | Avg turn | Shipped setting, same rows (2026-12-15 gate, 24 workers) |
|---|---:|---:|---:|---:|---|
| Hinata d5 b30 (s2002 + s3003) | 300 | 5,563 | 71,142 | 5.42 / 5.67 | identical digests |
| **Buyback d5 b20** (s2002 + s3003) | 120 | **9,941** | 212,094 | **6.533 / 6.483** | 277,989 units, 6.833 / 6.850 |
| Buyback d3 b10 | 15 | 4,075 | 77,953 | 6.600 | 120,634 units, 7.067 |

**VERDICT: PASS, 1.79x Hinata** (limit 3x), with the deck playing 0.3 turns faster on the gate's own rows.

Without the leaf change the deck stays over: the six-worker mirror of the same rows (`g0/`) reads 3.06x, and the
24-worker official gate read 3.23x.

### What else was tried, and what was not found

* **No byte-identical per-node change worth making.** The Buyback-specific self time over Hinata is ~3.5% in total
  (combat projection board-width scans) and `CollectActions` has no hot line; none of it can reach the ~8% the gate
  needed.
* **No sound fold.** Real-play decisions cost about what Hinata's whole game does (86k units). Pre-keep-table bottom
  trials hold 69% of the units, and changes that only cheapen those do not count (USER 2026-12-05). The over-budget
  units come from the ladder admitting pass 2 on a near-free pass 1 and letting it finish. That is engine-wide ladder
  policy and was not touched.
* **The Sprout-loop re-solve hypothesis is refuted**: breakpoint re-solves are 3% of units, and T6+ only 9%.

### Proposal for the USER (NOT shipped: the profile is unchanged in this commit)

**Ship `"search_leaf_depth": 0` in `decks/Buyback/Buyback.profile.json`** (the Melira Pod / Landfall setting). The
beyond-horizon leaf becomes the greedy playout instead of a 1-ply lookahead per simulated turn. On held-out seeds it
is better at both play depths (d5 -0.325 turns, 52 better / 6 worse; d3 -0.420, 31 / 2). Every slower game ties the
shipped setting at b100 and b200. It costs 0.66-0.76x the CPU, and the official gate passes at 1.79x. It meets the
USER's 2026-10-29 adoption bar (better overall, no slower game that is a lost line, cheaper), but it is a lossy setting
this agent chose, so the call is the USER's. To apply it: add the key to the profile, then accept the deck's suite rows
(`logs/buyback/suite-rows.patch`) with the leaf in place. The drafted unbudgeted backstop rows still finish (d5
byte-identical; d3 cheaper).

**Finding for the USER (a cache changed units):** `MTG_BIG_SOLVE_MEMO` (the solve-memo capacity 16k -> 262k) moved
s2002 gi9's units by 39 (same digest). By the 2026-10-30 rule, cache size may change speed only, never units.
Not root-caused here.

## Regression suite entry, part 2 (2026-12-15, Claude): leaf 0 adopted, official gate PASS at 2.16x Hinata, deck ADDED

Scratch: `build/scratch/buyback/suite2/` (`bs/` the backstop re-check). Kept on the host drive: `logs/buyback/suite2/`
(`gate.log`, `smoke.log`). Binary: Release, src = `a40770285` (no src change in this part), `MTG_PGO=0`, `THREADS=6`
for every harness run, each under `build/scratch/claude_box.lock`.

### `search_leaf_depth: 0` adopted (`7c5cde9c5`)

`"search_leaf_depth": 0` is now in `decks/Buyback/Buyback.profile.json`, placed as Landfall and Melira Pod place it (a
top-level key after `version`). The parent adopted it under the USER's standing adoption bar (USER 2026-10-29: *"For me
adoption is all about results, particularly quality and performance. So if a prune is providing better quality overall,
not cutting off lines that we cannot immediately recognize as clairvoyance and presumably helping performance then we
can adopt it."*). The evidence is PERF part 7. On held-out seeds 50000+g, d5 b20 is **-0.325 turns/game (52 better /
6 worse)** and d3 b10 is **-0.420 (31 / 2)**, at **0.66-0.76x the CPU**. Every slower game ties the base at b100 and
b200, so each one is a budget-order effect and no line is lost. It is the playout policy beyond the horizon, so the
search window is unchanged.

### Rows added (`test/regression_cases.sh`, from `logs/buyback/suite-rows.patch`)

All three tiers at once, using the pre-artifact ENTRY shape described in "Rows drafted" above. Smoke has `0 1001 1000`,
`3 1001 10 b10`, `5 1001 40 b20`, and the smoke-only 2HG canary `buyback2hg 5 1001 20 b20`. Regression has
`0 2002 1000`, `3 2002 15 b10`, `5 2002 60 b20`, `5 3003 60 b20`, and the backstop `30081 x2` at d3 and d5. Overnight
ENTRY has `0` x4 seeds x2000, `3 4004 25 b10`, `5 4004..7007 300 b20`, and the backstop rows `30241` gi0 and `30361`
gi0 at d3 and d5.

**Backstop re-check under leaf 0** (`bs/`: the six budget-0 rows as the harness emits them, `abandon_units 2000000`,
`MTG_SLOW_GAME_MS=5000`, two lane slots). Every game finished, the largest at 77,564 units, against a ceiling of
2,000,000.

| Row | Units now | Units at screen (shipped leaf) | Avg turn |
|---|---:|---:|---:|
| d3 s30081 x2 | 22,110 | 314k + 32k | 5.0 |
| d5 s30081 x2 | 39,683 | 25k + 15k (byte-identical digest `96f9ef81bcf5242d`) | 5.0 |
| d3 s30241 gi0 | 30,744 | 58k | 4.0 |
| d5 s30241 gi0 | 27,140 | 27k | 4.0 |
| d3 s30361 gi0 | 29,128 | 197k | 5.0 |
| d5 s30361 gi0 | 77,564 | 78k | 5.0 |

At d5 an unlimited search is owned by the lazy leaf, so `search_leaf_depth` does not reach it. The row comments now
record these numbers.

### The official cost gate (`THREADS=6 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Buyback`)

This is one pooled run, `regression.sh --deck=buyback,hinata,hinata2hg`, with batch makespan 784 s and 6/6 workers busy
at the heartbeat. The scenario sanity and reference stages shared the six tokens. The tier passed: 7 Hinata keys PASS,
6 Buyback keys NEW, 787/787 scenarios, and references with 0 play-drift and 0 enum-gap, with require-beat 2/2 beaten.
`test/suite_cost.json` keeps the gate's update: a new `buyback` entry at 10,439.375 ms/game, and Hinata refreshed to
4,842.743.

| Cell | Games | ms/game (gated) | Units/game | Avg turn |
|---|---:|---:|---:|---:|
| Hinata d5 b30 (s2002 + s3003) | 300 | 4,843 | 71,142 | 5.42 / 5.67 |
| Hinata d3 b10 | 75 | 3,192 | 49,647 | 5.64 |
| hinata2hg d5 b30 | 75 | 4,277 | 63,356 | 5.37 |
| **Buyback d5 b20** (s2002 + s3003) | 120 | **10,439** | 212,094 | 6.533 / 6.483 |
| Buyback d3 b10 | 15 | 4,217 | 77,953 | 6.600 |

**VERDICT: PASS, 2.16x Hinata** (limit 3x). Units, digests and averages match part 7's gate run exactly. The ratio
moved from part 7's 1.79x to 2.16x through wall time alone. Hinata's cell read 4,843 ms/game here, against 5,563 there,
and Buyback's read 10,439, against 9,941. Both are thread-wall under shared jobserver tokens, and both runs played
identical games.

### Ground truth accepted (filtered: `--accept --deck=buyback`, `--smoke --accept --deck=buyback,buyback2hg`)

The regression GT was promoted from the gate's own run, which is a full regression-tier run of the Buyback rows. It was
inspected before acceptance and not re-run, since the skill runs each tier once. Smoke was a separate
`regression.sh --smoke --deck=buyback,buyback2hg` run: 4 NEW, 787/787 scenarios. The worst smoke game was 76 s, a T4
win, and no budgeted row abandoned a game.

| Key | Fingerprint |
|---|---|
| buyback_smoke_d0_s1001 | 8.5670/cf229d820d0bb3ed |
| buyback_smoke_d3_s1001 | 6.9000/4979d041c68b78d7 |
| buyback_smoke_d5_s1001 | 6.4000/cbb7ae2191651485 |
| buyback2hg_smoke_d5_s1001 | 7.0500/f7f76de90b0eb136 |
| buyback_regression_d0_s2002 | 8.6370/af1815344415efce |
| buyback_regression_d3_s2002 | 6.6000/fa6f9fabeada05c3 |
| buyback_regression_d5_s2002 | 6.5333/accd66ac52ff6458 |
| buyback_regression_d5_s3003 | 6.4833/5557390797e51c59 |
| buyback_regression_d3_s30081 | 5.0000/e1d807dec7a7b2c1 |
| buyback_regression_d5_s30081 | 5.0000/96f9ef81bcf5242d |

The GT diff around each accept shows exactly the new keys plus the header line. `test/check_gt_logs.py` reports 1,772
consistent, 0 stale and 0 missing. `suite_gate.py --require decks/Buyback` passes. The overnight ENTRY and backstop
rows have no GT yet. They appear as NEW (which does not fail a tier), and the next periodic overnight run accepts them.
The overnight tier was not run for this change. The full scenario suite also ran standalone on this tree
(`test/scenarios.sh`, `THREADS=6`): **787 passed, 0 failed, 0 error**, the same as both tier runs.

**What remains, in pipeline order:** the mulligan profile (`mullgen.sh run`, now unblocked by the suite gate), then the
value leaf. The overnight rows resize to the FULL set just before the keep table is adopted. Smoke and regression GT
will move when either artifact lands.

## Mulligan generation hand-off -- NOT YET: USER references first (2026-12-15, Claude)

**PRECONDITION (USER 2026-12-15): do NOT start the generation yet.** *"The references are an important correctness check we do first."* The USER is playing Buyback reference games in the viewer now. Each saved reference must replay and be matched by the search (no play drift, no missing options); any reference that fails is an engine/checker defect to fix first, and a fix that changes play moves the frozen commit below. Only when the USER's references are in and replay cleanly does the generation below go ahead, on a full-thread machine.

USER 2026-12-15: *"we want to run mulligan profiles only where we can max out the threads. Since we are limited to 6
here, it doesn't make sense."* A 6-core-pinned `mullgen.sh run` was started here at 05:54 UTC and stopped by the USER's
instruction during its setting screen (phase F): nothing was written, so there is no journal or partial artifact to
carry over. Start fresh on the full-thread machine:

* **Frozen commit:** `5055a3563` or later (2026-12-15 update: the USER's 10 references are in and all replay -- see "USER reference games" below -- so the precondition above is MET; `c7445953c` was superseded by the viewer/engine fixes made during play, `aaf229673` and `ce12e9461`). Original note: `c7445953c` on `phase-1-2-deck-analyzer` (or any later commit whose `HEAD:src` and
  `decks/Buyback/` are unchanged; Rule 0 of `.claude/skills/mulligan-profile.md`). Buyback is in the suite
  (`suite_gate.py --require decks/Buyback` passes), official cost gate PASS 2.16x Hinata.
* **Command (nothing else on the box):** `bash scripts/mullgen.sh run decks/Buyback fast` -- builds PGO, screens the
  generation setting into `Buyback.profile.json`, generates, then runs the keep A/B, the confounded bottoming A/B and
  the suite. `fast` is the default recipe (USER 2026-10-19).
* **Shipped play settings it inherits:** `decks/Buyback/Buyback.profile.json` (`search_leaf_depth: 0`; play depth/budget
  as profiled). The USER's Buyback provider rulings (all DEFAULT ON) are listed verbatim in PERF parts 3, 5 and 6 above.
* **Cost note:** before a keep table, mulligan bottom trials are ~69% of Buyback's play units (PERF part 7), so the
  generation's screen and A/Bs will be the expensive part; the keep table removes that afterwards.
* **After it passes:** commit the adopted `Buyback.keepmodel.exhaustive.profile.json` (+ `.raw.json.gz`) and land through
  the push queue; the next stage is the value leaf (`bash scripts/valueleaf.sh run decks/Buyback`), also full-thread.
* **Open USER questions** (none blocks the generation): `MTG_BUYBACK_EXPLORATION_NEEDS_LAND` default (measured net -3, no
  slower game, no cost change; currently OFF); readings of "last Sprout" (= no other Sprout in hand) and the three land
  types (fetch / regular / bounce); whether Exploration stays on the hold-the-land-drop list.

## USER reference games (2026-12-15, Claude)

The USER hand-played Buyback in the viewer (references/Buyback/, all committed and pushed). Intent replay
(`viewer_protocol_check.py`) and the search bench (`scripts/ref_bench.py --deck buyback`, the shipped engine on the
reference's exact opening hand) as of `ce12e9461`:

| Reference | Mulligan | USER | Search | Replay |
|---|---|---|---|---|
| claude_s1_gi0 | to 6 | T6 | T6 | ok (repaired after aaf229673, see below) |
| claude_s2_gi1 | to 5 | no win by T8 | T8 | ok (repaired) |
| claude_s3_gi2 | to 6 | T5 | T5 | ok |
| claude_s4_gi3 | to 5 | T6 | T6 | ok |
| claude_s5_gi4 | to 6 | no win by T8 | T6 | repaired (stale plan indices) |
| claude_s6_gi5 | to 5 | T6 | T6 | ok |
| claude_s7_gi6 | kept 7 | T5 | T5 | ok |
| claude_s8_gi7 | to 5 | T6 | T6 | ok |
| claude_s9_gi8 | to 6 | T5 | T5 | ok |
| claude_s10_gi9 | kept 7 | no win by T8 | T8 | ok |
| **avg (no win = 9)** | | **6.600** | **6.100** | 0/10 short |

The search is never slower than the USER and matches every USER win exactly. Where it is faster (s2, s5, s10 -- the
three games in which the USER did not find Sprout Swarm in time; USER: *"I seem to keep failing to draw Sprout Swarm in
these games"*, *"(despite drawing a whole lot with Whispers of the Muse + buyback)"*, and later *"I'm not saying there
is a bug, just that I seem to have been unlucky"*) it is likely clairvoyant: USER on s5, *"another
rough game for the non-clairvoyant where I couldn't find Sprout Swarm until it was too late to help"* and *"this is the
kind of game where the search probably does better by manipulating shuffles"* -- the shuffles are deterministic, so a
search that sees the library can time fetch cracks and Brainstorm put-backs to land the draws it wants. Not a defect to
chase; the references are the non-clairvoyant benchmark.

**What the goldfish average leaves out (USER, 2026-12-15).** *"I am starting to see how this deck has a high average.
The biggest headache is that you need to wait for the saprolings and, naturally, in goldfishing we are missing some of
the powerful control aspects of the deck, like recurring Capsize for 4 or 2 mana."* and *"recurred Capsize is very
strong in process when you can pay less than 6 mana. Against an opponent that needs more lands you can lock them out and
against any moderately expensive threats you can just keep returning them. Though naturally, this doesn't work against a
board with a lot of tiny threats."* The passive goldfish opponent gives Capsize nothing worth bouncing (hence the USER's
"Capsize never cast" prune), and the Saprolings from a Sprout loop are summoning sick, so even an unbounded loop attacks a
turn later. Buyback's goldfish win turn therefore understates the deck: its Capsize lock and tempo value is outside the
model, not measured as zero.

s1 and s2 were recorded before `aaf229673` (buyback badge, auto-convoke, per-creature convoke prompt deleted) and
stopped replaying on it; the replay checker now maps their old-era cast orders and convoke frames (cause and fix in
`docs/design/reference-intent-replay.md`). Viewer fixes made while the USER played: `d02a328d9` (a save replays with
no timeout), `aaf229673` (buyback badge on the card, convoke paid free-bodies-first with no dialog, attacker convoked
only when the line needs its mana, loop a bought-back cast with no prompts, removing a queued permanent removes what
is queued on it), `ce12e9461` (search-backed cantrip defaults computed asynchronously; saves/replays never run them).

## `MTG_BUYBACK_EXPLORATION_NEEDS_LAND` turned ON by default (2026-12-15, Claude)

USER ruling (2026-12-15, answering "MTG_BUYBACK_EXPLORATION_NEEDS_LAND on?"): *"1. That seems fine if you want to do
it."* The parent adopted it. The flag (PERF part 5, proposal 3: autonomous search does not cast Exploration while the
hand holds no land; measured on g3's seeds 22000+g at net -3 game-turns, 3 better / 0 worse, no cost change) now reads
`EnvOn("MTG_BUYBACK_EXPLORATION_NEEDS_LAND", true)`; `=0` restores the cast. It sits in `BuybackProvider::OffersCastNow`
behind `!HumanPlayActive() && !DecisionUnpruned()`, so human play and `MTG_UNPRUNED` are untouched. Fixture
`buyback_exploration_needs_land_on` now runs at the default; `_off` sets the flag to `0`.

* **Identity of the off path:** with `MTG_BUYBACK_EXPLORATION_NEEDS_LAND=0`, the new binary and the pre-change binary
  (built from `11ad4fba4`) gave identical digests and units on 12 / 12 Buyback d5 b20 games (seeds 2002+g, g = 0..11).
* **Scenarios:** 789 / 789 pass (both tier runs).
* **Ground truth** (filtered accepts, `--smoke --deck=buyback,buyback2hg` and `--deck=buyback,buyback2hg`). The
  searched rows move digest only. Per-game audit: searched 0 slower / 0 faster with 13 play changes at the same score.
  Some of those are mulligan divergences, because the bottom play-out plays with the prune. d0 (the greedy runner obeys
  the provider too): smoke 2 slower / 1 faster, both slower games (gi340, gi870) go T8 -> unwon. In each the first difference is the prune itself (no T2
  Exploration with no land in hand), and a fetch shuffle then diverges the draws. USER: small d0 regressions are acceptable;
  regression 0 slower / 1 faster.

| Key | Before | After | avg delta |
|---|---|---|---|
| buyback_smoke_d0_s1001 | 8.5670/cf229d820d0bb3ed | 8.5680/f93689e6f5f2b240 | +0.0010 |
| buyback_smoke_d3_s1001 | 6.9000/4979d041c68b78d7 | 6.9000/454ff24423d2e4da | 0 |
| buyback_smoke_d5_s1001 | 6.4000/cbb7ae2191651485 | 6.4000/1cd84edc52fc0c74 | 0 |
| buyback2hg_smoke_d5_s1001 | 7.0500/f7f76de90b0eb136 | 7.0500/0e0df9185b12c33b | 0 |
| buyback_regression_d0_s2002 | 8.6370/af1815344415efce | 8.6360/bb1aae82dc825278 | -0.0010 |
| buyback_regression_d3_s2002 | 6.6000/fa6f9fabeada05c3 | 6.6000/5144f1397a55183a | 0 |
| buyback_regression_d5_s2002 | 6.5333/accd66ac52ff6458 | 6.5333/f6b382f7e38caeec | 0 |
| buyback_regression_d5_s3003 | 6.4833/5557390797e51c59 | 6.4833/a2f02cfb1ee48549 | 0 |

The backstop rows (`d3_s30081`, `d5_s30081`) are unchanged. `test/check_gt_logs.py`: 1,772 consistent, 0 stale. The
overnight rows are left for the periodic overnight run. Reference replay: the full VPC in the regression run gave 0
play-drift / 0 shuffle-dead over 1,112 references. The 10 USER Buyback references are checked individually below.
All 10 replay: s3, s4, s6, s7, s8, s9 and s10 `ok`; s1, s2 and s5 `repaired` (as before). None is play-drift or
shuffle-dead.

## `MTG_BUYBACK_EXPLORATION_NEEDS_LAND`: the idle-mana amendment (2026-12-15, Claude)

The parent explained when an Exploration with no land in hand pays off: *"The mana has no other use this turn. Then
Exploration costs nothing, and the deck draws plenty of lands over the following turns."* USER ruling (2026-12-15):
*"2 should be enabled I think."* So the prune stays (same flag, still default ON, `=0` restores every cast), and with
no land in hand Exploration is still OFFERED when its {G} would otherwise go unused this turn.
`BuybackExplorationManaIdle` (`src/ai/DecisionProviders.cpp`, rule "3a") is the exact test. When in doubt the mana is
NOT idle, so the prune stands:

1. **Reserve one cast of every other hand spell** (not Exploration, not a land) that `BuybackProvider::OffersCastNow`
   offers now, so the Capsize, Spell Burst, Anvil-needs-an-instant and Birds-over-Sprawl prunes apply, and that the
   board can pay **on its own** now (`AvailableManaPool`, colour-exact `ManaPool::CanPay`). That is the bought-back
   cast when `OffersPaidBuyback` allows it and it pays. Otherwise it is the plain cast, unless `DropsPlainBuybackCast`
   (the last Sprout Swarm).
2. **Convoke** (Sprout Swarm) is credited with the untapped non-dork bodies that are free to tap (`ClassifyConvokeBodies`:
   summoning-sick or power 0, or any body after combat; a live Birds is mana, already in the pool). Each reserved
   cast's own token is a body for the next.
3. **A reserved bought-back cast is a sink.** Recasts (Sprout's convoked by the token the previous one made) are
   reserved while the pool still pays the whole reservation. An 8th recast means the loop is close to free: not idle.
4. **A castable cost reducer (Memory Crystal, Semblance Anvil) beside a sink:** its discount would make the recasts
   cheaper, which this count does not model, so the mana is not idle.
5. **Idle iff the pool pays the whole reservation plus Exploration's own cost.**

It is still a provider restriction: it only decides whether the cast is offered. The search branches on what is
offered, and the idle pass stays.

* **Evidence games** (d0, seed 1001+g, `--game-index g`):
  * gi340: T2 Forest + Utopia Sprawl, then Exploration again (Capsize and Spell Burst are never offered, and the last
    Sprout's bought-back cast does not fit). Won on T8 as before the prune. The shipped prune left it unwon.
  * gi870: unchanged (unwon). Whispers, Brainstorm, Memory Crystal and Semblance Anvil all fit the T2 pool on their
    own, so their reservation exceeds it.
  * gi166: the prune still fires on T4. Before Crystal #2, Crystal is a castable reducer beside a Sprout sink; after it,
    the {1}{G} Sprout recasts take the whole pool. T8 win, as shipped.
* **Fixtures:** `buyback_exploration_needs_land_on` now has three Forests, so Memory Crystal takes the mana and
  Exploration is not offered. `buyback_exploration_idle_mana` (new, the gi340 shape) is accepted; it fails on the
  shipped binary. `buyback_exploration_sprout_sink` (new, the gi166 shape: two Crystals, four Forests, Sprout) is not
  enumerated; with the flag `=0` it is. Scenarios: 791 / 791 pass.
* **Ground truth** (filtered accepts, `--both --deck=buyback,buyback2hg`, THREADS=6, MTG_PGO=0). Per-game audit vs the
  shipped GT:
  * Searched: 0 slower / 0 faster in both tiers. Smoke has 3 play-changes at the same score: gi7 at d3, d5 and 2HG
    d5, now an idle T8 Exploration in an unwon game. Regression has 7. For example, regression d3/d5 gi0 casts
    Exploration on T5 instead of T6, still unwon; d5 gi18 is a mulligan divergence and still wins T7.
  * d0: smoke 0 slower / 1 faster (gi340 unwon -> T8); regression 0 slower / 0 faster.
  * There are no slower games to diff.

| Key | Shipped (prune) | Amended | avg delta |
|---|---|---|---|
| buyback_smoke_d0_s1001 | 8.5680/f93689e6f5f2b240 | 8.5670/28154db0f0f031aa | -0.0010 |
| buyback_smoke_d3_s1001 | 6.9000/454ff24423d2e4da | 6.9000/ab54dac2c0d57e9f | 0 |
| buyback_smoke_d5_s1001 | 6.4000/1cd84edc52fc0c74 | 6.4000/a379eb1951fca5bd | 0 |
| buyback2hg_smoke_d5_s1001 | 7.0500/0e0df9185b12c33b | 7.0500/f7f76de90b0eb136 | 0 |
| buyback_regression_d0_s2002 | 8.6360/bb1aae82dc825278 | 8.6360/54b6a0a258d1f8a4 | 0 |
| buyback_regression_d3_s2002 | 6.6000/5144f1397a55183a | 6.6000/6cfee2c198753353 | 0 |
| buyback_regression_d5_s2002 | 6.5333/f6b382f7e38caeec | 6.5333/33bc5e733ba60e5e | 0 |
| buyback_regression_d5_s3003 | 6.4833/a2f02cfb1ee48549 | 6.4833/fd37a6e17bda584d | 0 |

The backstop rows (`d3_s30081`, `d5_s30081`) are unchanged. The overnight rows are left for the periodic overnight run.
`test/check_gt_logs.py` reports 1,772 consistent and 0 stale. Against the pre-prune GT the amendment keeps the
regression d0 gain (8.6370 -> 8.6360) and returns smoke d0 to 8.5670.

* **References:** the regression run's full replay (VPC) gave 0 play-drift and 0 shuffle-dead over 1,112 references.
  The 10 USER Buyback references replay one by one: s3, s4, s6, s7, s8, s9 and s10 are `ok`; s1, s2 and s5 are
  `repaired`, as before.
