# Creature Giving: the Coin Flip landing slowdown, step by step

Status: IN PROGRESS (Claude, branch `wip/cg-orchard-claude`; diagnostic chain on `wip/cg-orchard-chain-edit`).

## The question

Coin Flip landed on `phase-1-2-deck-analyzer` at 511b8c344; its GT accept a92f296d1 moved every Creature Giving
row slower (smoke d5 +58 summed turns over 150 games, regression d5 s2002 +174 / s3003 +170 over 425 each, 2HG +24 / 50).

USER rulings, verbatim:
- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail as
  well as I don't want it to be slower except where it specifically required the creature generated before the upkeep in
  the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the
  beginning of the main phase." / "And then work from there to change it to the final result."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token should
  be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow sorceries
  to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)"
- "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger. However,
  it is also correct that we wouldn't choose that as it simply wastes mana."
- (Stuffy) "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we
  create it at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
- "And then work from there to change it to the final result." / "That way the change should show no slowdown when going
  from beginning of main -> on tap and we can isolate the justified losses." / "I don't think we should see any changes
  like that from Stuffy or Hinata, though. Let me know if you see anything different and we can discuss further."

What they mean together: the only accepted slowdown is OLD -> MAIN, and only for lines that needed the opponent's
creature before the upkeep with no legal way to get it there. Every later step must show no slower game; a slower game
there is a defect to root-cause and fix soundly. Tapping the Orchard during payment (the spell then pays the higher
cost) is legal but dominated by tapping first; pruning it is a sound fold.

## Method: an incremental chain of diagnostic arms

Every arm is a full build of one commit; every arm plays the ten Creature Giving smoke + regression rows (same seeds,
same manifest as the tiers). Consecutive arms differ by one change, so each step's slower/faster games name the change
that moved them. The arms are never landed.

The chain starts at 25c36677a, the shared commit the Coin branch was cut from (the Coin branch's first commit 7fee7a674 is
its child; the shared commits between 25c36677a and the pre-Coin tip 8513f5506 change no Creature Giving GT file).

### The arms

| arm | commit | change from the previous arm |
|---|---|---|
| OLD | 25c36677a | pre-Coin engine: an (illegal) Spirit on Orchard entry, and one per Orchard at turn start (`GameEngine::UntapStep`, rollout `SimulateEndAndStartNextTurn`) |
| MAIN | b1fec9f78 | the turn-start Spirit moves to the beginning of main 1 (`GameEngine::BeginMainPhase`, rollout main-1 head); entry Spirit kept |
| NOENTRY | 38e325b11 | no entry Spirit |
| TAPONLY | 151bf2c90 | no main-1 Spirit: Spirits only from committed mana taps (13541a4e2 / e4db2e961 tap hooks); no searched bank tap |
| BANK | cf4d92c2f | + the searched Orchard `BankManaTap` (13541a4e2 CollectActions hunks) |
| LASTPRI | c41fc33be | + `PerformOrchardLastPriorityTaps` (186d9c613) |
| C7fee | 7fee7a674 | the Coin branch's first squash (= BANK + the rest of that squash, without LASTPRI) |
| C186 | 186d9c613 | colour fold, Tavern, Braingeyser, GENERIC_SURPLUS, ... + last-priority tap |
| C5f8 | 5f8c3b18e | surplus colours + PRECAST tap |
| Cfed | fed9d3f40 | Orchard prefix/state folds, mulligan-cache clear, the Defense of the Heart beginning-upkeep snapshot (Varchild) |
| Cc32 | c3250e83d | Hinata main 2 + the immediate-win Orchard response to a Defense trigger |
| FINAL | fa578a6cb | the landed src; must reproduce a92f296d1's `.wins` |

Arms are different binaries, so they cannot share one `mtg --batch` process. `run_arms.sh` runs one pooled batch per
arm, back to back, under the box's big-run lock. Creature Giving costs ~0.5 s per game, so an arm's ten rows take about
90 s on 25 threads and the per-arm tail is negligible; that is the practical form of "one pooled batch, arms innermost".

OLD reproduces the pre-Coin GT (`a92f296d1^`) byte for byte on all ten rows (run r1).

(per-step results and per-game classification follow as they are measured)
