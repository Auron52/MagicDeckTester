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

## Method: an incremental chain of diagnostic arms

Every arm is a full build of one commit; every arm plays the ten Creature Giving smoke + regression rows (same seeds,
same manifest as the tiers). Consecutive arms differ by one change, so each step's slower/faster games name the change
that moved them. The arms are never landed.

The chain starts at 25c36677a, the shared commit the Coin branch was cut from (the Coin branch's first commit 7fee7a674 is
its child; the shared commits between 25c36677a and the pre-Coin tip 8513f5506 change no Creature Giving GT file).

(arm table, per-step results and per-game classification follow as they are measured)
