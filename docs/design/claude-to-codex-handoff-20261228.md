# Claude → Codex handoff: deck landings (2026-12-28 ~20:00 UTC)

Written for: a Codex agent on this machine (same container), taking over from the Claude session "Cantrips and Donate
handoff". Read `CLAUDE.md` first; every rule in it applies (no timeouts, one big process, push queue, references, no
greedy in the search window, never kill a user-requested run past 10 min, never block on a question).

The longer running history is `docs/design/cantrips-claude-checkpoint-20261223.md` (snapshots 1-20). This file is the
current state and the order of the remaining work.

## 0. What the USER asked for (verbatim, 2026-12-28)

- *"For now let's focus on all of the possible items you can think of to land various decks and get them running in
  the viewer. Once we are done with that we may start a mulligan profile for a deck that has 10 references already. We
  don't want to be idle either way."*
- *"Please continue autonomously overnight."*
- On keep tables: *"Let's queue up some attempted work on improving the keep table using the discard heuristic as
  well."* / *"The first step before that is to have the heuristic cover keeps. Then we can move to the tiebreak idea."*
  / *"(covering keeps when we don't have a table yet)"*

Standing USER rulings still in force (from earlier sessions, recorded in the checkpoint):
- **No mulligan profile for ANY deck until Cantrips, Planeswalkers, Curses, Wild Pair and Triple Triad have all
  landed.** After that, the profile deck is the USER's pick among decks with no keep table and ≥10 references:
  Blood Sun 12; Panglacial Ramp, Modern Auras, Firebreathing, Donate, Coin Flip, Buyback 10 each. Default if no answer:
  resume the PAUSED Donate K17 generation (81%, resume doc on `wip/donate-k17-paused-20261222`).
- Every deck gets an AI-drafted FULL cast order (every card, one per line, no ties) and discard BUCKETS for USER
  review; bucket bottoming ships per deck before it has a keep table.
- Cost bar for suite entry: ≤ 0.65x Hinata wall per real game, excluding bottoming (`scripts/suite_gate.py --cost`).
- Curses: list = PRIMARY's untracked `decks/Curses/Curses.cod`; N=4 in 1v1, N=5 in 2HG; transmute: Misfortunes first,
  else Thirst. Wild Pair: M2 OFF.
- Report actual numbers to the USER, not doc pointers.

## 1. Already landed today on `phase-1-2-deck-analyzer`

| Commit | What |
|---|---|
| `ced176e98` | Cantrips (bucket bottoming shipped) |
| `c33d6c797` | Cantrips B/C + Wild Pair code and suite rows (Wild Pair cost 0.113x Hinata) |
| `149964dc3` | MSVC fix (`near`/`far` locals renamed in `test/unit/test_wildpair_rulings1226.cpp`); Windows CI run 52300725638 GREEN |

PRIMARY (`/workspaces/MagicDeckTester`) is on local branch `primary/phase-1-2-20261228` tracking
`origin/phase-1-2-deck-analyzer`, with local checkpoint-doc commits on top (also on `origin/wip/cantrips-ckpt-20261228`).
Leave PRIMARY's untracked `decks/Curses/`, `decks/Planeswalkers/`, `build.lock`, `run4.pid` alone.
Viewer: Cantrips and Wild Pair are listed.

## 2. IMPORTANT: processes that belong to the Claude session

These were started by the Claude session or its subagents. **If the Claude session is closed they may die with it.**
Check each with `kill -0 <pid>` / `ps` before relying on it.

| Job | PID / how to check | Output / marker | Notes |
|---|---|---|---|
| **Planeswalkers Stage 4** (`analyze_deck.py`, holds `build/claude-box.lock`, cores 0-19, cap 18) | python 738193, mtg-analyze 738218 | `build/scratch/claude-planeswalkers/stage4.{json,err}`; `stage4.done` = finished (`rc=`) | Started 10:15 UTC. 650/1000 card-score games at 19:15, long tail (single games 15-90 min). Script: `stage4_f7.sh`. If it died: rerun that script (it rebuilds, takes the box lock). It is the input to the PW landing. |
| **Play viewer** on :8080 | `ps aux \| grep tools/play/server.js` | `build/scratch/claude-cantrips-20261223/viewer.log` | If it is gone, restart it FROM PRIMARY ONLY: `cd /workspaces/MagicDeckTester && MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups ./play.sh --no-open`. Check `python3 scripts/check_references_safe.py` first. |
| Curses chain3 (Stage 4 on cores 20-27, then a p3 batch on 20-31; holds `build/claude-side.lock`) | pid 1119756 (see `build/claude-side.lock.owner`) | `build/scratch/claude-curses/land/chain3.DONE` | See the Curses handoff. |
| Coin Fiery round 3 (build, then a 500-game A/B on the side slot) | see `build/claude-side.lock.owner` when it takes the slot | `build/scratch/coin-fiery-ab/r3*` | May not have started; see the Coin handoff. |

**Box layout used:** `build/claude-box.lock` = the ONE big process (owner line in `.owner`); `build/claude-side.lock`
= side slot, `taskset -c 20-31`, `--threads 12` (batches ignore taskset), `MTG_RSS_CAP_GB=4`, light runs only; builds
`flock build/claude-build.lock env MTG_BUILD_JOBS=4 ./build.sh release [-- --target X]`. Box: 32 threads, 23 GB RAM.
Planeswalkers single games peak 1.4-3.0 GB; it OOM'd 5 times at higher worker counts (do not raise its cap or workers).

## 3. Work streams and their handoff files

Each Claude agent was asked to commit and push its branch and write a handoff file. Read the handoff before touching a
stream. Worktrees are under `/workspaces/MagicDeckTester/.claude/worktrees/`.

### 3a. Planeswalkers landing: `wip/pw-land-20261228` (worktree `pw-land-20261228`)
- Handoff: `.claude/worktrees/pw-land-20261228/logs/planeswalkers/landing-handoff.md`.
- Engine work (F6 Oko identity fold `MTG_PW_ELK_IDENTITY_FOLD`, F7 Food count fold `MTG_PW_FOOD_SOURCE_FOLD`, both ON)
  is on `wip/planeswalkers-20261224-claude`; F6/F7 change play, so the landing needs a smoke + regression GT accept.
- Waits on Stage 4 (`stage4.done`) for the profile, then the cost probe (`suite_gate.py --cost`), suite rows, landing.
- Open USER sub-question (default no): Bolas +3, also offer our own Oath after opponent targets when the plan recasts
  an extra Oath?

### 3b. Curses landing: `wip/curses-land-20261228` (worktree `curses-land-20261228`)
- Handoff: `.claude/worktrees/curses-land-20261228/logs/curses/landing-handoff.md`.
- Steps: rebase, build, units, Stage 4 profile, Stage 5, the ab2hg A/B, suite rows, cost probe, backstop, landing.

### 3c. Triple Triad toward the suite: `wip/triple-land-20261228` (worktree `triple-land-20261228`)
- Handoff: `.claude/worktrees/triple-land-20261228/logs/triple/landing-handoff-20261228.md`.
- Gap list, a tutor-stack prune, two completeness gaps, a crash being bisected, then the cost probe.
- **Triple runs have OOM'd the box:** every Triple engine run goes on the box lock with `MTG_RSS_CAP_GB=17`.

### 3d. Coin Flip: Fiery Gambit searched target: `wip/coin-fiery-target-20261228` (worktree `coin-fiery-target-20261228`)
- Handoff: `.claude/worktrees/coin-fiery-target-20261228/logs/coin-fiery/handoff.md`; results also in
  `docs/design/analysis-Coin Flip.md` on that branch.
- The fix removes a greedy target pick (completeness: cannot be reverted, only made cheaper).
- Round 2 (989c54f64) vs base 1c03cf1c4, 500 games (400 std seed 61001+c, 100 2HG seed 62001+c, life 30, 2 heads; d5
  b20; MTG_PGO=0): net **+4 / 0** turns (std / 2HG), 4 slower, 0 faster, units 1.063x, peak RSS 3.93 GB vs 2.08 GB.
  All 4 slower games recover (gi240, gi304 at b80; gi49, gi369 at d8 b0). FAILS the "net ≤ 0" bar.
  With `MTG_FIERY_OPPOSING_DOMINANCE` (default OFF, USER's call): +2 / 0, 1.040x, 1.89 GB.
- Round 3 (in progress): find sound identity folds / budget re-prices that bring net to ≤ 0, rerun the 500-game A/B.
- Output: `build/scratch/coin-fiery-ab/r2/` (round 2), `r3*` (round 3).

### 3e. Keep-via-buckets (keep rule for decks with NO keep table): `wip/keeptable-discard-20261228`
- Handoff: `.claude/worktrees/keeptable-discard-20261228/logs/keeptable-discard/handoff.md`; design
  `docs/design/keep-table-discard-buckets.md` (on the branch). Flag `MTG_KEEP_VIA_BUCKETS`, default OFF.
- **Step 1 DONE** (a10c49370). A/B 9,468 games, d5 b20, both arms with bucket bottoming:
  - Cantrips: differing games std +0.073 (se 0.046), 2HG +0.095 (0.049) turns, i.e. the rule is slightly WORSE;
    the losses come from mulliganing 7-card 5-landers (n=282, +0.106) and m1 mulligans (+0.33 / +0.44).
    It is cheaper on those games (14.0 s vs 26.1 s std).
  - Wild Pair: neutral (std +0.032, 2HG -0.032).
- Step 2 (tie-break with a keep table) not started; blocked on the USER's Q4 below.

### 3f. Not in flight, queued
- Multi-deck bucket-bottoming screen (Modern Auras, Buyback, Donate, Blood Sun; Coin Flip after its buckets are
  approved) + Blood Sun regression wall. Good side-slot work when the slot is free.
- Wild Pair: `docs/design/wildpair-m2-deferred.md` (main-2-rooted Griselbrand repeat fails even with M2 on).

## 4. Landing procedure (parent's job; subagents never push the shared branch)

For each landing-ready branch: `python3 scripts/push_queue.py join` → keep working → `wait` (background) → at your turn:
`git fetch && git rebase origin/phase-1-2-deck-analyzer`, `python3 scripts/check_references_safe.py`, rebuild
(`./build.sh`, mtg + mtg-analyze only), smoke scoped by `python3 scripts/landing_scope.py` and regression under
`push_queue.py hold -- …`, classify each slower game (b80/b320 ladder, then d8 b0), `--accept`, `python3
test/check_gt_logs.py`, `push_queue.py land`, then watch Windows CI in the background (`gh run watch <id> --interval 60
--exit-status`). Afterwards: in PRIMARY `git pull --rebase`, `./build.sh`, restart the viewer from PRIMARY (§2), confirm
the deck is listed. Batch ready decks into one landing where possible.

## 5. Order of remaining work

1. Keep Stage 4 alive (§2); when `stage4.done` appears, report peak RSS + rc and continue the PW landing (3a).
2. Land Curses (3b) and PW (3a) as each becomes ready (§4); restart the viewer after each.
3. Triple Triad (3c) toward suite entry (cost bar), then land.
4. Coin Fiery round 3 (3d); land only if net ≤ 0 or the USER rules on Q2 below.
5. Side slot idle → multi-deck bucket screen (3f).
6. When all decks have landed: tell the USER, then start the mulligan profile (USER's deck choice; default Donate K17).
7. Session close: `python3 scripts/check_references_safe.py` must exit 0.

Status timers: CLAUDE.md "Codex IDE equivalent" (PID-based waiter, 2-hour status check).

## 6. Open USER questions (repeat in every summary; none blocks work, defaults in effect)

- **Fiery Q1:** `MTG_FIERY_OPPOSING_DOMINANCE` default ON? (sound only in goldfish). Default OFF.
- **Fiery Q2:** land the fix at net +4 / 0 if round 3 cannot reach ≤ 0? Default: hold until the USER rules.
- **Fiery Q3:** review the drafted target order: opposing creature > our creature surviving 3 > off-list own creature >
  Imperial Recruiter > Krark > Yusri > Frenetic Efreet > Tavern Scoundrel. Default: as drafted.
- **Fiery Q4:** memory pools are sized from total RAM, ignoring `MTG_RSS_CAP_GB` (pre-existing). Default: report only.
- **Keep rule Q1:** Cantrips 7-card keep range 2-5 lands? (data: keeping 5-landers is better). **Q2:** Cantrips
  1-landers at 5 cards: keep or mulligan? (neutral). **Q3:** Wild Pair rule OK as drafted (Bloom counts as a source;
  plan card + green source)? (neutral). **Q4:** which keep-table deck first for the tie-break? Default Five Colour.
- **Coin Flip buckets CF-1..CF-7** (`docs/design/discard-buckets-coin-flip-draft.md` on `wip/coin-buckets-draft-20261228`).
- **Bucket drafts:** Firebreathing F-1..F-3, Cipher C-1..C-3, Green Stompy G-1..G-3.
- **Enchanted Evening:** make the Wave change on `feature/control-mode` ourselves? Default no.
- **PW Bolas +3 own Oath** (3a). Default no.
- **Mulligan-profile deck** after all landings. Default: resume Donate K17.
