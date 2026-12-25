# W3-MODAL handoff (2026-12-25)

Branch `wip/w3-modal` (pushed, tip 86a9a4cd4), worktree `.claude/worktrees/w3-modal`, base `wip/ctl-p4` bc8d7816e.
NOTHING COMPILED (write-ahead package; no builds by rule).

## Commits
- ec42596fb R6 duel: own-permanent bounce (resolve_own), decking opponent draw (humans always), steal on, TricksOf modal tricks
- 9161ebfdf C8 MsgKind::Steal (lend / TakeStolen / ReturnLentCard / StolenLeaveMsg; Given::stolen; wire v3; LDF's 5 kinds reserved)
- d1ee68a80 R8 FoF separator (src/duel/DuelModal.inc, hooks in DuelRunner.cpp / DuelSplit.inc; viewer fof_separate / opp_choice_pick)
- eb0e8d64c C9 partial (Sublime counter-ability plans at S1 trigger sites; GameEngine CastTrigger skips site.countered)
- 86a9a4cd4 tests test/unit/test_w3_modal.cpp; test_ctl_p4 Cryptic duel counts 6->9, 3->5; cards.json notes

## Remaining / deferred (named)
- C9-OPEN: R3b opens S1 menus; InlineTrigger sites do not read site.countered.
- opp_choice_split (true split route of the FoF separator), FOF-RESPONDER-CAST, `opp_choice` wire message (with R4).
- STEAL-RETURN, STEAL-ATTACH; MODAL-ANSWER opp-draw partial; non-decking engine opp draw (ledger Q3).
- kModalRegenerateWired flips when P9 is stacked.
- Merge order: P4 -> LDF (wire v2) -> P8 (OpponentChoice.h; DuelModal.inc uses __has_include) -> MODAL (wire v3, superset hunks).

## First compile: `-tc='W3-MODAL*'`, `-tc='P4*'`, duel identity (300), a steal duel SP vs inproc.

## USER rulings given (verbatim)
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (2026-12-22)
- "EE attacks with the animated Parallax Wave every turn unless the opponent has a hexproof creature or a punisher" (2026-12-24)
- Wizards legend rule: "Yeah, I think it's fine to just keep the card when you have a legend. I don't think there is any benefit to keeping the token in the deck." / "Technically that should probably be a provider prune rather than a forced decision, though, since it is possible some other deck could have a reason to keep the token."
- U1 default (a): the exchange runs in the responder's process with one nested `window_x_op` message.
