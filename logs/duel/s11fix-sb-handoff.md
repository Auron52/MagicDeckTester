# s11fix-sb handoff (2027-01-01)

Branch wip/s11fix-sb (worktree .claude/worktrees/s11fix-sb), base origin/wip/s11fix-vote d0adc4ca5b. Record:
logs/duel/s11fix-sb.md. Syntax script: `bash logs/duel/s11fix-sb-syntax.sh <tu>`.

## Done (all pushed)
- 787a5fb771 cherry-pick of s11fix-burn 74eeadcb17 (NOWMODE etc.)
- b8a4da54e4 item A: MTG_EXPIRING_SPELL_TIE (ON) -- expiring staged spell is not a spare instant
- 10f6fd5ce7 item B: MTG_DUEL_RULE_BLOCK_REACH (ON) -- notional Rule defender subtracts attacker's burn reach
- 1781815e69 record A, B, 4
- aeab98cab5 item 3: MTG_DUEL_BLOCK_TRACE (print only)
- e09c554249 record C, 3
- e7276671ed item 2: MTG_DUEL_EOT_SACBURN_DEFER (OFF) + unit test (unrun)

## STATUS 2027-01-01 02:xx: ALL remaining steps below DONE (R1/R2 read; record updated). Nothing open.

## Remaining, in order (historical)
1. R1 result (S11__Stompy__MBurn__00 to round 3; traces NCK/TERA/FSW(T3)/LA/FC): confirm item 1(a) -- was
   `Natural Order>Ghalta, Stampede Tyrant@TD<mountains>` in the T3 [fsw] pass-1 menu (expected yes: TeraMenuPrune's
   fast_land_margin admits lands at opp_lands <= 3) and why pass 2 kept only 4 options; item 1(b) -- `[fc-trace]` samples
   by=A at r3: did any sample hold Fireblast+Skewer / LUtS->Incinerator (real turn 7 dmg + 6/6 blocker vs forecast 5)?;
   item 5 -- by=B r3 samples: does any hold Natural Order and cast it?
2. R2 result (S11__MBurn__Stompy__00 to round 3, MTG_FOV_DUMP=1): at B's r3 EndStep window, the pass branch's Y ply --
   does Burn's forecast copy kill the Archdruid on its own turn? Update the item-2 section.
3. Finalize logs/duel/s11fix-sb.md (items 1, 5, lever relevance, USER questions), commit (`git add -f` for logs),
   push wip/s11fix-sb only.

## Running jobs
- R1: build/scratch/s11fix-sb/R1/{run.sh,m.json}, lane waiter pid 1081796 (ticket 2nd in queue at 2027-01-01 00:3x),
  marker R1/DONE, output R1/err.txt, R1/out.txt.
- R2: build/scratch/s11fix-sb/R2/, lane waiter pid 1086833 (3rd), marker R2/DONE.

## USER rulings (verbatim, from the brief)
- "Optimize WIN PROBABILITY, not win turn (USER 12-26): a slower line that wins more often is right."
- "Only heuristics in the provider are allowed to interfere with the search and there just to prune options."
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."
- "A budget may re-price work, it may not make a line unfindable."
- USER 12-31 item 8: "Terastodon should also be considered if it stops the opponent from going off."
- Item 9: "Yes, that is probably the case. As I mentioned before we need a good ranking here of the opponents and our
  permanents so we should work on that."
- Idle vs play: "Actually yeah, do nothing should usually lose out. The only cases where that is not the case is if we
  are holding things up to block the opponent, (i.e. counters) the cards played are genuinely useless or worse or we have
  consistent direction from futures that this is the right play. ..."
- "We reserve mana just like the human player would." / "It does need to maintain determinism."
- Do NOT change MTG_DUEL_LEAF_CLOCK_HORIZON or MTG_NCK_MAIN2 defaults (USER-owned).
