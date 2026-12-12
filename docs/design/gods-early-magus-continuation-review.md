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
