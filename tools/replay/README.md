# Game Replay Viewer

A zero-dependency, client-side viewer for the simulator's per-game JSON logs. Step through a
simulated game like a real board so you (or anyone) can flag plays that look like
card-implementation or AI-decision bugs.

## Use

1. Open `tools/replay/index.html` in a browser (no server needed — `file://` works; it's pure
   client-side, file-input + drag-and-drop).
2. Drag a game-log `.json` onto the page, or click **Open game log**.

Sample logs are in `logs/replay_samples/` (a clean turn-4 combo win, a slow turn-7 grind, and a
no-win brick — from `decks/Hinata.cod`, seed 7000).

## What you get

- **Board playback** — a board picture per step with transport controls (⏮ ◀ ▶/⏸ ▶▏ ⏭, a
  timeline slider, and a speed selector) plus keyboard (←/→ step, Space play/pause, Home/End).
- **Board laid out like a real game** — non-land **Permanents** on top, **Lands** underneath,
  **Hand** below, with both life totals and the step's non-cast actions in the lifebar.
- **"Cast this step" zone** (right) — each spell cast at the current step as a card image with
  the mana paid.
- **Card images via Scryfall** — opening hand and every mulligan attempt render as thumbnails;
  **hover any card** anywhere to see the full card (read the real oracle text vs what the sim did).
  No API key; images are lazy-loaded and browser-cached.
- **Tapped permanents render rotated 90°** — lands tapped for mana, mana rocks/dorks whose
  ability fired, and attackers all show sideways (from the log's per-permanent `tapped` state).
- **Chosen X** on `{X}` spells — Crackle with Power / Reality Spasm show `X=N` next to the mana
  paid (and the mana now reads as the resolved cost, e.g. `{8}{R}{R}`, not a stray `{X}`).
- **Scry/dig reveals** — Ponder/Preordain/Scry etc. show the cards they looked at in the
  "Revealed" panel (right), each marked **▲ top** (kept on top) or **▼ away** (bottomed/binned).
  Ponder is reorder-or-shuffle (never bottoms); a shuffled Ponder is labelled "Ponder (shuffle)".
- **Opponent's side** — the opponent's permanents (Forbidden Orchard tokens, scheduled spawns,
  modelled opponent lands) render across the table above your board, so spell targets are visible.
- **Spell targets** — each cast shows `→ opponent` / `→ you` / `→ CardName (opp)` so you can see
  exactly what Crackle with Power (etc.) is pointed at.
- **Playback speed** — Very slow → Very fast in the transport bar (the slow end is good for
  stepping through a combo turn).

## Generating logs

Any run with `--log-dir` emits one JSON per game (deterministic by seed + game index, so a
flagged game is exactly reproducible):

```
./build/Release/mtg decks/Hinata.cod --games 30 --seed 7000 --depth 5 \
    --budget-ms 20 --max-turns 8 --threads 0 --log-dir logs/hinata_games
```

## Log schema notes

- `boardAfter.battlefield` / `boardAfter.opponentBattlefield` are arrays of `{card, cardName,
  tapped}` objects (cardName lets the viewer label tokens, which have no deck card number).
- `CAST_SPELL` actions carry `manaPaid` (resolved cost string), `chosenX` (for `{X}` spells),
  and `targets` (`[{kind:'player'|'permanent', who:'you'|'opponent', card, cardName}]`).
- `REVEAL` actions carry `source` (the spell), `lookedAt` (`[{card, cardName}]` in look order),
  `kept` (card numbers kept on top) and `bottomed` (numbers sent to bottom / graveyard).
- `ABILITY` actions carry `card`/`cardName` (the source) and `ability` (description). Logged for
  audit; the non-tap visual is not drawn yet (mana taps are already shown via `tapped`).

## Review mode — references where the search beat your line

```
python3 scripts/ref_review.py build     # find + localise + lay out the games (logs/ref_review/)
./review.sh                             # http://localhost:8090
python3 scripts/ref_review.py status    # the same table in the terminal
```

`build` plays every saved reference in `references/` with the shipped search from your exact opening
hand, in one pooled batch, and keeps each game the search wins **earlier**. `references/suboptimal/`
is not reviewed: a game there is your note that the viewer would not let you reach the optimal turn,
so the search beating it is expected (`ref_bench.py --suboptimal --require-beat` checks that). For each one it then hands the search *your* board at the start of each of your turns:
that **hand-off ladder** shows the turn(s) on which your line lost ground (the search's win turn from
your board gets worse across them). The ladder is run a second time under the engine's
**non-clairvoyant** search (`MTG_NC_SEARCH=1`). If a blind search also gains on that turn, the hint
is `likely-misplay`; if it doesn't, `likely-clairvoyance`. It is only a hint.

The review page lists the games. For each one it shows the ladder and **your game and the search's
side by side, turn by turn**: identical turns fold away, the lost turn is highlighted, and cards one
side holds and the other does not are outlined. The right column can be the search from turn 1, or
"your turns 1..k-1, then the search", which is the cleanest comparison because both columns share
the same board up to turn k. Each log also opens in the ordinary step viewer (`index.html?log=…`).

Settle each game one of four ways (keys `1`–`4`, `j`/`k` to move between games):

- **Promote search line**: the line in the right-hand column (the search from turn 1, or your
  turns 1..k-1 then the search) becomes the reference for this game. `scripts/ref_promote.py`
  replays the game in the play engine and picks, at each main-phase frame, the plan that does what
  the search did. It writes the result only if the engine-written file wins on the search's turn and
  replays as a literal reference. Otherwise it refuses, says why and at which turn, and you can
  replay that game yourself. Your own line is kept byte for byte at
  `references/review/replaced/<deck>/human_s<S>_gi<G>.json`. That is outside every `claude_s*_gi*.json`
  glob, so nothing replays or benches it, but the reference safety scan still covers it.
- **Clairvoyance**: the search's line needs to know the library.
- **Bug**: the search's line relies on an engine defect (name it in the note).
- **Replay manually**: your line is beatable but not this way. This is just a marker; re-save the
  game yourself in the play viewer.

The note is saved with the verdict. To change a note later without touching the verdict, which is the
only way for a promoted game, edit it and click **Save note** (Ctrl+Enter). A note you have not saved
is kept in the browser across re-renders and reloads, and the box says so.

Verdicts (and promoted references) are saved to the tracked `references/review/verdicts.json` /
`references/` and protected like reference games: a backup outside the repo, a commit to
`references-autosave`, and a push. So `review.sh`, like `play.sh`, refuses to start from a temp
directory or a linked worktree. Each verdict records the search line it judged; after an engine
change, a game whose search line moved shows its verdict as **stale** for re-checking.

`logs/ref_review/<ref dir>/<game>/` holds `human.json` (your game as a replay log: its boards are exact,
but replaying a choice stream does not log the plays, so the page reads your plays from the reference's
decisions), `search.json`,
`handoff_T<k>.json`, a copy of the reference, and `review.json` (the ladder, hints and pasteable
repro commands). Re-run `build` after an engine change; verdicts carry over, and finished engine games
are cached (keyed by the command and the engine), so a rerun only plays what changed. Games become
reviewable as soon as their own ladder is in; the page shows a build in progress and fills in the
non-clairvoyant hints as they land (on the combo decks those take the longest).

## Duel replays (engine vs engine, 1v1) — `/duel-replay`

A step-through of a whole DUEL, both players, one action per step, so you can judge each side's play before playing
against the engine (USER 2026-12-09). It is served by the play server, so it runs from the primary checkout:

```
MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups ./play.sh     # then open
http://localhost:8080/duel-replay
```

- **Picker**: set → opponent deck → duel (`s<EE seed>-<opp seed> · EE win/loss · R<rounds>`, `✎n` = feedback
  entries). The set picker lists each set's label, size and EE W-L; the set with the lowest `--order` opens first
  (set3 = the non-clairvoyant engine at the interim K = 4, then set2 = non-clairvoyant K = 1, then set1 = clairvoyant
  cand11; all three replay the same 105 seed pairs, as
  different games, so each set's replays have their own feedback keys). `?file=<set>/<path>` opens one directly. A `_duel.json` can also be dropped on the page (feedback then needs the
  server).
- **Board**: the opponent (B) on top, Enchanted Evening (A) below, both hands visible; **hide opponent's hand** shows
  EE's view (B's hand as card backs, B's draws and mulligan hands unnamed). Life with the change from the previous step,
  library and hand counts, permanents (tapped rotated, counters, P/T on creatures, new this step outlined green, the
  cards the action names outlined gold), lands, graveyard, exile. The acting side is framed in its colour; the action
  banner between the boards says who did what, with the card images.
- **One action per step**: mulligan / keep, draw, land, cast (mana paid, X, targets), ability, scry/reveal, the attack
  declaration, the defender's blocks, each response-window decision of the non-active side (Parallax Wave exile, Force
  of Vigor cast, or a HOLD = the window passed), combat damage, end-of-turn fetch cracks / gifts, the end of each turn,
  and SYNC (the other side applying what crossed the channel: life, exiles, returns).
- **Transport**: ←/→ one action, Space auto-play, Home/End, `N`/Shift+`N` next/previous turn, `a`/`b` next decision of
  A/B (Shift = previous), slider, clickable timeline on the left.
- **Auto-play speed is configurable**: Very slow (5 s per action) / Slow (3 s) / Normal (1.8 s) / Fast (1 s) / Very
  fast (0.5 s) / Turbo (0.15 s). A change applies at the next step, and the choice is remembered across sessions
  (browser localStorage, with the hide-hand and stop-at settings). **stop at A / stop at B** pause auto-play at that
  side's next decision.
- **Timing caveat**: the non-active side's hidden zones come from its own state, which takes in what happened during
  the other side's turn only at SYNC -- a Force of Vigor cast in a response window leaves its hand (and the pitched
  card its hand) at the SYNC step after that turn; its battlefield and life are live (the active side's view). Where
  the live view has already moved one of its cards (a Parallax Wave exile that came back, an Aether Vial put, a card
  milled and exiled in the active side's view) the card is shown once, in the live zone (battlefield > exile >
  graveyard > hand), until the SYNC catches the hidden zones up.
- **Why**: the engine's `[duel-*]` trace lines printed for that step — the forecast of the other side at the start of
  each turn (`[duel-dev]`), the block search (`[duel-block]`: candidates, chosen, tier/clock), each Force of Vigor
  window (cost, candidates scored, the keys of pass vs the cast, race ties), Wave exiles (subsets, counters left), the
  pitch, the end-of-turn crack/gift choice, and the cross-side messages (SYNC). Plus the side's own turn search
  (`[search]`, on the first step after each solve): one header per outermost solve (turn, main1/main2, depth, the
  committed iterative-deepening pass, how many plans it scored, the one it chose and its win turn), then the 8
  best-scored plans (win turn, the graded no-win leaf key where measured, plan value -- the plan's STATIC enumeration
  value, the last tie key, not a score; `(wave)` = a breakpoint / group-wave variant, which replaces the best only on a
  strictly earlier win or, under MTG_WAVE_MEASURED_TIE (default on), a strictly better measured key on an equal win
  turn: own death ranks last, then the graded leaf -- never on `v`). Ordering is by win turn, then leaf, then value,
  an approximation of the search's own tie rules; the `chose` field is authoritative and its entry reads `<= chosen`. A solve that later
  stages override (a committed multi-turn line, an escalation re-solve, the blind view) shows each solve it ran.
  A deck that decides through the full-line search (`FullSearchLine*`, the `[fd]` path: Enchanted Evening) shows
  `[fd]` instead: one header per decision (turn, depth, hybrid or not, the committed pass, the first plan of the line
  it chose and the line's win turn), a `passes:` line (each pass's depth, leaf -- value / no-leaf / rollout --,
  root options scored, result; `*` = the committed pass, the last one that returned the chosen line), then the
  committed pass's root options, best line first (`[bp child]` / `[bp wave]` / `[tranche]` / `[package]` mark the
  breakpoint and wave variants). Branch and bound: an option whose line did not beat the incumbent it was scored
  against reads `no better than T<n>` -- it was cut there, not proved winless. Only budgeted decisions are shown.
- **Feedback** (USER work): on any step pick a verdict for the acting side — `good` / `misplay` / `rules-bug` /
  `unsure` (keys 1-4) — and/or a note, then **Save verdict** (Ctrl+Enter); plus an **overall note** per duel. Saved to
  `references/duel/review/replay_feedback/vs-<Opp>/<job>_gi<n>.json`, APPEND-ONLY (a later verdict on the same step is
  a new entry; the newest is shown, nothing is removed), and protected like a reference game (backup outside the repo,
  `references-autosave` commit + push). Each entry records the step, actor, kind, round and the action's label; the
  file header records the seed pair, engine commit and both play digests.
- **Generate a seed pair** (header): plays one duel (EE vs the named deck, both seeds and game indices) with the
  server's engine in the small-job lane and lists it as *on-demand*. A long duel takes minutes.

Replays are regenerable engine output on the build volume, `build/scratch/duel/replays/<set>/` (`index.json` is the
picker's list; `MDT_DUEL_REPLAY_DIR` overrides the root). Any duel batch run with `--game-trace-dir D` writes
`D/<job>_gi<n>_duel.json` beside the two per-side logs (`_A.json`, `_B.json`); set `"log": true` in the job's `duel`
block, or the why panel is empty. A set:

```
python3 scripts/duel_replay.py sample --out build/scratch/duel/replays/<set>    # 5 random seed pairs per opponent deck (set1: rng seed 20261210)
# (or: pick --out ... --per-deck 2  -- one EE win + one EE loss per deck from earlier results)
mtg --batch build/scratch/duel/replays/<set>/manifest.json --threads N --cards-json src/cards/data/cards.json \
    --game-trace-dir build/scratch/duel/replays/<set>/trace --game-log-dir build/scratch/duel/replays/<set>/logs
python3 scripts/duel_replay.py index build/scratch/duel/replays/<set> --commit <sha> --label '<set>: <engine>' --order 0
python3 test/duel_replay_check.py build/scratch/duel/replays/<set>/trace          # consistency (see its header)
python3 test/duel_replay_check.py --syntax                                        # page + server module parse
```

The recorder is LOG ONLY: the duel plays the same game with or without it (per-duel digests identical with the trace
on, off, and against the binary before it existed; docs/design/duel-references.md, "Duel replay viewer").

## Planned

- **Non-tap ability visuals** — sac / pay-life / discard-cost abilities are logged (`ABILITY`)
  but not yet drawn distinctly; add when a deck uses them.
- A human-play mode is a later phase (compare mode: see "Review mode" above).
