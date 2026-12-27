# Brief: classify control-mode commits that touch SHARED engine files

Repo: /workspaces/MagicDeckTester (MagicDeckTester, an MTG game simulator). Read-only task: git + code reading.
NO builds, NO engine runs, NO tiers, NO commits, NO pushes, never touch the primary checkout's working tree.
Use `git -C /workspaces/MagicDeckTester -c gc.auto=0 -c maintenance.auto=false ...` for every git command
(never `cd X && ...`, no `timeout`, no `pgrep -f`, never `rm`).

## Context
- `phase-1-2-deck-analyzer` (phase-1-2) is the GOLDFISH branch (one player races to kill a goldfish, a passive opponent).
- `feature/control-mode` is a separate line that added control-scoring (an injected control opponent, job field
  `ctrl_inject` / `ctrl_block`) and a real 1v1 DUEL engine (src/duel/*, src/ai/duel/*, duel providers, NC/hidden-info
  sampling, response windows). Its src tip is `origin/wip/ctl-int9`. Merge base with phase-1-2: 1c5ab04be.
- USER plan (2026-12-27): before the phase-1-2 -> main review, land on phase-1-2 the SHARED rules/engine correctness fixes
  from control-mode that also help goldfish, plus thin default-OFF hooks the duel code hangs off; keep OUT the duel runner,
  duel providers and control scoring. We are writing the tagged list that makes that landing possible.
- "Shared file" = a file under src/ (or tools/play, CMakeLists.txt) that the goldfish build also uses. The duel-only files
  (src/duel/*, src/ai/duel/*, src/core/ControlInject*, ControlSched*, CtrlPerms.h, DuelCensus.h, DuelHooks.h,
  DuelResponseHooks.h, src/ai/DuelDefenderModel*) are NOT shared, but a shared file calling into them is a HOOK point.

## Your input
A slice of `/workspaces/MagicDeckTester/.claude/worktrees/shared-engine-list/logs/control-decks/int9_commits.txt`
(lines given in your task). Each entry: `== <hash> <date> <subject>`, then `F:` = shared files touched (src/ prefix
dropped), `duelfiles=N` = how many duel-only files the commit also touches, `T:` unit tests touched, then up to four
`>` evidence lines grepped from the commit body. Read the full commit message (`git log -1 <hash>`) whenever the subject
and evidence do not settle the tag, and `git show <hash> -- <shared file>` when you need to see whether a shared-file hunk
is gated (e.g. on `ctrl_block`, `ctrl_inject`, `s.duel*`, a duel hook pointer being non-null, an `EnvOn("MTG_...")`
default off, a duel-only caller) or reaches goldfish play. Be efficient: most commits settle from the message; spend
diff-reading on the ones that might be goldfish-reachable fixes.

## Tags (exactly one PRIMARY tag per commit; optional SECONDARY tag when a commit clearly mixes two kinds)
- `RULES-FIX` - a rules/card correctness fix that changes goldfish play or is goldfish-reachable. Cite the CR rule or card.
- `ENGINE-FIX` - a non-rules engine bug fix also reachable in goldfish (replay log, crash, determinism, memory, mana cache,
  search completeness/soundness on the goldfish path).
- `HOOK-OFF` - a thin hook/flag/field in a shared file that is inert unless duel/control is active. Say WHAT proves it
  inert: default-off EnvOn, null hook pointer / null provider, a job field 0 by default (`ctrl_block`, `ctrl_inject`),
  a duel-only call site, a field only duel code sets.
- `DUEL-ONLY-IN-SHARED` - substantial duel/control LOGIC living inside a shared file (not a thin hook): would have to be
  split out to a duel file or kept back when landing. Name the function/area if you can.
- `GOLDFISH-PLAY` - a deliberate goldfish play/search change that is not a correctness fix (a new prune, fold, provider
  rule, search change, perf) that moves or could move goldfish play or cost. (Use this for sound folds/perf changes too;
  note "sound fold"/"perf"/"provider rule" in the note.)
- `CARD-DATA` - cards.json additions/changes. Say "new cards" vs "EXISTING goldfish card changed: <names>" (the latter
  moves goldfish play only if the engine reads the changed key on the goldfish path - say if known).
- `TEST` / `TOOLING` - tests only, build/CMake/viewer/log tooling with no play effect.

## Goldfish effect column (one of)
- `moves-GT` - the commit (or its message) shows goldfish GT moved / play-changed > 0 / GT accepted.
- `identical` - message or code shows goldfish byte-identical / play-changed 0 / inert by construction.
- `unknown` - cannot tell from message + a quick read. Do NOT guess; do NOT run anything.
- `n/a` - tests/docs/tooling only.

## Output
Write ONE TSV file at the path given in your task, one line per commit, in input order, columns separated by a TAB:
`hash<TAB>TAG[+TAG2]<TAB>goldfish-effect<TAB>note`
The note is <= 160 chars: the mechanism in plain words + the inert proof (for HOOK-OFF) or the CR/card (for RULES-FIX), and
a reverted/superseded marker when a later commit in your slice undoes it ("superseded by <hash>"). Keep notes factual.
After the file is written, reply with a SHORT summary (<= 15 lines): counts per tag, and the 5-10 most important
goldfish-reachable fixes (RULES-FIX / ENGINE-FIX / GOLDFISH-PLAY) with one line each, plus anything surprising (duel-only
logic in a goldfish hot path, a change to an existing goldfish card). Do not paste the TSV into the reply.
If your context passes ~250K tokens, write what you have to the TSV, add a line `#HANDOFF next=<hash>` at the end, and stop.
