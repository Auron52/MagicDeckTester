# Gods: early Magus continuation review

## Why this was evaluated

The mana redesign must evaluate suspected wasteful lines before excluding them.
A failed continuation is not enough if a provider prune removed useful play.
This review uses supported deck/card data and the existing Codex replay protocol;
it is not an external-play sweep, ledger signoff or policy adoption.

## Reproduction and limits

Frozen engine i106 comes from1b05d4c21/source20e72, SHA256
0cedd23746154d83c40034ccb708c0ebb4837ef4f1d6a5d4b53e78df788d5bf3.
Gods seed/game1060172, no mulligan,20life/onehead, maxturn8.
All autonomous handbacks explicitly report actual depth8/budget0 from the CLI.
Cards were read from this tree's cards.json before reasoning about play.
Raw commands, states, traces and results are in scratch s8/gods806.

Native finite replay805 exactly reproduces the population's oldT6/A7 pair,
including play digests and work. Native actual8/b0 recovery804 isT5 for both
payers, same digest e4bb269dc8446c67 and83547units. Thus this is not a newly
unrecoverable root-game loss. It also does not waive the finite mean criterion.

Replay holds T1City of Brass through both mains, then plays Reflecting PoolT2.
Menu indices, not array positions, select the following prefixes:

| Forced continuation | Autonomous result |
|---|---:|
| T2Loot; discard Troll and Imp | T7, both payers |
| Hold T2; main/post passes | T6 with A |
| T2Magus, immediate default-policy handback | no win; stops atT2, both payers |
| T2Magus; decline optionalT3upkeep activation; handbackT3 | T6 with A |
| T2Magus; existing MAGUS_UPKEEP=0 diagnostic; handbackT2 | T5, original payer |

The relevant CSVs are respectively `1,-1,-1,1,3,1`, `1,-1,-1,3,-1,-1`,
`1,-1,-1,0`, and `1,-1,-1,0,-1,-1,-1`. The manual hold uses
`--magus-upkeep-prompt`; the final control uses MTG_GODS_MAGUS_UPKEEP=0.
These are legal replay constraints and existing diagnostics, not new engine menus.
The untouched replay also winsT5. First finite divergence is ordinary Loot timing,
not proof of an A-only payment. No card-name pruning follows from that fork.

## Source explanation

GodsProvider::UpkeepOnlyTapDraw normally restricts Magus to upkeep while its
provider discard rule is active. PerformProviderUpkeepTapDraw automatically
activates it in autonomous play. The existing diagnostic restores searched
main-phase activation. Default dredge rule4 also narrows each draw to one choice;
this review does not change it. AIEngine's unlimited-horizon no-win result can
set proven_no_win and stop the live game before later turns are played.

The manual hold and existing diagnostic refute the interpretation that the
T2Magus body has no useful continuation. They establish policy sensitivity for
this prefix. They do not isolate every responsible policy interaction or prove
that a blanket upkeep-policy change improves population quality/CPU.

## Decision and remaining scope

Do not classify early Magus as wasteful or exclude it on this evidence. Retain
this state as a provider/search coverage finding. A future policy change must
measure its quality and cost, including both formats; the root original game
already recoversT5 at8/0. Continue the mana comparison with its frozen policies.
No source policy, default, ground truth or mana-clean ledger changes here.


## Follow-up836: a useful miss at the common choice point

The earlier initial-game root comparison was insufficient to judge this later
state. Common-prefix836 hands the **unrestricted choice ofT2 actions** to the
original payer/search after CSV `1,-1,-1` (T1City, pass both mains). Actual8/0
winsT6. The existing main-policy witness castsT2Pool+Magus from that same
point, then winsT5 at8/0. Two additional snapshot replays, default and
MAGUS_UPKEEP=0, have identical turn/phase/me/opponent/draw/events and full
upcoming-library names. Both use original payment, same forced opening.

| CommonT2 state continuation | Actual result |
|---|---:|
| Original policy, allT2 choices searched at8/0 | 6 |
| LegalT2Magus then existing main-phase policy at8/0 | 5 |

This is a **required useful state-coverage finding** under the user's rule.
The finite native games actually reach the City-pass prefix. Initial-game8
can instead cast LootT1 and win5, but that earlier different state does not
resolve the missing useful continuation from the commonT2 board. No claim of
an additional whole-game initial-root win follows.

The handoff reserves new strategic choices for user review. A proposal to add
one hold-until-main alternative when exactly one Magus is ready at upkeep is
pending review. No new site or global provider-policy change is implemented.
The heuristic-optimization workflow applies to the provider restriction;
keeping both timings might require a reviewed branch rather than a blind rule.
Quality and frequency/CPU must be measured before retaining any solution.

## Existing-policy population attempt, 2026-12-12

The current i115 upkeep baseline completes1000 games per payer, preserving
all whole798 wins/digests: means5.541 original and5.542 A. Main-only attempts
at32,16 and8 workers each hit the28GB RSS guard. There is no completed
main-only population mean or comparative CPU result.

Only420 full paired games (210 per payer) survive as witnesses, selected by
completion. Main timing helps1060172 (6/7→5), but1060023 moves5→8 and1060192
6→unwon. These finite observations do not establish original8 misses.
The useful commonT2 proof above remains necessary and is not waived.
A single original main-only1060052 completesT5 but consumes3135714units and
190011ms thread CPU in isolation; that is an absolute cost, not a policy ratio.

No extra timing site is implemented. Neither wholesale adoption nor rejection
of main timing follows from this unfinished screen. A scoped timing proposal
still needs the user's review and an affordable implementation. Raw attempts,
completed witnesses and their limits are archived in diagnostics885-901;
report148 and magus898-partial.json are the measured continuation.


## Clairvoyance review990–991, 2026-12-12

The user asks to test whether the proposed timing choice merely exploits hidden
cards, and to explain the line before adding a branch. The earlier whole-policy
comparison does not isolate the proposed one-ready-Magus choice. Search in this
engine is clairvoyant; a legal faster replay alone cannot settle this concern.
No new timing site or provider change is implemented.

### What happens in the original seed

The preserved main-policy T5 line casts Magus onT2, then:

| Turn | Played sequence |
|---|---|
|3|Draw Xenagos; cast Looting, drawing Gemstone Mine and a second Magus; discard dredgers; activate the first Magus to dredge; play Mine and cast the second Magus.|
|4|Flash back Mystic Retrieval to return Replenish; activate both Magi and finish with Replenish plus a Troll in hand.|
|5|Use the first Magus to find a fourth land; retain Replenish, play the land, and cast Replenish before the second Magus activation.|

The second Magus really is among the early hidden cards. Default upkeep then
normal-draw dredging mills it instead of drawing it. That is one hidden-order
sensitivity, not sufficient evidence that waiting was a good visible-information
choice onT3. The comparison also changes both Magi's later timing.

990 isolates part of this: force the first Magus to activate inT3upkeep, take
ordinary provider-ranked discards, and force a natural draw instead of dredging.
From the resulting identicalT3 state, original actual8/budget0 wins6 under the
upkeep policy and5 under the existing main-only diagnostic. The latter casts
Looting and the second Magus onT3, then uses the sameT4/T5 sequence above.
Thus delaying that firstT3 activation is not necessary for the observedT5 win.
The later timing restriction remains relevant. This pair does not establish a
blind natural-draw policy: the investigator had already read the revealed trace.
CLI reveal was omitted, but the original receipts' wording "no upcoming_draws
consulted" was too strong; `reveal-erratum.json` explicitly corrects it without
rewriting raw receipts. Both handbacks still use clairvoyant search.

### A separate benefit with no hidden-card dependency

991 stages an authored tactical board using the exact60-card Gods composition:
one ready Magus, four ready Cities, Replenish alone in hand, all15 Gods plus two
dredgers in the graveyard, and the remaining37 deck cards in the library.
This is a card-valid tactical fixture, not the exact seed's reachable-state proof
or a population measurement. All needed mana and lethal payoffs are visible.

Upkeep activation draws two and discards three. Starting with one card, every
card in hand must go, including Replenish. This hand-count fact holds for any
hidden order. Actual engine replay under the upkeep policy leaves opponent20
and cannot winT5. The identical fixture under existing main timing casts the
known Replenish and winsT5, opponent-8/ownlife16. It needs no helpful future draw.
This establishes a real reason to decline an optional activation when it would
consume a known payoff. It does not validate a general main-only policy or prove
that one extra one-ready timing branch repairs the original seed.

The original main-policyT4 endpoint also has a visible hand-count concern:
two Magi and only Replenish plus a Troll in hand. Two successive draw-two /
discard-three activations consume that whole hand before the normal draw;
main timing can cast the payoff before consuming the last card. The exact
originalT5 line still needs a fourth land, so its turn-five finish is not claimed
to be independent of hidden draws.

Next evaluate a scoped optional-activation policy from visible hand/payoff and
ready-source information. Keep the raw original8 miss and the failed upkeep
continuations. The broad main-only screen remains incomplete; no frequency,
population quality, CPU or adoption verdict follows from this tactical check.
