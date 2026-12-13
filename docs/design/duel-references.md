# Duel references: the user's 1v1 games as ground truth for the newest engine

Status: DESIGN (2026-12-05). Nothing is built. Branch of origin: `wip/duel-s1`. Related: the duel runner
(`docs/design/duel-s1-plan.md`, `docs/design/duel-s1-results.md`), the control-mode reference note
(`docs/design/control-mode-user-references.md` section 4), the goldfish reference tooling (`scripts/ref_bench.py`,
`scripts/ref_review.py`, `docs/design/reference-intent-replay.md`), the play viewer (`tools/play/server.js`,
`tools/play/refsafe.js`).

## 0. The USER's goal and rulings (VERBATIM)

The goal (2026-12-05):

> "One of the goals for the 1v1 duels will be to come up with references based on user play and a version of the
> engine. The idea being that the newest engine should usually beat the opponent (based on a version of the engine
> locked when the game was played) at the same time as the user did. If there is a mismatch we would have a review
> process (like the viewer) that compares the lines and explains it based on what the engine is seeing and the user
> would need to be convinced that the reasoning is legitimate."

The metric ruling (2026-12-05, settled, not an open question):

> "For 1v1 I don't think later or earlier is as important. The main thing is whether the line wins or loses. We might
> take a higher-percentage, but slower play and that is totally okay. An example would be holding back creatures to
> avoid a sweeper. That would be bad for our win turn, but a better play under some circumstances."

In one paragraph: the user plays Enchanted Evening (EE) in the viewer against an engine-played creature deck. The
opponent's engine version is recorded and LOCKED. Later, the NEWEST engine plays EE on the same seeds against that
same locked opponent. It should win the games the user won. Where it does not, a review tool shows the user what the
engine saw and why it played as it did, and the user decides whether that reasoning is legitimate.

## 1. Goal and success metric

**The metric is WIN vs LOSS, not the win turn.** This is deliberately unlike the goldfish reference bench
(`scripts/ref_bench.py`), whose metric is the win turn (`short` = the search wins later than the human). In a duel a
slower line that wins more often is the better line: holding creatures back against a sweeper costs turns and is
correct. Win turn is recorded as information only. On its own it never makes a mismatch and never starts a review.

"Won" means the side's opponent lost the duel (`DuelResult.winner`) within the duel's `max_turns` rounds. An unresolved
duel (round limit reached) and a draw (both sides lose at once, `DuelResult.draw`) are NOT wins, for either player.

Outcome classes, per reference (U = the user's recorded result, E = the newest engine's result on the same seeds
against the same frozen opponent):

| U | E | class | action |
|---|---|---|---|
| won | won (any turn) | **MATCH-WIN** | none. The turn delta (E round minus U round) is reported as information. |
| won | lost / draw / unresolved | **ENGINE-LOSES** | the mismatch. Goes to the review queue (section 6). |
| lost / draw / unresolved | won | **ENGINE-WINS** | recorded, and worth a light review (section 6.5): it can show a user misplay, or an engine win that rests on information the user did not have. |
| lost / draw / unresolved | not won | **BOTH-LOSE** | none. Survival rounds are reported as information. |

The headline number: **agreement = MATCH-WIN / (references the user won)**, per opponent deck and overall, next to
the ENGINE-LOSES count, which is the review queue size, and the ENGINE-WINS count. The USER said "usually", so this
is a rate to drive up through reviews and fixes, not a 100% gate. A single reference is one deal of the cards, so an
ENGINE-LOSES can be the engine taking a line that wins more often and losing this particular deal. The review
measures exactly that (section 6.3), and the user rules on it. One verdict removes a reference from every tally:
OPPONENT-IRRATIONAL (section 6.7): one line triggered a bug in the frozen opponent engine and the other line did
not, and that bug caused the different result. This works in both directions. A user win and an engine win that
come from an opponent bug are both discarded. The bug is fixed, and the reference is regenerated against the fixed
opponent.

A reference also has a **replay status** (section 7). The bench reports it before any outcome class:
REPLAYS / REPAIRED / OPP-DRIFT / RULES-DRIFT / UNREPRODUCIBLE. A reference that does not replay has no outcome class.
It is an agent defect to fix.

## 2. What a duel reference records

A duel reference is one JSON file written by the viewer's duel mode (section 5). It follows the goldfish reference
shape (`references/<Deck>/claude_s*_gi*.json`: `seed`, `game_index`, `won`, `win_turn`, `mulligan`, per-decision
`{chosen, decision}` frames, `final_events`, and replay-compatibility stamps such as `opponent_shuffle_ordinal`) and
adds what a duel needs. Today's goldfish references record NO engine identity at all, because the goldfish opponent
is passive. A duel reference must.

```
{
  "kind": "duel", "format_version": 1,
  "ee":  { "deck": "Enchanted Evening", "list_path": "decks/Enchanted Evening/Enchanted Evening.cod",
           "list_sha256": "...", "variant": null },          // variant = "v<N>-<slug>" once the list is archived
  "opponent": { "deck": "<Opp>", "list_sha256": "...", "profile_sha256": "...",
                "keep_table_sha256": "...", "value_sidecar_sha256": null },
  "engine": { "commit": "<sha>", "src_tree": "<HEAD:src>", "src_dirty": false,
              "cards_json_sha256": "...", "binary_sha256": "...", "build_mode": "Release",
              "compiler": "g++ 13.x", "protocol_version": 1, "tag": "duel-engine/<src_tree12>" },
  "duel": { /* both sides' SideConfig as played: depth, budget_ms, turn_budget_ms, blocks, channel,
               race, develop, develop_turns, develop_alt, respond, block_prune, land_life, fetch_mode,
               vexing_defender, pitch_res, heuristic arms; plus max_turns, abandon_units */ },
  "seeds": { "ee_seed": ..., "opp_seed": ..., "game_index": ..., "ee_on_play": true, "parity_forced": false },
  "mulligan": { "ee":  { "count": 0, "bottom": [], "kept": [...] },        // the USER's decision
                "opp": { "count": 1, "bottom": [...], "kept": [...] } },   // the frozen engine's (a check)
  "decisions": [ { "chosen": ..., "intent": {...}, "decision": { /* frame: EE's view only */ } }, ... ],
  "opponent_log": [ { "round": 1, "half": "opp", "public_events": [...], "msgs_to_ee": [...],
                      "state_digest": "..." },
                    { "round": 1, "half": "ee", "opp_decisions": [ /* its blocks, Devil choice, ... */ ] }, ... ],
  "channel": [ { "round": 1, "half": "ee", "ee_to_opp": [...], "opp_to_ee": [...] }, ... ],
  "outcome": { "winner": "ee", "round": 6, "half": "ee", "ee_life": 7, "opp_life": -2, "how": "combat" },
  "session": { "undo_events": [...], "seed_seen_before": false }
}
```

Field by field:

* **Deck lists and the EE list version.** Name, path and content hash of both lists. `variant` follows the archived-list
  convention (`decks/<Deck>/v<N>-<slug>/`): when EE's list is replaced, its duel references move to
  `references/duel/Enchanted_Evening/v<N>-<slug>/...` exactly as goldfish references move (the `refsOnArchivedList`
  logic in `server.js`). A reference always belongs to the list it was played on.
* **Seeds and shuffles.** Each side's shuffle seed (`SideConfig.seed`), the game index, play/draw and whether parity
  was forced (`DuelResult.parity_forced`). These replay both libraries. Mid-game shuffles are keyed by the game seed
  and a per-player ordinal (`search_count` / `opponent_search_count`, `Library::ShuffleByKey`), so they replay as well.
  The forecast determinisations are keyed by the side's seed and the round (`fseed` in `DuelRunner.cpp`).
* **The user's decisions.** Recorded by INTENT as well as by index. The goldfish lesson
  (`docs/design/reference-intent-replay.md`): a positional plan index is only meaningful against the plan fan it was
  picked from, and the fan changes with every engine version. The newest EE binary must replay the user's line, so
  each pick stores its plan content (summary, land, casts, targets). Replay matches on that content.
* **The opponent engine's identity.** The commit, the `HEAD:src` tree hash, a dirty flag, the `cards.json` hash, the
  binary's own hash, the opponent's profile and keep table hashes, the full duel config (both sides) and the budget.
  The binary should print its provenance (`mtg --version`: commit, tree, dirty). That does not exist today; stage 1
  adds it. The opponent's mulligan is recorded too. It is the frozen engine's own decision, so it is a reproduction
  check, not an input.
* **What the opponent did.** Per half-turn: its public events, the channel messages it sent, and a digest of its own
  state after its turn. On EE's turns, its defender decisions (blocks, the Vexing Devil choice). None of these are
  replay inputs: the frozen opponent is re-run, never replayed. They are the fingerprint that proves the frozen
  opponent still reproduces the game the user played (section 7).
* **Session facts.** Undo events, whether this seed pair was already played by the user (section 5.3), and
  `regenerated_from` for a verdict-3 regeneration (section 6.7).

### 2.1 Reproducing the frozen opponent later

The duel experiments already freeze binaries as `build/frozen/duel/<HEAD:src 12 chars>/mtg` (eight exist today). The
reference version needs more than the binary, because the binary reads data at run time: `src/cards/data/cards.json`
(`--cards-json`) and the opponent's `decks/<Opp>/` files (list, profile, keep table, sidecars).

**A frozen engine = binary + the data tree of its commit**, laid out as
`build/frozen/duel-ref/<src_tree12>/{mtg, src/cards/data/cards.json, decks/<Opp>/...}` (`git archive <commit>` for the
data) and run with that directory as its working directory.

Where it lives follows the CLAUDE.md split (irreplaceable data on the host drive, regenerable data on the build
volume):

* **The source is what makes it regenerable, so the source must be pinned.** A reference recorded on a `wip/*` commit
  that is later rebased away has no source any more. At save time the commit is pinned with a pushed tag
  `duel-engine/<src_tree12>` (tags survive rebases). A reference recorded from a DIRTY `src/` cannot be rebuilt at
  all. The viewer must never refuse the save, because the reference is user work. It saves, marks
  `src_dirty: true`, raises the red banner, and keeps the pinned session binary as a cold copy (next point).
* **The binary goes on the build volume** (`build/frozen/duel-ref/...`). That is allowed only because it can be rebuilt
  from the tag: `./build.sh` in a scratch worktree at the tag, then copy. A rebuilt binary is verified, not trusted:
  replaying the user's own line (section 7) must reproduce every recorded opponent digest.
* **A toolchain change can make "rebuildable" false.** A container rebuild can upgrade the compiler. The games avoid
  `-ffast-math` and `-march`, so this is unlikely to change play, but it is not proven. So, in addition, a COLD COPY of
  each frozen binary is kept on the host drive (gitignored, for example `.claude/frozen-engines/<src_tree12>/mtg`).
  It is never executed there; it is copied to the volume before use (executing off 9p is what SIGBUSed in October).
  About 6 MB per version (the viewer's pinned session copy is that size). The viewer already makes this copy for
  every game (`PIN_BIN`, `logs/play/.session/`). Duel mode keeps it instead of discarding it.

## 3. The core architecture question: newest EE against a frozen opponent

The bench runs EE on the NEWEST engine against an opponent LOCKED at the recorded version. Once EE's line differs
from the user's, the opponent faces positions it never saw, so its recorded moves cannot be replayed. The frozen
engine must SEARCH them. Two engine versions must therefore play one game.

### 3.1 What the duel is today

`duel::RunDuel` (`src/duel/DuelRunner.cpp`) runs both sides in ONE process, each side on its own helper thread
(`duel-s1-plan.md` 3.1, which keeps the ~1,360 `thread_local`s of one deck from leaking into the other). The shape is
already close to two processes:

* **Each side owns its own `GameState`, in which it is player 0.** The other side appears there only as projections:
  its public permanents, baked into vanilla objects with the owner's effective P/T, types, colours, mana value and
  combat keywords (`Snapshot` -> `PublicView`), plus its life and poison. Neither state contains the other side's hand
  or library: hidden zones stay hidden by construction.
* **Turns alternate with a strict hand-off.** Between half-turns the CHANNEL moves effects across as MESSAGES:
  `Diff(X.st, X.given)` -> `std::vector<Msg>` (Life, Poison, Destroy, Exile, Bounce, Tap, keyed by the OWNER's card
  number), then `Apply(Y.st, msgs)`, then `Project(X.st, Snapshot(Y.st))`. These are pure functions of value types.

That turn-level exchange is the easy part to move across a process boundary. The hard part is everything that
crosses MID-TURN. Every one of these is computed today on the ACTIVE side's thread, inside the active side's state,
on the OTHER side's behalf:

| cross-side decision | whose decision | where it runs today | what it reads |
|---|---|---|---|
| blocks (`BlockHook` -> `SearchBlocks`) | the defender's | the attacker's thread, on a COPY of the ATTACKER's real state | the defender's `BlockCtx` (mode, budget, prune, trick lists) |
| Parallax Wave exiles plus blocks (`CombatResponse` -> `SearchWaveBlocks`) | the defender's (EE's) | the attacker's thread and state | `RespCtx`: the defender's Wave counters, read on its thread before the turn |
| Force of Vigor vs a cycling (`SearchFov`) | the responder's (EE's) | the cycler's thread and state | `RespCtx`: the FoV cards in the responder's HAND, its mana, its green cards for the pitch |
| Vexing Devil's ETB choice (`duelhook::t_devil`) | the defender's | the caster's thread | `DevilDefenderReasons(Y.st)`, computed from the defender's state |
| development forecast (`MakeForecast` -> `PlayForecast`) | the forecaster's model of the other side | a fresh scratch thread | a COPY of the other side's REAL `GameState` (`GameState st0 = Y.st`), `Determinise`d, played by the other side's `AIEngine` and config |
| shared mulligan cache (`share_key`) | each side's own | in-process cache | process-local |

### 3.2 Can the two sides run as two binaries over a channel?

**Yes in principle, but not as the channel is today.** The turn-level channel is already message-shaped. The mid-turn
hooks and the forecast are not: each one reaches into the other side's live state or runs the other side's code in
the wrong process. Four things are needed.

1. **A serialised, versioned protocol.** `PublicView` carries C++ `Permanent` objects, and `Msg` and the hook contexts
   are in-memory structs. All of them need a stable wire form (JSON or similar: card NAME plus baked
   characteristics, counters, tapped, attachments; never raw `Card` layout). A frozen binary only speaks the protocol
   of its own commit, so **the newest binary must speak every older protocol version it faces**. The protocol is
   append-only: a new message kind (the channel's `notes` already list effects it cannot carry, such as a control
   change or a gifted permanent) must degrade to an older kind or mark the run PROTOCOL-GAP. It must never send
   something the old side cannot apply.
2. **Every cross-side decision moves into its OWNER's process, as a synchronous request and reply.** The attacker's
   process pauses at its combat-damage step and sends a combat view (attackers and their baked characteristics, the
   declared count, the exalted bonus, its untapped lands for the trick test). The defender's process decides blocks
   (and Wave exiles, when it is EE) and replies. The same applies to FoV on a cycling, the Devil's choice, and any
   later response window. This is not optional. Leaving a decision where it runs today means the frozen opponent's
   blocks against the newest EE would be chosen by the NEWEST `SearchBlocks` code, so the opponent is no longer
   frozen. Worse, EE's Wave and FoV responses on the opponent's turn would be chosen by the FROZEN binary, so they
   would not be the newest engine's play. Wave and FoV are the centre of EE's plan against creature decks.
3. **The deciding process needs a scratch state to search on.** Today `SearchBlocks` resolves each declaration with
   the real combat code on a copy of the attacker's REAL state (real attackers with abilities, projected blockers).
   The defender's process has the reverse: real blockers, projected attackers. It can resolve on a mirrored scratch
   state, as `LookaheadOpponentCombat` already does for the race lookahead. The cost is fidelity: an attacker's combat
   trigger or ability that a projection does not carry is not seen. This CHANGES duel play, so it is a play change for
   the duel itself (measured on the duel smoke like any other). It also has a benefit: today the defender's search
   runs on a copy of the attacker's real state, so any combat-time effect that reads the attacker's hidden zones reads
   the real ones. In the owner's process that leak is impossible by construction.
4. **The forecast must stop copying the other side's live state.** Two ways:
   * (a) **Recommended: a public-state export.** The other side's process exports what the open decklists and the
     public zones determine: battlefield (real card names, counters, attachments, damage), graveyard, exile, life,
     hand size, library size, and the multiset of unseen cards (decklist minus public zones, which is exactly what
     `Determinise` pools today). The forecaster's process rebuilds a state from it (the `--scenario` board loader in
     `main.cpp` is a starting point), determinises it with the same `fseed`, and plays it with ITS OWN engine and the
     other deck's config. The forecast is the forecaster's model of the opponent, so the newest EE forecasts with the
     newest engine and the frozen opponent forecasts EE with the frozen engine, as it did when the user played. This
     also makes "the forecast is not clairvoyant" (results section 11) true by construction rather than by audit.
   * (b) A forecast RPC served by the other side's binary. Smaller, but it puts the frozen engine inside the newest
     EE's reasoning. The newest forecast features (`develop_alt`, the lazy counterfactuals that call back into the
     opponent's engine) would then need protocol support in binaries that predate them.

**What it costs.** Per duel there are at most about 30 half-turn exchanges (`max_turns` 15) plus one request per combat
and per response window. The payloads are kilobytes, against seconds of search per half-turn (EE in-turn CPU is about
11 s per duel; heavy opponents run to hundreds of seconds), so IPC time is negligible. The real costs:

* **Engineering.** The wire format; moving four hooks into their owners' processes; the public-state exporter and
  importer; a mirrored scratch state for the defender's searches. About 2,000-3,500 lines of C++ (section 8).
* **Compatibility.** The newest side carries a shim for every protocol version that has references.
* **Memory.** Each frozen version is a separate process that loads its own `cards.json`, keep table and sidecars. For
  the bench, run ONE multi-threaded opponent SERVER per frozen version (sessions keyed by duel id), not one process per
  worker. `MTG_RSS_CAP_GB` is per process, so the cap is set per server, and the whole bench counts as the box's one
  big run.
* **Bootstrap.** A binary built before the protocol existed can never be an opponent server. **So the protocol, the
  hook relocation and the exporter must be in the binary the FIRST duel reference is recorded with.** Otherwise the
  early references can only ever be replayed by their own binary on both sides. That is why the viewer stage in
  section 8 records through the two-process split from day one: the viewer runs the EE side and an opponent server
  from the same binary, so every recording exercises the protocol.

### 3.3 The alternatives and how they fail

* **One binary, with the opponent's old CONFIG only.** The opponent keeps its recorded depth, budget, flags and keep
  table, but runs the newest code. This fails the USER's requirement ("a version of the engine locked when the game
  was played"): every search, evaluator, rules or provider change that touches the opponent deck changes what the
  opponent does, even on the user's exact line. The user's recorded result then describes a game against an opponent
  that no longer exists, and the comparison silently measures opponent drift. It is detectable: replay the user's
  line and compare the opponent's moves and digests with the recording. Its one legitimate use is as a cheap
  pre-filter or an interim bench, reported only for references whose user-line replay shows no opponent drift, and
  labelled as not frozen. That is a USER decision (question 4).
* **A recorded opponent policy.** Replay the opponent's recorded moves. These are only valid until EE diverges, which
  is exactly the region the bench is about. After the first divergence there is no policy to replay. "Recorded until
  divergence, then frozen search" still needs the frozen search, so this only saves the prefix (which the user-line
  replay check runs anyway).
* **Re-recording against a newer opponent.** Not available: the user's game is a fact about the opponent the user
  faced. See section 7.2 for the one lossless case: a newer opponent that reproduces every recorded opponent move on
  the user's line.

## 4. Hidden information and clairvoyance

* **The user sees EE's view only.** The viewer builds its frames from EE's `GameState`, where the opponent exists only
  as projections plus life and poison. Its hand and library are not in that process at all once the sides are split.
  The opponent's turn must be shown from PUBLIC events only. The opponent's own log contains its draws, its reveals
  and its search lines, and none of that may reach the viewer. Whether the user also sees public information the
  channel does not carry today (the opponent's graveyard, hand size, library size) is question 3.
* **The engine never sees the opponent's hidden zones either.** EE's search sees projections. Its race lookahead
  models the opponent from the public board, and its forecast plays a determinisation (`Determinise`: the opponent's
  hand pooled into its library, reshuffled with `fseed`, a hand of the same size redrawn). With the public-state
  export of section 3.2, even the pooled multiset comes from public information, not from the real zones.
* **The engine DOES see its own library order.** This is the goldfish search's accepted clairvoyance (results section
  3b: "EE sees its library order"). The user does not. So an ENGINE-WINS, and some MATCH-WINs, can rest on knowing
  the next draws. That is the same question `scripts/ref_review.py` already answers for goldfish games with its
  `MTG_NC_SEARCH=1` hint (the non-clairvoyant search: it plans against reshuffled unseen libraries and executes
  against the real one).
* **The frozen opponent sees its own library order too.** It is the same opponent in the user's game and in the bench,
  so it is fair to both, but it makes the opponent stronger than a human opponent would be.
* **Library order is seed-fixed, but the draws only stay aligned approximately.** Both libraries are shuffled from
  recorded seeds. A divergent EE line therefore draws the same cards in the same order UNTIL something on that line
  changes how a library is consumed:
  * a different number of draws (Enchantress draws, cycling, Unpredictable Cyclone's walk, cantrips);
  * a library search and shuffle at a different moment (the shuffle is keyed by an ordinal, so the Nth shuffle uses
    the same key over different contents);
  * mill.

  The opponent's draws change only through the opponent's own line-dependent actions (its fetches and cantrips). The
  bench therefore reports per reference the round at which each library's consumption first diverged ("draws aligned
  until round R"). Before that round, "the engine had the same cards as the user" is literally true.
* **Forecast seeds and divergence.** `fseed` depends on the forecaster's seed and the round, not on the line. So the
  forecast at a given round uses the same determinisation key on both lines, but it is applied to a different board.
  The forecast is the engine's reasoning (newest engine, newest model), so it is allowed to change between versions.
  The review shows it beside what the frozen opponent actually did (section 6.2).
* **The viewer's undo is a clairvoyance channel in a duel.** In goldfish, undo only rewinds the user's own game. In a
  duel, undoing past an opponent response, a block or an opponent turn lets the user see the opponent's hidden
  choices and then play around them. Replaying a seed pair the user has already played does the same. This must be
  constrained or recorded (question 2).

## 5. Recording: a duel mode for the viewer

Verified: the viewer has NO duel mode. `tools/play/` contains no duel code (grep `duel`: only "Kor Duelist" hits), and
the `--claude-play` protocol has no defender-side decision type, because a goldfish game's opponent never attacks or
casts. The duel runner has no human side either. It is reached only by a batch job with a `"duel"` block
(`BatchRunner.cpp`) and the unit tests.

### 5.1 What the viewer must gain

* **Duel game setup:** choose the opponent deck. The seed pair, play/draw and the duel config come from the current
  duel defaults and are recorded.
* **A human EE side in the duel runner:** EE's decisions come from the claude-play protocol (frames plus choices)
  instead of its `AIEngine`, while the opponent side is the engine. Mulligan, main-phase plans, targets, sacrifices,
  land entries and attacks reuse today's decision types.
* **New decision types on the OPPONENT's turn**, which a goldfish user never makes:
  * declare blockers;
  * the Parallax Wave response at the opponent's combat (fade counters, jointly with blocks);
  * Force of Vigor in response to a cycling;
  * the Vexing Devil choice;
  * the end-of-opponent's-turn fetch crack (today `SearchFetchCrack`).

  Each one is today a hook answered by a search, and in the viewer the human answers it. "Pass" is always an option,
  per the do-nothing rule.
* **The opponent's turn shown as public events,** with its board updated through the same `Snapshot`/`Project` the
  engine sees.
* **The interactive child is mandatory.** The stateless route re-simulates the whole choice prefix on every step. In a
  duel that means re-running every opponent search (seconds to minutes per opponent turn), which is unusable. The
  persistent `--interactive` child that `server.js` already keeps per game must carry the duel. The stateless route
  remains only for recovery after a server restart (slow but correct).
* **The two-process split from day one** (section 3.2, bootstrap): the viewer drives the EE process, which talks to an
  opponent-server process of the SAME pinned binary.
* **Save with full provenance** (section 2): the engine identity, the pushed `duel-engine/<tree12>` tag, the cold copy
  of the pinned binary, and the opponent fingerprint (its digests and decisions per half-turn).
* **The same audit-before-publish as goldfish saves:** `/api/save` re-runs the full choice stream in a fresh process
  on the pinned binary and compares per-decision fingerprints. For a duel it also compares the opponent's per-half-turn
  digests: a save whose replay does not reproduce the game is refused (and kept in `logs/play/diverged/`).
* **Route identity.** The 2026-12-05 determinism fix showed that a different ROUTE (traced vs batch mulligan) can play
  a different game. The viewer's route and the bench's route must compute the opponent's mulligan and turns the same
  way. The save audit and the bench's user-line replay (section 7) are what prove it.

### 5.2 Every reference-safety rule carries over unchanged

Every rule below is a CLAUDE.md hard rule. None is new, and none may be weakened for duel mode.

* The viewer runs only from the PRIMARY checkout, never from a temp dir or a linked worktree (`refsafe.js` gates it).
  So duel mode exists for the user only once the duel code is in the primary checkout's branch (question 1).
* Every save is copied to `$MDT_REFERENCE_BACKUP_DIR` (in the devcontainer, the persistent
  `/home/vscode/.claude/mdt-reference-backups`), committed to `references-autosave` with git plumbing and pushed. A
  failure raises the red banner.
* References are commit-only: never reverted, overwritten, moved for cleanup, or deleted by an agent.
  `scripts/check_references_safe.py` already scans every file under `references/`, so it covers duel references with
  no change.
* **Location:** `references/duel/<EE deck slug>/vs-<Opp slug>/duel_s<ee_seed>-<opp_seed>_gi<gi>.json`. There are two
  reasons for a separate `duel/` root. First, `scripts/ref_bench.py` reads `references/<Deck>/<Variant>/` as an
  ARCHIVED LIST, so a `vs-<Opp>` folder under the deck would be benched as a goldfish variant. `duel/` gets skipped as
  a root, as `references/suboptimal/` is. Second, the `duel_` prefix keeps every `claude_s*_gi*.json` glob in the
  goldfish tools from picking duel files up.
* **Verdicts and labels never touch the reference file.** They live in a tracked sidecar,
  `references/review/duel_verdicts.json`, as goldfish verdicts live in `references/review/verdicts.json`.

### 5.3 Undo and seen seeds

The default proposed in question 2:

* undo is free within the user's own half-turn until anything of the opponent is revealed (a response window, a
  block, the opponent's turn);
* past that point undo is disabled;
* every undo is logged in `session.undo_events`;
* a seed pair the user has already played is offered only with `seed_seen_before: true`, and such a reference is
  excluded from the agreement rate.

## 6. The review process for a mismatch

The goldfish precedent is `scripts/ref_review.py` (FIND, LOCALISE with a hand-off ladder, a non-clairvoyance HINT,
verdicts in a tracked file, `tools/replay/review.html`). The duel review reuses that shape. Its questions differ:
"why did the engine LOSE where you won", and the evidence must come from what the engine saw.

### 6.1 Find the divergence

1. **The user-line replay** (section 7) must pass first. A review is never built on a reference that does not replay.
2. **First divergence:** walk the user's decisions in the newest EE binary, against the frozen opponent. At each one,
   ask the newest engine what it would choose from that exact position. The first decision where the engine's choice
   differs from the user's BY INTENT is the first divergence. Choices that differ only in order or in an equivalent
   pick (the engine's own dominance and identity folds say so; failing that, identical states at the end of the
   phase) are not divergences.
3. **The ladder** (the `ref_review.py` LOCALISE step, adapted to WIN/LOSS): from the user's position at the start of
   each of the user's turns, hand off to the newest engine and play to the end against the frozen opponent. The rung
   where the result flips from win to not-win is the turn on which the engine's way of playing loses the game the
   user's way wins. Because of the alignment caveat in section 4, the ladder also reports each rung's
   "draws aligned until".

### 6.2 Show what the engine saw at the divergence

* **Its options:** the plan fan at that decision, each with the score the search gave it. For EE that is the
  objective (win round, own death = no win) and, at defender decisions, the race leaf (`LeafScore`: tier, the two
  clocks, board, life).
* **The user's move, scored by the engine:** the user's choice forced, then the same search below it. This answers
  "what does the engine think of your move": not in the fan at all (a completeness defect, see 6.4), in the fan but
  scored worse, or tied.
* **Its opponent model:** what the race lookahead and the forecast predicted the opponent would do over the next
  rounds (`Forecast.turns`: the combat boards, attackers, burn), shown beside what the frozen opponent ACTUALLY did on
  each line. A mismatch between prediction and reality is the most common explanation to expect: results section 3b
  attributes about half of EE's losses to the passive lookahead and about a quarter to opponent development that no
  public-board model sees.
* **Information state:** what the user could and could not know at that point (the opponent's public board only; EE's
  own hand; draws aligned or not).

### 6.3 Quantify every compared choice: numbers and the futures behind them

The USER (2026-12-05, verbatim):

> "I think beyond what the new opponent would have done we need to show actual numbers from the new opponent. i.e.
> How bad was the line the opponent took? This is also something I would like to see as part of the review process
> to help understand both the opponent's play and my play vs the search's play along with explanations of why based
> on potential futures. Naturally the user needs to bring their knowledge to bear on whether the explanation makes
> sense."

**One scale for every seat.** Every compared choice gets a score on the same scale: an **estimated win probability
with an uncertainty**, produced by the NEWEST engine. This applies to the opponent's choices as well as both EE
lines. The estimator is **RESAMPLE**:

* Take the position at the decision, as seen by the seat that decides, with that seat's information only.
* Apply the option.
* Play K non-clairvoyant continuations to the end. In each one, the hidden zones are re-determinised consistently
  with what the deciding seat knows. Its own unseen library is reshuffled, and the other side's hand and library are
  re-dealt from that side's unseen multiset (decklist minus public zones, as `Determinise` does). Both seats are
  played by the newest engine, using the duel's own search and forecast.
* Report the win share with its standard error, e.g. "took X: est. win 31% ±4; best Y: 58% ±4".

The forecasts inside these continuations follow the same rule as play: non-clairvoyant, built from a determinisation
and never from the real hidden zones. That is the property checked for `MakeForecast` in results section 11, and the
public-state export of section 3.2 guarantees it by construction. The real deal is never one of the K samples' inputs.

1. **The opponent, quantified.** At each frozen-opponent decision in the reviewed span (from the first divergence to
   the end, on both lines), the newest engine sits in the OPPONENT's seat, with the opponent's information only. It
   scores the option the frozen opponent took against its own best option, on the scale above. The output is the size
   of the opponent's mistake ("attacked with everything: est. win 22% ±4; best, hold two back: 47% ±4"), or the
   statement that the gap is within the noise. This is the evidence base for verdict 3 (6.7). It also shows the user
   how the frozen opponent plays in general.
2. **Both EE lines, side by side.** At the divergence, and at each later point that matters, the user's move and the
   search's move are shown together, scored on the same scale by the newest engine, with uncertainty. A point matters
   when the two lines' estimates move by more than their noise, or when a ladder rung flips (6.1). Beside each pair is
   how it actually went against the frozen opponent on the real deal: both lines played to the end, shown per
   half-turn.
3. **Explanations from potential futures.** For each compared option, the futures behind its number are shown, not
   just the number. The K continuations are grouped into a few representative branches with their weights. Groups
   are keyed by what decided them: the opponent's key cards drawn or held (a sweeper, a trick, removal), EE's key
   draws (Wave, Opalescence, lands), and which side won the race and on which round. For example: "opponent has a
   sweeper by round 5: 22% of futures; line Y survives with 2 creatures in hand, line X loses its board and the race".
   Each branch names what it hinges on (draws, opponent cards, race clocks) and links one sample game, so the user can
   step through a concrete instance of it. The real deal is marked with the branch it belongs to. That is the direct
   view of "you won this deal, but it is the 22% branch".
4. **The user judges.** The review presents numbers and futures. The user applies their own knowledge to decide
   whether the explanation makes sense. Possible reasons for doubt: a branch the engine weights wrongly, a future it
   plays badly, a card it undervalues. The user's verdict is recorded in `duel_verdicts.json` together with any
   DISAGREEMENT in the user's words. Each disagreement is a candidate engine defect, or a gap in the evaluation or the
   forecast. It is filed and followed up like a DEFECT verdict, never dismissed because the numbers said otherwise.

**Reading the numbers.**

* If the search's move is clearly above the user's, the engine took the better line and this deal went against it.
* If the user's move is clearly above the search's, the engine's choice is wrong (a DEFECT candidate).
* Overlapping estimates are reported as indistinguishable at this K, never as a win for either side.

**Cost.** Every scored option is K full non-clairvoyant duels from that point. A review with d decision points and o
options each costs about d * o * K duels. For example, 6 points x 3 options x K = 100 gives about 1,800 duels, which
is tens of minutes to hours at the duel budgets. This is why it runs **offline, on demand, per mismatch** (or per
ENGINE-WINS review the user asks for), pooled as one batch. It **never runs in the bench**. The bench only
classifies outcomes (stage 3), and the review tool spends this compute on the references the bench queued. K is
chosen per review so that the gap being judged is larger than its uncertainty. Start with K = 50 and raise it only
where two options overlap.

### 6.3b Deeper-than-play rollout and the luck check

The USER (2026-12-05, verbatim):

> "One thing we could also do for such mismatches is to actually roll out a more detailed future set of
> possibilties than the engine did. In this situation we have the ability to sink more effort into determining which
> lines are good, so we might find we just were unlucky with the futures we tested."

**The DEEP ROLLOUT.** For a mismatch, the review re-evaluates the contested decisions with far more effort than play
spent on them. It uses three levers:

* many more non-clairvoyant futures (a larger K);
* a larger search budget or depth inside each continuation (up to the repo's `--depth 8 --budget-ms 0` recovery
  standard);
* longer forecasts (`develop_turns` beyond play's 3).

It ESCALATES until each option's estimate is tight enough to rank the options. It is applied to every contested
choice: the user's move, the search's move, and the frozen opponent's choice that verdict 3 rests on.

**Still non-clairvoyant.** More effort means more sampled futures and more search per future. It never means the
real hidden cards. Every future is a determinisation from the deciding seat's knowledge (6.3), and the real deal
stays out of the inputs at every rung.

**The effort ladder.** Each rung multiplies the effort, re-estimates every option, and is SHOWN, so the user sees the
estimates converge (or not) as effort grows. Rungs 0-2 are the STANDARD climb. Rungs 3-4 are OPTIONAL: the USER
(2026-12-05, verbatim): *"That seems good except we may find the last couple of items in the effort ladder
impractical."*

| rung | K (futures per option) | search inside each future | forecast turns | |
|---|---|---|---|---|
| 0 | what play used (the play-time view) | play budget and depth | play's (3) | standard |
| 1 | 4x the review's base K (6.3) | play budget | 3 | standard |
| 2 | 16x | 4x budget | 5 | standard |
| 3 | 64x | depth 8 | 5 | OPTIONAL |
| 4 | 64x | depth 8, budget 0 | to the end of the game | OPTIONAL |

**Stopping.** The climb stops at the first rung where the ranking is STABLE: the leading option's lead exceeds about
two combined standard errors, and the ranking is unchanged from the previous rung. Not every contested option climbs
the whole ladder: once an option is clearly behind, it drops out of the next rung. Rungs 3-4 run only when rung 2 is
still too close to call AND their projected cost (below) is acceptable. When the ranking is still unresolved at the
highest PRACTICAL rung, that is outcome (c) of the luck check, and the review records the rung it stopped at.

**Cost scaling, projected before each climb.** One rung costs about o * K_r * c_r duel-equivalents, where c_r is the
search cost multiplier of that rung's continuations. K quadruples per rung. Search cost per future grows faster than
linearly with depth: unbudgeted d8 can be orders of magnitude above b100 on heavy boards. That is why rungs 3-4 may
be impractical.

* Before climbing, the review PROJECTS the next rung's cost from the MEASURED cost of the rung below: that rung's CPU
  per future, times the K ratio, times the expected search-cost ratio. The projection is shown next to the
  estimates, so a climb is a visible, priced decision.
* The rung costs above are not known yet. The first real reviews will measure actual per-rung costs, and the upper
  rungs will be re-shaped from those numbers.
* Cheaper alternatives to try in the re-shape:
  * more futures at the play budget instead of more depth (K x64 or more at rung 1's search);
  * deepening only the branch the futures say the decision hinges on (6.3 item 3), e.g. only the "opponent has a
    sweeper" futures, instead of every future.

Either way the deep rollout is **offline and on demand**: one mismatch at a time, pooled as one batch, sharing the
box under the "one big run" rule, and never in the bench.

**THE LUCK CHECK.** The named outcome of a deep rollout compares the play-time estimate (rung 0: what the engine saw
with its budget) with the deep estimate (the stopping rung):

* **(a) AGREES.** The deep estimate agrees with the engine's choice. The engine's line was right in expectation, and
  the mismatch was variance in how the real game fell. No defect. This is the normal basis for an ACCEPTED verdict.
* **(b) REVERSED.** The deep estimate reverses the ranking. The engine was unlucky with the futures it sampled, or
  under-searched. This is a SAMPLING or BUDGET finding, not a modelling bug. Record it as such, with the rung that
  flipped it and the effort that took (K, budget, depth, forecast turns). It is input to the duel's budget, K and
  forecast settings, which are settings questions measured like any other.
* **(c) UNRESOLVED.** At the highest practical rung (rung 2, or an optional rung if it was run) the estimate is
  still close or noisy. The options are near-equal and the result is not actionable. Record it, with the rung it
  stopped at. The review does not stall here (USER 2026-12-05: *"in the worst case the user can still rule on it with
  the data provided in the earlier steps"*). It presents the numbers and futures from every rung climbed, and the
  user rules on that evidence. The user's ruling and the rung it was based on are recorded in `duel_verdicts.json`.

A (b) at a rung that play could afford is a strong signal for a settings change. A (b) only at an optional rung is
information about what much larger effort would buy.

### 6.4 Explain the mismatch in terms the user can check

Each review states its explanation in board terms the user can verify, with the numbers above. Typical forms:

* "the engine expected the opponent to attack with everything on round 5; it held two blockers back, so Wave's
  counters had no target";
* "your line wins 31/50 from here, the engine's 44/50: you won this deal, the engine's line is the better bet";
* "your attack is not in the engine's option list at all".

**Root-causing an ENGINE-LOSES**, in order:

1. **Is the user's move in the engine's fan?** If not, it is a COMPLETENESS defect (an enumeration gap, a missing
   "do nothing" at a mid-phase root, a missing response window). File it.
2. **In the fan but scored worse:** re-search that decision at `--depth 8 --budget-ms 0` (the repo's recovery
   standard).
   * If the large budget finds the user's line, it is a budget or ordering issue.
   * If it still prefers its own, the cause is the objective or the opponent model.
3. **The objective.** EE's search objective is the earliest win (own death = no win). It is not "most likely win",
   so a review can expose the engine racing into a sweeper where the USER's ruling prefers the safer line. That is a
   legitimate defect class: it says the objective under-values a higher-percentage line. It is filed as a finding,
   not tuned away inside the review.
4. **The opponent model.** Compare the predicted opponent play with the actual (6.2): a lookahead that does not see
   its development, a channel limitation (a `Diff` note: an effect the channel cannot carry), a projection that drops
   an ability.
5. **Variance or sampling.** Climb the deep rollout (6.3b) and read the LUCK CHECK:
   * (a) the engine's line is right in expectation, and the deal landed in a branch it loses: present it for
     acceptance;
   * (b) more effort flips the ranking: a sampling or budget finding;
   * (c) near-equal: not actionable.
6. **The user's line needed unknowable draws.** It won only because of cards nobody could know were coming (the
   alignment report plus RESAMPLE: the user's line wins only on this deal). By the standing rule, a line that needs
   known draws is not a regression and gets no fix.

### 6.5 The ENGINE-WINS review (user lost, engine won)

This is recorded, and lightly reviewed for two questions:

* **Did the engine win on clairvoyance?** Its own library order. Run the `MTG_NC_SEARCH=1` hint and RESAMPLE.
* **Was it a user misplay worth seeing?** Show the first divergence and the engine's reasoning, exactly as in 6.2.

These never generate defects on their own. A clairvoyant engine win is labelled as such. A third check is whether
the engine won only because its line triggered a bug in the frozen opponent. That win does not count: it is verdict 3
(6.7).

### 6.6 Verdicts (USER work, tracked)

These live in `references/review/duel_verdicts.json`, one entry per reference and engine version reviewed:

* **ACCEPTED:** the user is convinced the engine's reasoning is legitimate (typically variance, or a better line that
  lost this deal). The reference is annotated (`accepted: <reason>, engine <tree12>`). It still counts as
  ENGINE-LOSES in the raw tally, and it is reported as an ACCEPTED mismatch, not hidden.
* **DEFECT:** the engine is wrong. A `docs/design/` note or a fix is filed, and the verdict links to it. The
  reference stays in the queue until the fix makes it MATCH-WIN.
* **USER-LUCK:** the user's line won only on draws nobody could know. Not a regression.
* **ENGINE-CLAIRVOYANT:** for ENGINE-WINS and MATCH-WIN reviews.
* **OPPONENT-IRRATIONAL** (the third verdict, USER rulings below): the different result comes from a bug in the
  FROZEN opponent engine that one line (the user's or the newer engine's) triggered and the other did not. The user
  agrees. The result is DISCARDED, in either direction. The opponent bug is fixed, and the reference is regenerated
  against the fixed opponent (6.7).
* **PENDING:** not yet reviewed.

A verdict is tied to the engine version it was given for. A new engine version re-opens a verdict only if that
reference's outcome class or first divergence changes.

### 6.7 Verdict 3: the frozen opponent acted irrationally

The USER (2026-12-05, verbatim, the ruling and then its clarification):

> "There is one case under which we may rarely need to throw the result away. That would be when a newer engine and
> the user determines the opponent is acting irrationally and this is the cause of a mismatch. If they make
> significantly bad decisions only under certain circumstances then both the user and engine have a difficult task to
> deal with that. In particular either one may attribute sensible play to the opponent and get punished for it. In
> that situation we would need to regenerate the reference with a fixed engine."

> "I guess more clearly than my comment about expecting sensible play would be that one of the two (the user or new
> engine) stumbled upon the conditions that elicit irrational play. The point is that we don't want our search or
> user to need to find where the opponent engine has a bug. Instead we should just fix those cases."

* **The principle.** Neither the search nor the user should have to find the opponent engine's bugs. Neither should
  be credited for finding one, or penalised for missing one. Exploiting an opponent bug is not a skill the references
  measure.
* **The trigger.** One side, the user or the newer engine, happened upon the conditions that make the frozen
  opponent play irrationally. The other side did not. The test is NOT whether a side "assumed sensible play and was
  punished". The test is whether the different result comes from an opponent-engine bug that one line triggered and
  the other did not.
* **Both directions.**
  * The user won and the engine lost because the user's line triggered the bug (an ENGINE-LOSES).
  * The engine won and the user lost because the engine's line triggered the bug (an ENGINE-WINS).
  * The engine lost and the user won because the engine's line triggered a bug that hurt EE.

  None of these results counts. Where the engine's win in a MATCH-WIN came only from an opponent bug, that win does
  not count either.
* **What the review must show.** This verdict should be rare: it needs evidence, not a hunch.
  * **The opponent's decision is a bug, shown by NUMBERS, not merely a different choice.** The evidence is the
    opponent quantification of 6.3 item 1. The newest engine sits in the opponent's seat, with the opponent's
    information only and non-clairvoyant forecasts. It scores the frozen opponent's choice against its own best
    option: "took X: est. win 31% ±4; best Y: 58% ±4". The verdict needs a SIGNIFICANTLY bad gap, well outside both
    uncertainties, together with the futures that explain it. The gap must SURVIVE the deep rollout (6.3b): it must
    still be significantly bad at the stopping rung, not just at the review's base K. "The new engine would do
    something else" is never enough. Where the mechanism can be named (a mis-modelled card, a search defect in the frozen version, a defect
    fixed since), name it.
  * **Only one line triggered it.** Show that the bug's conditions arise on one line and not on the other.
  * **The result follows from it.** Replay the triggering line against the newer engine in the opponent's seat from
    that decision. If the different result disappears, the bug is the cause.
  * **The user agrees.** Like every verdict, it is the user's.
* **What happens.**
  * The result is discarded. It counts in no tally: not the agreement rate, not the ENGINE-LOSES count, not the
    ENGINE-WINS count.
  * The reference is marked INVALID against that frozen opponent version in `duel_verdicts.json`.
  * The opponent bug is recorded (which decision, which mechanism), together with the `docs/design/` note or the fix
    that addresses it, so the fix is tracked.
  * **The bug is fixed** in the opponent engine.
  * The reference is then REGENERATED. The user replays the seed pair in the viewer against the fixed opponent
    engine, and the new reference's frozen version is the fix.
* **The user's original game is never deleted** (CLAUDE.md: references are commit-only). The superseded file is
  archived the way an archived list's references are: in a `superseded-<opp tree12>/` subfolder beside it, the same
  convention as `v<N>-<slug>/`. The move happens only as part of this user-agreed verdict, git keeps the history of
  the original path, and the bench skips `superseded-*` folders.
* Until the user replays it, the seed pair has no counted reference. The bench lists it as AWAITING-REGENERATION.
  This is information, not a question.

## 7. Keeping a reference replaying across engine versions

The opponent never changes, by construction. The one exception is the user-agreed OPPONENT-IRRATIONAL
regeneration of section 6.7, which produces a NEW reference against the fixed opponent. EE moves to the newest engine. On every bench run, each reference first
gets a **user-line replay**: the newest EE binary applies the user's decisions by intent, the frozen opponent server
responds, and the run is compared with the recording (opponent decisions, digests, messages per half-turn, outcome).

| status | meaning | whose |
|---|---|---|
| REPLAYS | identical to the recording | - |
| REPAIRED | identical after intent matching (an index shift, an inserted decision type) | - |
| OPP-DRIFT | the frozen opponent responded differently to the same user line | agent |
| RULES-DRIFT | a newest-EE rules or card-data change alters the user's own game, or a recorded pick no longer applies | agent, then possibly user (question 5) |
| UNREPRODUCIBLE | the frozen engine cannot be rebuilt or verified | agent |

Possible causes for each:

* **OPP-DRIFT:** the newest EE projects its board differently (a `Snapshot` baking change, for example the FoV
  "everything is an enchantment" fix), the protocol shim is wrong, the frozen binary was rebuilt unfaithfully
  (toolchain), or the route differs (section 5.1).
* **RULES-DRIFT:** an EE card fixed in `cards.json` or the rules engine, an EE list change (impossible by
  construction: the reference keeps its own list, section 2), or a protocol message the old side cannot apply.

**"A reference that stops replaying is the agent's to fix, never the user's to re-save"** (CLAUDE.md) applies in full.
Every non-REPLAYS status is root-caused by an agent: fix the shim, the projection or the replay checker; rebuild the
frozen engine from its tag; restore the cold copy. It is never listed as "user re-save". A user decision is involved
in only one case: a genuine RULES fix shows the user's original line was illegal or modelled wrong, so no repair can
make it replay as played. The file is still never touched. What happens to such a reference is question 5.

### 7.1 What can and cannot break it

* **Cannot:** opponent card data, opponent rules, opponent search, the opponent's keep table or profile. All of these
  are frozen in the opponent's data tree and binary.
* **Can:**
  * EE's card data and rules (newest), EE's projection to the opponent, and the protocol;
  * the newest importer of the opponent's public-state export (forecasts only: this changes EE's reasoning, never
    the replay);
  * a land's definition looked up by name in the newest `cards.json` (opponent lands are projected with their real
    card, `Snapshot`).

### 7.2 Re-freezing (lossless migration)

If a newer engine, run as the opponent, reproduces EVERY recorded opponent decision and digest on the user's line, the
user's game is, decision for decision, a game played against that newer engine too. The reference could be re-frozen
onto it without loss. That would retire old frozen versions and their protocol shims. Whether that is allowed is
question 6.

## 8. Staged build plan

Sizes are rough (C++ / JS / Python lines; one "agent-day" is one focused agent session). Every stage ends with the
duel gates (units, goldfish and control identity, duel smoke). Every play change to the duel is measured like any
other.

**Stage 1. The process split, plus viewer duel mode** (largest; about 8-12 agent-days).

* 1a. `mtg --version` provenance. The duel wire protocol v1: `PublicView`, `Msg`, `Given`, the combat view, the
  response contexts, and the public-state export. JSON, with round-trip unit tests. About 800 lines.
* 1b. Hooks moved into their owners' processes:
  * blocks and Wave on a mirrored scratch state;
  * FoV, the Devil choice and the end-of-turn fetch crack, by request and reply;
  * the forecast from the public-state export.

  A `--duel-opponent-server` mode (stdin/stdout or a socket; sessions keyed by duel id; multi-threaded). Same-binary
  two-process duels must match the in-process duel where the model is unchanged, and be measured where the scratch
  state changes it. About 1,500-2,500 lines. This is a duel play change: run the duel smoke and a paired A/B.
* 1c. A human EE side: the claude-play frames for the duel, plus the new opponent's-turn decision types (blocks,
  responses, Devil, fetch crack). About 600 lines of C++.
* 1d. `server.js` / `index.html` duel mode: opponent deck selection, the opponent's board and public turn log, the
  defender decision UIs, the undo constraint, the duel save (provenance, tag push, cold copy, digest audit), and the
  `references/duel/` layout. About 1,000-1,500 lines of JS.
* Requires the duel code in the primary checkout's branch (question 1).

**Stage 2. The frozen-opponent runner** (about 4-6 agent-days).

* `scripts/duel_engine.py ensure <tree12>`: build from the `duel-engine/` tag in a scratch worktree (via
  `./build.sh`), lay out the data tree, verify against the cold copy's hash or by user-line replay, and restore from
  the cold copy when a rebuild cannot be verified.
* Batch support: a duel job whose side B names a frozen engine. The batch driver starts one opponent server per
  version and pools every duel of every reference into one `mtg --batch` (no per-reference loop). Its heartbeat
  covers both processes.
* The protocol-version shim table in the newest binary.
* The user-line replay check with its status classes (section 7).

**Stage 3. The bench** (about 2-3 agent-days).

* `scripts/duel_ref_bench.py`: for every duel reference, (i) the user-line replay status; (ii) the newest EE engine at
  its shipped duel config, EE's mulligan FORCED to the user's (count and bottoms, as `ref_bench.py --force-mulligan`
  does, so the comparison measures play) and the opponent's mulligan checked against the recording; (iii) the outcome
  class.
* The report: the agreement rate per opponent deck and overall, the ENGINE-LOSES queue, the ENGINE-WINS list, the
  turn delta as information, and "draws aligned until".
* Writes `test/duel_ref_bench.json` beside `test/ref_bench.json`. One pooled batch, the box's one big run.

**Stage 4. The review tool** (about 7-10 agent-days, most of it the RESAMPLE estimator, the futures grouping and
the deep-rollout ladder).

* `scripts/duel_ref_review.py build|status|mark`:
  * divergence finding by intent;
  * the win/loss ladder;
  * the engine's fan with scores and its score of the user's move;
  * forecast vs actual;
  * RESAMPLE (6.3): win-probability estimates with uncertainty for the opponent's choices (the newest engine in its
    seat) and for both EE lines, the futures grouped into weighted branches with sample games, pooled as one batch per
    review, on demand, never in the bench;
  * the deep rollout's effort ladder with its convergence display and the LUCK CHECK outcome (6.3b);
  * the `MTG_NC_SEARCH` hint for ENGINE-WINS;
* The review page: an extension of `tools/replay/review.html`. It shows the two lines side by side, the forecast
  beside reality, each choice's estimate with its futures as weighted branches, and a field for the user's verdict and
  disagreement.
* Verdicts in `references/review/duel_verdicts.json`.

Order constraint: stage 1a/1b must be in the recording binary before the first reference is saved (section 3.2,
bootstrap). Stages 2-4 can follow at any pace: a reference recorded on a protocol-v1 binary stays benchable for good.

## 9. Open questions for the USER

Each question has a recommended default. Work proceeds on the default until the user answers.

1. **Landing the duel code on the shared branch.** The viewer may run only from the primary checkout, so the user can
   record duel references only once the duel runner and duel mode are on `phase-1-2-deck-analyzer`. Today all duel
   work lives on `wip/duel-s1` (own-branch work, deliberately off the shared branch). **Default:** land when stage 1
   passes its gates. The duel code is reached only by duel jobs and the duel viewer mode, and the goldfish and
   control identity gates (12/12 on the current branch) show it is inert elsewhere. Until then, stage 1 is developed
   and tested on `wip/duel-s1` with no user recordings.
2. **Undo and replayed seeds in duel mode.** Undo past anything the opponent revealed, and replaying a seed pair
   already played, both give the user knowledge of the opponent's hidden hand. **Default:** undo is free within the
   user's own half-turn until the opponent reveals anything, and disabled after that. Every undo is logged. A replayed
   seed pair is marked `seed_seen_before` and excluded from the agreement rate. The exception is the regeneration
   that verdict 3 requires (section 6.7). It is counted and marked `regenerated_from: <old file>`, because it is
   necessarily a seed the user has already seen.
3. **What the user is shown of the opponent.** The engine sees only the opponent's permanents, life and poison (the
   channel carries nothing else). Real MTG also makes the opponent's graveyard, exile, hand size and library size
   public. **Default:** show the user everything that is public in real MTG. This is a known asymmetry in the user's
   favour, and it becomes a review explanation when it matters ("the engine could not see the opponent had 1 card
   in hand").
4. **An interim, non-frozen bench.** Before stage 2 exists, the newest binary could play both sides with the
   opponent's recorded config. That is not "locked" (section 3.3). **Default:** no interim bench. Stage 2 comes before
   any outcome is reported. The same-binary mode is used only inside stage 1 testing.
5. **A rules fix that invalidates the user's own line.** When a genuine rules or card-data fix to an EE card shows the
   user's recorded line was illegal, or modelled wrongly, so that no repair can replay it as played. **Default:** the
   file is untouched. The user's line is replayed by intent up to the first affected decision, and the reference is
   marked `RULES-INVALIDATED <commit>` in the verdict file and excluded from the agreement rate. It is listed in every
   bench report, so the user can decide to replay that seed pair.
6. **Re-freezing an opponent.** May a reference's frozen opponent be moved to a newer engine when that engine
   reproduces every recorded opponent decision and digest on the user's line (section 7.2)? **Default:** only as a
   fallback, when the original frozen engine cannot be rebuilt or verified. The original version stays the reference's
   identity while it works.
7. **Which matchups to record first.** **Default:** the opponents where EE is closest to the USER's >50% anchor and the
   duel engine is most informative (Giants, Prevent Damage, Creature Giving, Unpredictable Cyclone; exp3 B 51-56%),
   then the losing creature matchups (Merfolk, Spirits, Dragons). Start with about 10 games per opponent, and play on
   the play and on the draw.

## USER ruling 2026-12-09: start small, grow as time allows

USER, verbatim, on the proposed default of ~10 games per opponent on the play and on the draw: *"3 is potentially okay, but
that might end up being too many games for the user to play when you have games for every ordered pair of 2 decks. We
should just do it in a way that we can manage with less and add more as time allows."*

So the reference set has no fixed quota. The viewer offers the NEXT useful duel (opponent deck, play/draw, seed pair)
from a coverage list, starting with EE against the decks already in the 1v1 gauntlet, and the report shows coverage per
ordered pair (how many references, on the play/on the draw) rather than a target to reach. Defaults: the first pass is
one game per opponent; play/draw alternates across successive games; more come only as the user has time. Every
measurement built on the references (agreement rate, per-pair numbers) states its n per pair; nothing waits on a pair
reaching a count.

**Follow-up, same day (USER, verbatim):** *"All that said, I do want to make a significant number of reference games as I
think that will be the only thing keeping the engine honest here and the problem is a very difficult one, so we do need a
significant number."*

So "start small" is about the ORDER, not the total: the reference set is meant to grow large. Consequences:
* The coverage list orders duels by what a reference is worth: first breadth (every gauntlet opponent, play and draw),
  then the pairs where the engine looks weakest (EE's worst matchups, the games the A/B flips, duels whose forecast
  was close), so each game the user plays buys the most honesty.
* Reference throughput matters: the viewer must make a duel quick to play (no waiting on the opponent's search beyond
  what play needs, quick save), and the replay/agreement report must handle hundreds of references per deck pair.
* The engine's duel A/B numbers are checked against the references as they accumulate; a reference the engine loses
  where the user won is a defect to root-cause (same standing as goldfish references).

## 10. Duel replay viewer: engine vs engine, before the user plays (built 2026-12-09)

USER, verbatim (2026-12-09): *"Another thing I think is necessary before I play games against the engine is a replay
viewer that shows one card played at a time for 1v1. I would like to evaluate the play of each player before I play
against them as we need that feedback first."* and *"The speed should be configurable in case it runs too slowly of
course."*

So the user's per-step feedback on engine-vs-engine duels comes BEFORE recording duel references (stage 1 play).

* **Recording (engine, LOG ONLY).** With `--game-trace-dir D`, `RunDuel` writes `D/<job>_gi<n>_duel.json` beside the
  per-side logs: one merged timeline in true game order. Each side's `GameLogger` gets an observer (called after every
  recorded action, at phase start and commit; nothing is folded into the digest), and the duel's own decision points
  add steps: the attack declaration and the defender's blocks (the block hook), every response-window line of the
  non-active side (Wave exile, Force of Vigor cast, HOLD = the window passed), the end-of-turn fetch crack / gift
  choice, TURN / END_TURN markers, the cross-side SYNC after each turn, mulligans/keeps, GAME_OVER. Each step carries
  BOTH boards (life, battlefield with tapped / counters / P/T / tokens / new, hand incl. staged, graveyard, exile,
  library count). During X's turn the defender's battlefield and life are X's state's view of it (where blocks, Wave
  exiles and damage happen first); its hidden zones are its own state. The `[duel-*]` lines printed since the previous
  step (they now go through one `Trace()` that also writes stderr unchanged) are the step's "why". The two per-side
  logs are unchanged (`WriteToFile` output is byte-identical; `GameLogger::ToJsonString` is the same document).
* **What the "why" shows / does not show yet.** Shown: the per-turn forecast of the other side (`[duel-dev]`), the block
  search (candidates, chosen, rule, tier/clock), Force of Vigor windows (cost, candidates scored, pass-vs-cast keys,
  race ties, pitch), Wave exiles (subsets, counters left), end-of-turn crack/gift choices, and the channel messages
  (SYNC), and the side's own turn search (`[search]`, below).
* **The own-turn search in the "why" (roottrace, built 2026-12-09, LOG ONLY).** What it needed: TurnSolver's root
  (`SolveWithLookahead`) already scores every root candidate exactly at a budgeted root -- the exact tie prune is OFF
  there by design, its escalation pool needs every score -- and the existing `--trace-solve` prints those scores, but
  that trace is process-global (every thread of a batch), aimed by turn number, writes only to stderr, and DISABLES the
  tie prune where it would apply (an unbudgeted root), so it is not a play-identical instrument. `src/ai/RootTrace.h`
  is: a thread-local sink pointer, armed only on the duel side threads while a replay is recorded; the OUTERMOST solve on
  such a thread (no search root state yet, so never inside a rollout) records the candidates of its last COMMITTED
  pass (PlanDesc, rollout win turn, graded no-win leaf key, plan value; breakpoint / group-wave variants marked), and
  the pass's best. It copies values the search computed anyway and gates nothing. Cost: off = one thread-local load
  per SolveWithLookahead call; on = one PlanDesc string per root candidate per pass (tens per decision, against
  thousands of rollouts). `ReplayRec::DrainSearch` turns each record into `[search]` lines on the next step. Gaps,
  stated in the viewer README: the order shown approximates the search's tie rules (the `chose` field is exact); a
  candidate cut before its rollout (`fb_strict`, kill-only skips) is not listed; later stages that replace the root's
  pick (the committed multi-turn line, escalation re-solves, the blind view) show as further solves, not as one
  verdict. Only BUDGETED roots are shown: the unbudgeted outermost solves on a side thread are playouts and forecasts
  (782 of them against 3 decisions in the smoke duel). **Open gap: Enchanted Evening's own turns show no `[search]`
  line.** EE decides through the full-depth line search (`TurnSolver::FullSearchLine` / `FullSearchLineHybrid`, the
  `[fd]` path in AIEngine), whose inner per-turn solves are unbudgeted; `SolveWithLookahead` is only its fallback. The
  same recorder pattern applies there (arm on the outermost `FullSearchLine*`, record its committed pass's root
  options with their line win turn / leaf, drain into the why), still log only and cheap (one PlanDesc per root option
  per pass); it needs a TurnSolver.cpp rebuild and a regenerated set, so it follows set1 rather than delaying it.
  Identity: proved with the set1 digests below (trace+recorder on vs off vs the pre-change binary).
* **Viewer.** `tools/replay/duel.html`, served by the play server at `/duel-replay` (so it runs from the primary checkout
  under the refsafe gate). Picker opponent -> duel; B on top, EE below; hide-opponent-hand toggle (EE's view); auto-play
  with a configurable per-action delay (Very slow 5 s ... Turbo 0.15 s, remembered across sessions) and optional stop
  at the next decision of A or B; jump to next turn / next decision of A / of B. Usage: `tools/replay/README.md`,
  "Duel replays".
* **Feedback = USER work.** `references/duel/review/replay_feedback/vs-<Opp>/<job>_gi<n>.json`, append-only (verdict
  good / misplay / rules-bug / unsure + note per step, overall notes), saved through `refsafe.protect` like a reference.
  Nothing reads it automatically yet; triage of the user's verdicts is the next step after the first batch of feedback.
* **Sets.** `scripts/duel_replay.py sample|pick|index`. USER (2026-12-10, verbatim): *"I would like to view a
  representative sample (maybe 5 games each) of Enchanted Evening vs each matchup we can run to start."* So **set1** =
  `sample`: 5 seed pairs per gauntlet v2 opponent deck, drawn uniformly at random from
  `build/scratch/duel/gauntlet_v2/full_manifest.json` with RNG seed **20261210** (recorded in `set1/picks.json`), 21
  decks = **105 duels**, Breaching excluded (earlier ruling). No result filter: the win/loss is whatever the binary
  plays. Binary = feature/control-mode `fb4e7cf17` (cand11) + the logging-only replay commits, generated as one pooled
  batch on the small lane (BOX.lock held by the cand11 A/B), indexed while it ran. (`pick`, the first draft's one EE
  win + one EE loss per deck from older results, is kept for targeted sets.) Replays live on the build volume
  (`build/scratch/duel/replays/<set>/`); an on-demand seed pair can be generated from the page.
* **set1 as generated (2026-12-10, binary = src of `e1f82df96`, i.e. feature/control-mode fb4e7cf17 + the replay
  commits; lane, 2 threads, 03:38-08:00 UTC).** 105/105 replays written and indexed; `duel_replay_check.py` 105/105
  consistent (after the viewer's live-zone precedence rule); server check passes. EE won 56, lost 49. Per opponent (EE
  W-L of 5): Anti-Lifegain 3-2, Boars 3-2, Burn 3-2, Creature Giving 4-1, Critter Lifegain 4-1, Unpredictable Cyclone
  4-1, Dragons 5-0, Landfall Elementals 1-4, Galadriel 1-4, Giants 4-1, Hydras 4-1, Landfall 3-2, Merfolk 4-1, Merfolk
  Turns 2-3, Mill 1-4, Modern RW Burn 0-5, 1 Drop Burn 0-5, Prevent Damage 3-2, Snow 4-1, Spirits 2-3, Stompy Surprise
  1-4. (5 per deck: a viewing sample, not a measurement.)
  **Identity (play-neutral logging), proved:** the same 105 seed pairs replayed with trace+recorder ON (R), trace OFF
  (N) and on the pre-replay cand11 binary (O): `duels=105 decks=21 differences=0` (per-side outcome, round, life and
  action digests; `build/scratch/duel/replays/set1/ident.txt`).
* **set2 = the same 105 picks on the NON-CLAIRVOYANT engine (2026-12-11; the viewer's default set).** NC landed on
  feature/control-mode at `996f4817c` (USER 2026-12-10: duels are non-clairvoyant about a side's own library; the
  batch default, `"nc": "on"` written into set2's manifest for the record). USER, verbatim: *"My hope is that the
  non-clairvoyant 1v1 play will be much closer to human play and hence be easier to evaluate."* Binary =
  `build/scratch/duel/nc/binland/mtg` (built from 996f4817c, sha256 in that directory; it carries the replay recorder
  and roottrace, both landed); the manifest is set1's with `"nc": "on"`, so the seed pairs (rng 20261210) are identical
  and only the engine differs. One pooled batch under BOX.lock, 24 threads, 04:10-04:40 UTC. 105/105 replays written
  and indexed (`build/scratch/duel/replays/set2/`), `duel_replay_check.py` 105/105 consistent. The viewer now has a
  SET picker (label, size, EE W-L); set2 opens first (`--order 0`), set1 stays available as "set1: clairvoyant (cand11
  fb4e7cf17)". The two sets replay the same seed pairs as DIFFERENT games, so set2's replays have their own feedback
  keys (`set2__<job>_gi<n>`; set1 keeps its original keys).
  EE W-L of 5 per opponent, **set1 (clairvoyant) -> set2 (NC)**: 1 Drop Burn 0-5 -> 0-5, Anti-Lifegain 3-2 -> 2-3,
  Boars 3-2 -> 2-3, Burn 3-2 -> 2-3, Creature Giving 4-1 -> 3-2, Critter Lifegain 4-1 -> 1-4, Dragons 5-0 -> 3-2,
  Galadriel 1-4 -> 1-4, Giants 4-1 -> 4-1, Hydras 4-1 -> 2-3, Landfall 3-2 -> 3-1 + 1 draw (e165_g08 reached the
  15-round limit at 13-10 life), Landfall Elementals 1-4 -> 3-2, Merfolk 4-1 -> 3-2, Merfolk Turns 2-3 -> 2-3, Mill
  1-4 -> 2-3, Modern RW Burn 0-5 -> 0-5, Prevent Damage 3-2 -> 3-2, Snow 4-1 -> 4-1, Spirits 2-3 -> 1-4, Stompy
  Surprise 1-4 -> 0-5, Unpredictable Cyclone 4-1 -> 4-1. **Total 56-49 -> 45-59 (+1 draw).** A viewing sample (5 per
  deck), not a measurement: the NC A/B (docs/design/duel-nc.md) is where EE's NC cost is measured; the drop here is in
  line with NC removing EE's knowledge of its own draws.
* **set3 = the same 105 picks at the INTERIM DEFAULT K = 4 (2026-12-13; the viewer's default set since then).**
  Engine = feature/control-mode a9c5ac3e3 (NC, the EE-defence landing) + the triggered-draw DRAW log (5fe64189e: the
  replays now show Silvergill Adept / Ice-Fang Coatl draws) + `duel::kDefaultNcK = 4` (duel-nc.md 7.7; USER 2026-12-13:
  *"if it means the number of unknown card samples we take it has to be higher than 1"*, and *"I want to get much
  closer to true play with these changes before I evaluate anything."*). Binary `build/scratch/duel/replays/set3/bin/mtg`
  (src tree 8413c095b, branch wip/duel-set3). Manifest = set2's with `nc` on, `nc_known` on and explicit
  `a_nc_k` / `b_nc_k` = 4, so the seed pairs are identical and only the engine differs. Two arms on one binary: R (trace +
  log, the replays) and N (plain) -- `ident.py` R vs N: 105/105, **differences=0**; `duel_replay_check.py` 105/105
  consistent. Indexed `--order 0`; set2 moved to order 1, set1 to 2 (both still listed). Replay keys `set3__<job>_gi<n>`.
  EE W-L of 5 per opponent, **set2 -> set3**: 1 Drop Burn 0-5 -> 0-5, Anti-Lifegain 2-3 -> 1-4, Boars 2-3 -> 3-2, Burn
  2-3 -> 1-4, Creature Giving 3-2 -> 3-2, Critter Lifegain 1-4 -> 2-3, Dragons 3-2 -> 4-1, Galadriel 1-4 -> 1-4, Giants
  4-1 -> 5-0, Hydras 2-3 -> 1-4, Landfall 3-1-1 -> 5-0, Landfall Elementals 3-2 -> 2-3, Merfolk 3-2 -> 0-5, Merfolk
  Turns 2-3 -> 3-2, Mill 2-3 -> 2-3, Modern RW Burn 0-5 -> 0-5, Prevent Damage 3-2 -> 3-2, Snow 4-1 -> 4-1, Spirits 1-4
  -> 1-4, Stompy Surprise 0-5 -> 2-3, Unpredictable Cyclone 4-1 -> 3-2. **Total 45-59-1 -> 46-59** (25 outcome flips,
  13 to EE / 12 to the opponent; 20 of 105 games byte-identical to set2). A viewing sample, not a measurement (the K
  A/B in `build/scratch/duel/nckK/` is). CPU: 14.7 core-h per arm (set2 6.6). The arms ran at MTG_RSS_CAP_GB=8 each
  and hit the cap twice at 12 and 6 threads (plan cache 2.4 GB + the K = 4 workers); `--resume` retries finished
  them at 3 threads, which made the tail long (08:59-13:05 UTC). A 12-thread K = 4 batch needs a cap of ~12 GB.
* **Checks.** `test/duel_replay_check.py <trace dir>` (per-side action streams reproduced exactly, mulligans, card
  conservation, card moves, life deltas, turn order) and `--syntax` (page + server module).
