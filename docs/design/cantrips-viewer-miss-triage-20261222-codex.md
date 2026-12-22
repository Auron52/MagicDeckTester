# Cantrips viewer miss triage — 2026-12-22 Codex

Objective: diagnose full-deck Stage 5h Fiery Inscription HARD_MISS / nonprogress in seed 96930001, identify exact source cause and minimal concrete repro, and propose repair. No source edits or changes to live audit.

## Handoff and ownership

Owner: `/root/cantrips_viewer_miss_triage` (active). Same-type backup: root explicitly acknowledged repository and tool access, and checks ownership via root timer 303 (due 13:03 UTC). Active-turn status timer is being armed; timers cannot wake a closed host, so this owner keeps the turn active until the bounded diagnosis finishes.

Current stage: instructions read; inspecting preserved replay and repaired source read-only. No launched engine process.

Owned paths: this document and `build/scratch/cantrips-viewer-miss-triage/`. Root owns the private-tree Python driver, all source/runtime/profile/matrix/reference files, and live viewer audit PID 39064; none may be edited or stopped. Primary source a7bb is frozen for the no-trade study. Repaired source: `.claude/worktrees/cantrips-priority-replay-20261222-codex` HEAD 35a60aee2. Executed CLI: `build/scratch/cantrips-analysis-20261222/priority-repair/mtg`, SHA256 abd28fda6d254474064e7b205febb01159fdf9e519403399b4f6ccedcb0f5265.

Next action: inspect `build/scratch/cantrips-analysis-20261222/viewer-miss-seed96930001.json`, trace emitted plan index versus executed plan construction, and run at most a bounded one-slot replay if needed. Any replay uses `bash scripts/box_lane.sh --slots 1 --cap-gb 2 -- ...`. Long processes, if any, require a completion waiter and separate two-hour timer.

Commands completed: `cat CLAUDE.md && cat AGENTS.md`; read authoritative `.claude/skills/{analyze-deck,mtg-rules,mtg-ai,coding-conventions}.md`. No engine evidence yet.
