# Claude checkpoint: Cantrips / no-trade / Donate (2026-12-23)

Continues `docs/design/notrade-cantrips-handoff-20261223-claude.md` (authoritative for history and rules).
Claude claimed the `/root` owner role at 12:44 UTC 2026-12-23. Session cron `3cffeb78` (2-hourly :17,
session-only) covers every chain below.

## Running (12:45 UTC)

| Chain | Where | Claude monitor |
|---|---|---|
| PRIMARY guarded-default build + raw controls (Codex-launched) | `build/runs/notrade-primary-functional-v1-20261223-codex`, parent 427601 | bg waiter on 427601. The box_lane wrapper 427581 is not a Claude child, so its exit is NOT observable: record that gap, do not invent `launcher-exit.json` |
| Baseline400 (Codex-launched) | `build/runs/cantrips-baseline-followup-20261222-codex`, helper 273800 | bg waiter on 273800 |
| Singleton v2 functional (Claude-launched) | `build/runs/cantrips-main-singleton-functional-v2-20261223-codex`, parent 447764, lane wrapper 447750 | bg task records the wrapper's actual exit -> write `launcher-exit.json`; 2h watcher 447857 -> `ROOT_2H_EXIT.json`; then `qualify-raw-functional.py` |
| PRIVATE Windows CI 51332658321 | f294ec226 | `gh run watch` in bg |
| Donate K17 mullgen RESUME (big process, heavy.lock) | worktree `.claude/worktrees/donate-k17-20261219-claude`, `build/scratch/claude-donate-k17/{run.log,DONE}` | bg task; journal copied aside to `build/scratch/claude-donate-k17/journal-aside-resume-20261223/` first. Resumed from journal at 12:43 (426,362 cell-sides reloaded). Cap MTG_RSS_CAP_GB=14 (lane jobs beside it) |
| Donate chain: wait mullgen DONE -> VALIDATION PASSED -> ENUM_CHARGE sweep (heavy.lock) -> value leaf (heavy.lock) | `build/scratch/claude-donate-vl/chain.{sh,log}` | bg task |

## Next

1. PRIMARY collection done -> start the viewer from PRIMARY (Cantrips + Triple Triad references), then the
   no-trade original-fixture probe v2 (handoff "No-trade" section, steps 1-4).
2. Singleton v2 done -> qualify, inspect every failure.
3. Baseline400 done -> qualification + conditional discard follow-up (handoff "Two existing runs" 2).
4. Generation queue after Donate (serial): Coin Flip mulligan profile (in suite, 10 references).
