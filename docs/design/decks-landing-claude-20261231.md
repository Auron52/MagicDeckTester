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

- Release and unit builds pass. Lazy-storage parity: 14 paired jobs, digests and units identical. Storage verifier:
  about 121 M entries, 0 mismatches. Scenarios 935 / 935.
- Smoke (`MTG_PGO=0`): only FiveColour moves (Oko / opponent lock; no searched game slower) + 4 new Curses keys.
- Unit suite: my cast-discard barrier expanded every lazy fan on the default-true deck trait; fixed in `a2207e65eb`
  (site scan first). Two test repairs in the same commit.
- PW discard buckets, bucket bottoming, action compaction and the lock bound are merged and default ON (the ledger line
  saying the buckets are not built is stale).

## Cleanup owed after landing

- `MTG_PB_LAZY_DIG`: upstream runs the cast-trigger target axis last, so no `kFanCastTrigger` fan exists when the dig
  axis runs and its lazy branch cannot fire. The trigger axis holds the product instead. Delete the dead path.

- `./build.sh pgo` on the whole suite: `gen_grozoth` (d5 b20, no keep table) ran two games for ~55 min each and took the
  training batch past a 17 GB cap (2026-12-31 13:30 UTC). ~80% of Grozoth's time is mulligan bottoming. Until it has a
  keep table, either train on named decks or cap that job. This landing trains on five named decks.

## Running (2026-12-31 15:00 UTC)

- PGO build done (src `3ef809c271`). Curses profile done (43 min, rc 0; one real discard in its games).
- Planeswalkers profile: relaunched from its own checkout `.claude/worktrees/pw-profile-run-20261231-claude` (its own
  copy of the binaries) by `claude-land/pw-prof.sh`. The first run fell to ONE busy core: held workers' jemalloc arenas keep
  their freed pages, so RSS never dropped below the admission line. `MALLOC_CONF=background_thread:true,dirty_decay_ms:1000`
  fixes it from the environment. Now the default in `scripts/analyze_deck.py`.
- Triple Triad profile: aborted after 68 s on the blinked-Aura hard stop (a stolen Felidar Guardian blinking our Utopia
  Sprawl). Now modelled (`ChooseBlinkedAuraReturn`). Rerun queued behind PW from its own checkout
  `.claude/worktrees/triple-profile-run-20261231-claude` by `claude-land/triple-prof.sh`.
- The cost gate (`cost/run.sh`) must be relaunched once all three profiles exist, on a binary with the Aura fix.

## Next, in order

4. PGO build, then the Stage 4 profiles one at a time: Curses, Triple Triad, Planeswalkers.
5. Cost bar (at most 0.65x Hinata wall), held-out A/B, slower-game recovery, budget-0 rows.
6. Claude-play sweep, viewer checks, `verify_deck.py`, suite rows, then land through the push queue.
7. After all have landed: Coin Flip Fiery target, then bucket bottoming, then mulligan profiles.
   USER 2026-12-31: "this is certainly pointing more toward us needing to work on the mulligan profiles. Maybe we should
   also try to enable the discard heuristic bottoming for any tough decks like this in the meantime?"
   Policy already written, so measure and opt in: Donate, Buyback, Coin Flip, Recursion. Draft awaiting USER review: Last
   Stand. Drafts awaiting USER review: Panglacial Ramp, Flicker, Grozoth (`discard-bucket-drafts-panglacial-flicker-grozoth.md`, 2 questions each). Not started: Firebreathing, Cipher,
   Green Stompy, Modern Auras. Gods is as slow (85-140 s/game in smoke) but spends 0% on bottoming.
