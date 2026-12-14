# duel-telepathy-land handoff (2026-12-12 ~22:45 UTC; landing agent #1 -> next agent, on the parent's order at ~254K)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-telepathy-land`, branch **wip/duel-telepathy-land**.
Scratch `S=/workspaces/MagicDeckTester/build/scratch/duel/tpland`. Read first: the brief's rules (CLAUDE.md), this
file, `docs/design/duel-nc.md` 7.7 / 7.8, `logs/duel/duel-telepathy-handoff-3.md` (older Telepathy handoff).

## Done (rebased on origin/feature/control-mode 707b6c85b, no merges; pushed at f5b18682f + this handoff)
- 25f1ab45d Telepathy (was afd6e7c7f). The DuelWire.cpp `public_known` hunk dropped out automatically (identical to
  nck's 6c2bfeebd). BatchRunner conflict resolved: kept nck's `a_nc_k`/`b_nc_k`/`a_fov_k`/`b_fov_k` and added
  `start_perms`. The HiddenLibrary change (a library reader's view excludes the hand cards known public / revealed)
  is KEPT. Its commit message still says "UNVERIFIED: never compiled ... m_public_known on the duel wire": stale
  wording, left as is.
- 1da394eaf, 2bc936c5f, 34a831cf9, 11f0404f6, a8d5216d3, 85d2c0fa2: the rest of wip/duel-telepathy, picked cleanly
  except for doc conflicts (resolved: control-mode's 7.7 text kept, 7.8 appended).
- f5b18682f NEW: Telepathy in the split viewer process (the USER's "duel-viewer must act the same"):
  - DuelWire ExportOf: `known_hand` = the WHOLE hand, in order, while `HandRevealed(s,0)`.
  - DuelProc ImportScratch: `s.battlefield = e.perms` is set BEFORE `Determinise`, so the scratch's HandRevealed
    sees the projection and keeps the hand whole. Determinise reads nothing else of the battlefield.
  - DuelSplit Half(): `MarkRevealedHand` after Project, at every window and after the turn, as RunDuel. The window
    marks go through a `TelepathyWindow` wrapper (thread-locals `t_tp_real` / `t_tp_inner`) around whatever hook the
    peer installed, and only while X's hand is revealed at turn start.
  - `start_perms` added to SideToJson / SideScalarsFromJson (only when non-empty) and to SplitBegin.
  - New unit test in test_duel_proc.cpp: "a revealed hand (Telepathy) crosses the split whole".
  - duel-nc.md 7.7 / 7.8 updated.
  - With no Telepathy on the battlefield, nothing changes.

## Silvergill draw-log fix: WRITTEN, NOT YET COMMITTED (the gate chain commits it after the binT build)
- The patch is `S/silvergill.patch` and the commit message `S/silvergill.msg`. It touches `src/core/SpellEffects.h`
  `DrawTriggeredNow`: a `g_reveal_logger->LogDraw` per drawn card, with the play sink's speculation guard and
  `drawn > 0` (a dredge is not logged).
- It covers the whole TriggeredDraw family, not only Silvergill: etb_self_draw, own_creature_enters_draw,
  draw_on_other_subtype_enter and draw_on_equipment_etb.
- Cards in the family: Silvergill Adept, Spreading Seas, Ice-Fang Coatl, Arcum's Astrolabe, Blood Sun, Enduring
  Innocence, Garruk's Packleader, Guild Summit, Kili, Puresteel Paladin, Vaultborn Tyrant.
- Suite decks running them: merfolk, snow, beasts, stompy, kittyv3, martyr, mazesend (plus their 2hg keys). Blood Sun
  is not in the suite.
- Play is unchanged; the play DIGEST moves.
- In the duel smokes, merfolk / snow (and any deck with these cards) .wins digests will move too. So the duel identity
  and smoke gates must use binT, the build WITHOUT the fix (the chain does this).
- If the chain dies before committing it: `git -C <wt> apply S/silvergill.patch`, then commit with `-F S/silvergill.msg`.

## Running: S/chain.sh, PID 4031651 (setsid; DIRECT runs, because the box lane was head-of-line blocked by a cap-10 job)
1. It builds binT: `buildT.log`, then `S/build.DONE` (rc=), then `S/binT/{mtg,mtg-test,HEAD.txt}`. It is a rebuild of
   the rebased tree at 2 jobs; it was at [3/283] at 22:41.
2. It commits the Silvergill fix (logged in `S/chain.log`).
3. Chain A:
   - unitsT (`S/unitsT.log`, `S/unitsT.DONE`);
   - p1 = identity + K=1 smoke nc_known off + on, pooled, base9 cards (`S/p1`);
   - p2 = agree.json with MTG_DUEL_AGREE=1 and a trace (`S/p2`, `S/p2/tr`);
   - p3 = the NO__ jobs at AGREE=0, plus 4 Telepathy parity pairs, in-process vs `"proc":"split"` (`S/p3`);
   - then `S/A.DONE`.
4. Chain B:
   - the goldfish smoke subset on binT (`S/gfT.out`, `S/gfT.rc`, `S/gfT/`);
   - build binS (`S/buildS.log`, `S/binS`);
   - the goldfish smoke subset on binS (`S/gfS.*`);
   - unitsS;
   - then `S/B.DONE`.
5. At the end it writes `S/chain.DONE`.

Notes:
- The goldfish subset runs in the worktree as `regression.sh --smoke --deck=merfolk,merfolk2hg,snow,beasts,beasts2hg,
  stompy,stompy2hg,kittyv3,kittyv32hg,martyr,martyr2hg,mazesend,mazesend2hg` with MTG_BIN pinned. Both arms share the
  worktree's test/logs, so they run one after the other.
- No waiter survives me: arm ONE `run_in_background` waiter on `S/chain.DONE` (or `kill -0 4031651`).

## Remaining, in order
1. When `S/chain.DONE` exists (or A.DONE first), run `python3 S/compare.py`. Gates that MUST hold:
   - identity 23/23 vs nc/landid;
   - smoke off and on 21/21 vs nckland/smoke1off2 / smoke1on2 (the bin2 = 64eca3393 outputs; the parent's
     reference);
   - AGREE=0 vs AGREE=1 on the NO__ jobs: identical;
   - split == in-process on the 4 PAR pairs, with 0 gap lines;
   - units pass (unitsT and unitsS).
   The agree TP/NO .wins should also equal the old `telepathy/runs/agreeT3` (K=1 is unchanged since then).
2. Agreement numbers:
   `python3 <wt>/scripts/duel_agree_report.py TP=S/p2/batch.err@S/p2/tr NO=S/p2/batch.err@S/p2/tr`. They should
   match handoff-3: TP model seq 163/214 (76%), and 157/174 (90%) with the hand fully known; NO 11/216.
3. Silvergill GT impact:
   - diff `S/gfT/regression_result_smoke.txt` against `S/gfS/...`;
   - list the keys whose digest moves while their avg stays the same (log only), and confirm gfT is GT-clean;
   - report the keys to the parent;
   - do NOT accept GT.
4. If any gate fails, root-cause it. Then update duel-nc.md 7.8 with the landing's gates, commit, push
   wip/duel-telepathy-land, and report the tip, the gates, the agreement numbers and the Silvergill keys to the parent.
   The parent lands it.

## USER rulings (verbatim, from the Telepathy handoffs)
- "Q6: I assume this is correct, since the two have different information? They cannot fully simulate the same lines as a result, though they should match when all information is known. A good test could be for both players start with a copy of Telepahthy out. (which makes the opponents hand be visible) In that case, they should have close to the same information. (except for topdecks after casting cards like ponder."
- "Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not resampled."
- "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
- "We do need the duel-viewer to act the same as normal play."
- "Delete, don't lever."
- On K / per-sample budget: "The last item should not be a question yet."
- Silvergill: open USER question. The parent's default is to fix it in this landing, as its own commit, and accept
  the GT movement. The parent handles GT.

## Rules from the brief
- Push only wip/* branches.
- No timeouts. No `cd X &&`. No rm on variable paths. No pgrep -f / pkill -f.
- Detached runs: `setsid -f`. Never edit a running script in place: chain.sh is running.
- At most 2 threads per run, RSS cap of 6 GB or less, check `free -g` first.
- Never touch references/.
- Hand off at ~250K tokens.
