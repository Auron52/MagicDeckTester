# duel-ee-forensics handoff (2026-12-11 ~11:05 UTC)

## Done
- Report committed and pushed: wip/duel-ee-forensics e5319d04b, docs/design/duel-ee-creature-loss-forensics.md
  (summary, classification tables, mechanisms M1-M4 with evidence, keep-policy input, burn, ranked fixes,
  watch list, 105-row per-duel appendix).
- Scripts + scratch: build/scratch/duel/forensics/ (ee_set2.py -> set2.json; classify.py -> set2_cls.json;
  followup.py; ab4.py -> ab4_rows.json; keep_mc.py; appendix.py; narrate.py; steps.py).
- Probe 1 (stompy e072_g05, MTG_FD_TRACE + MTG_TRACE_SOLVE_TURN=4): reproduced set2 (a 707a3e9a01a39673,
  b 981ee336c7c5d89d). T4 root committed Presence (win=8) over Opalescence; the projection never shows EE dying.

## Running (own experiment, small-job lane, 2 slots; kill at will)
- Probe 2: critter e196_g15, same trace flags. run.sh PID 3436043, box_lane PID 3438714, mtg PID 3438723.
  Output: build/scratch/duel/forensics/probe/B9__critter__e196_g15.{out,err}. DONE marker: probe/DONE (rc in probe/rc.txt).
  Its T4 trace is already read (lines ~7700-7710: LINE win=16, no-win NOT proven, FALLBACK lookahead, Grove+Exploration).
- Remaining: check that its [duel] digests equal set2 (a 7d518f413175f4df, b 35f3aad60f8baa80). If they match,
  add one line to the report's M1 critter bullet; if they differ, flag it.

## Open / not done
- Optional: confirm in code that the own-turn projection's opponent turn has no begin-combat loop (read so far:
  TurnSolver.cpp opponent_turn ~87305: t_opp_combat, then PerformWaveOpalSweep at the end step; DuelChannel.cpp
  ~2229-2254: the lookahead combat uses Wave single exiles with wave_left only).
- No engine code changed. Nothing pushed to feature/control-mode. No USER rulings were given beyond the brief.
