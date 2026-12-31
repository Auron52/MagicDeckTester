# s11fix-vote handoff (context ~230K at handoff)

Branch `wip/s11fix-vote` (worktree .claude/worktrees/s11fix-vote), base origin/wip/ctl-int13j 1488e2f33e. Record:
logs/duel/s11fix-vote.md (per item mechanism, flags, census, repros, USER questions). Nothing running.

## Done (one commit on the branch; see `git log`)
Items 1, 2 (lever OFF), 3a (idle yields ON + hold hints + ADAPT_SUSPECT OFF), 3b (three-threshold early land prune OFF,
per-deck thresholds in the five small-set Duel classes), item 4 analysis. Syntax-checked, unit tests written
(test/unit/test_s11fix_vote.cpp, in CMakeLists) but NOT built or run.

## Remaining, in order
1. Item 5 (and 4b): the LIFE-SWAP TWIN for the vote's pick (record "Item 5"): basic-land variants of a fetch/paid-land
   pick, scored on every world; price an EOT-cracked fetch's life in root_life_lost. One MTG_FSW_TRACE replay of
   S11__MBurn__EE__00 round 3 (side B) first, to see whether `land=Forest + Presence + Sprawl` is in world 7's menu.
2. The parent's combined build: run test_s11fix_vote + test_duel_nck + test_vote_adaptive + test_s10fix_nowin; then the two
   repros (record "Item 3").
3. Flag to the exec owner: S11__Merfolk__MBurn__00 seq 72 re-ran the 8-world decision 56 times (`PLAYED {<pass> dig}`);
   item 1 turns each into a vote.

## USER rulings received (verbatim)
- "Yes, certainly. Even if none find the win the longer you can survive the better chance you have of turning things
  around. We should try to stabilize by clearing their board, removing their combo etc. even if we are unlikely the win in
  the long term."
- Win turn key: "This might be okay, but I'm not particularly sure... The tricky part about win turns is that it kind of
  makes sense for fast decks, but might not as much for the control deck."
- "Any life you can save without costing something else can potentially be the life that keeps you alive."
- "I think we probably want two answers for the no-land-drop. Both a way that would fix it with the search and a heuristic
  prune that forces it to play a land early."
- "Essentially, we want the search to be better first and then to prune even the possibility that this could happen."
- "Actually yeah, do nothing should usually lose out. The only cases where that is not the case is if we are holding
  things up to block the opponent, (i.e. counters) the cards played are genuinely useless or worse or we have consistent
  direction from futures that this is the right play. Potentially this is another use case for the idea of forecasting
  more futures when the decision is not obvious. If the 8 futures are telling us something that seems bad we need to
  either fully prune it when we are sure and, when we are not entirely sure but relatively confident, try additional
  futures to corroborate or refute what the futures are saying."
- "There are genuine times where you want to keep cards in hand so ideally we'll fit some of those into our hints to the
  engine, but this design can handle cases that we haven't foreseen."
- "Once we have that design in, though, we will probably also want to start pruning not playing early lands, because that
  is never worth it for these decks. You should at least be able to land some important threats before you consider
  holding lands. We'll try to build the "enemy cards that interact with your land drops" in order to help with subsequent
  land drops. The way I envision it there should be three thresholds. Something like a number of lands you should always
  play up to, a number of lands you would ideally like to play but would search if they have something that can punish
  you and finally the point at which it is probably unnecessary to play so we can hold more freely. For really complex
  cases we might put in our own heuristic logic. For example, for land tax we could easily see whether our drop could
  bring it online based on the lands they have out. For burgeoning we could see whether the land drop actually
  potentially benefits them. (for example if they didn't use their land drop or add new cards it is very unlikely to) For
  Archive Trap we can check whether we are actually fetching and whether we have already done so. If we have previously it
  reduces the risk that they are holding any and especially multiple."
- Plus the FIX-BRIEF rulings (logs/duel/set10-review/FIX-BRIEF.md).
