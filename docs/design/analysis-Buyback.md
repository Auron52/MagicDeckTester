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
