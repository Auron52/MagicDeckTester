# Creature Giving: Orchard response to an eligible Defense trigger

Defense of the Heart checks its threshold when upkeep begins and again when its
trigger resolves. Once that trigger exists, the active player can activate a
Forbidden Orchard before resolution. Its new Spirit can contribute to a subsequent
Massacre Wurm entry; the activation cannot create a missing beginning trigger.

The Creature Giving provider implements a restricted immediate-win policy. It
requires a canonical native board, a real queued canonical Defense trigger, ready
Orchards, and the already selected pair of physical Massacre Wurms. It freezes the
put list before responding because opposing creatures affect menu ranking. On a
copy it performs real literal-blue mana activations and the same selected-resolution
helper used by the actual host. It returns those taps only when that sequence wins
immediately and the active player survives. The actual host repeats the legal taps
and resolution; it never installs the predicted board. Preview work is charged.

Queue ordinals, search notes, cover, and census remain owned once by the outer
host. Unsupported, human, and foreign callback contexts retain the legacy path.
This adds a named immediate-win response; it is not a complete priority-choice UI
or a policy for nonlethal taps. Selected lists other than the two-Wurm pair retain
the ordinary resolution. The original beginning-upkeep eligibility latch stays
unchanged. A Priest win on the response stops before sacrificing Defense.

The focused suite passes five cases and 105 assertions, including the actual
GameEngine upkeep host, a missing initial trigger, a rejected nonlethal preview,
foreign permanent metadata, and a Priest win before sacrifice. The regression
suite passes 312 cases / 2,712,713 assertions with 18,235 signature checks and zero
mismatches. Build/source afterproof covers 537 inputs.

Two exact genuine depth-8, budget-zero, uncapped cases now recover turn 4:
seed1001/game0 (2,316,608 work units) and seed1006/game5 (136,906 units).
The c934 control took turn 5 in both. Their new traces show three Spirits, or three
Spirits plus a native creature, before the winning upkeep. Both traces end at the
preceding main phase because an upkeep win returns before the next DRAW record.
The actual upkeep fixture supplies the response-timing proof. The run checks
817,732 signatures with zero mismatches and verifies 7,095 runtime inputs after
completion. Release-vs-PGO wall times are not compared. Broader retained cohort,
cost, integration, and ground-truth promotion gates remain separate.

The archived build/runtime/source packet is
`docs/design/coin-flip-landing-evidence/cg-doth-upkeep-response-complete.tar.gz`
on the Coin admission branch, SHA256
`456485a21a2f822eca5820607539f0649a13aedd76bba9346e90d494f3f182f3`.
