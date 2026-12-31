# Deck landings: Planeswalkers, Curses, Triple Triad (Claude checkpoint)

Owner: Claude session started 2026-12-31 10:50 UTC, taking over from
`codex-to-claude-handoff-20261231.md` (on `wip/cantrips-ckpt-20261228`).

Tree: `.claude/worktrees/triple-land-scry-lazy-20261231-codex`, branch
`wip/decks-land-20261231-claude` (pushed). Scratch: `build/scratch/claude-land/` in PRIMARY.

## What changed against the Codex plan

- The candidate was 153 commits behind the shared branch. It is rebased FIRST, so profiles, cost and
  quality runs are measured on the code that lands. Codex planned to profile the frozen old source.
- The archive-before-overwrite step is not needed: nothing old is overwritten. The old worktrees are
  untouched and the V7 build tree is kept as `build/wt/triple-land-scry-lazy-20261231-codex.v7-evidence`.
- Pre-rebase candidate: `wip/decks-pre-rebase-20261231-claude` (local); V7 payloads are also on
  `origin/wip/triple-land-scry-v7-20261231`.

## Done

- **Triple memory growth, measured.** Seed 23261666 gi436, d5 b20, one worker, same binary:
  `MTG_PB_LAZY_LAND_SCRY=0` passes 7 GB in 22 s and aborts; `=1` finishes the game (no win by T8) in
  181 s at a 1.32 GB peak. Output: `build/scratch/claude-triple-mem-20261231/`. One game, one worker:
  the 1000-game profile run still has to prove it fits.
- Rebased onto `70f62f589f`; 18 conflicted files resolved, syntax-clean.

## Next, in order

1. Release build, focused units, scenarios.
2. Play parity of the lazy rows (`=0` against `=1`) on decks that hold scry lands or legends.
3. Full `mtg-test`, smoke with every moved deck explained.
4. PGO build, then the Stage 4 profiles one at a time: Curses, Triple Triad, Planeswalkers.
5. Cost bar (at most 0.65x Hinata wall), held-out A/B, slower-game recovery, budget-0 rows.
6. Claude-play sweep, viewer checks, `verify_deck.py`, suite rows, then land through the push queue.
7. After all have landed: Coin Flip Fiery target, bucket bottoming, then mulligan profiles.
