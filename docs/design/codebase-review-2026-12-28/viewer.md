# Review: PLAY VIEWER (snapshot review-1227, 4df8cc9d7)

Method: code reading of tools/play/server.js and refsafe.js (whole), and the step / save / undo / session parts of index.html and
the claude-play harness in src/main.cpp. No viewer was contacted, no game was run. READ = seen in code. MEASURED = I ran a small
isolated script or counted over references/. INFERRED = follows from the code but not reproduced. Paths are relative to the snapshot.
None of the items changes autonomous play or smoke/regression ground truth unless stated.

## Ranked recommendations

### 1. Freeze the game's identity at New game (today it is re-read from the top bar on every request)
- Kind: bug (a reference can be saved under the wrong game; a game can be derailed mid-play). Effort S.
- Evidence (READ): `cfg()` (index.html:778-790) takes deck, version, seed and gameIndex from the live `#deck` / `#version` / `#seed`
  controls for EVERY request, with `S.choices` from the running game. Those controls stay enabled during play; `newGame()` (8302)
  records no identity in `S`. `saveRef()` (8424 on) also builds its payload from `cfg()`.
- Path: finish seed 12, type 13 in the Seed box to prepare the next game, then press "Save as reference". The payload is seed 13 with
  seed 12's picks. The server sees a new `gameKey` (server.js:1358), makes a new session with an EMPTY frame ledger (1434), so the
  save audit has only its out-of-range test. Changing the box mid-game sends the next step to another game.
- Consequence: usually a failed save, and the retry entry in browser storage holds the wrong seed too, so the retry can never work.
  If the stray replay happens to finish with in-range picks, it is written as seed 13's reference, over an existing one (which is
  backed up first). That last case is INFERRED, and unlikely per game; the failed save is the common outcome.
- Change: `newGame()` stores `S.game = {deck, version, seed, gameIndex}`; `cfg()` reads it. Show "playing: <deck> seed N" when the
  controls differ. Leave `checkReference()` on the controls, since it is about the next game.
- Risk: low; client tests that set `S` directly need `S.game`. Verify: in viewer_client_check.js, change `#seed` after a step and
  assert the step and save payloads are unchanged.

### 2. Tie each reply to the request that asked for it; make failed requests recoverable
- Kind: bug. Effort S/M.
- Evidence (READ), three paths:
  a. Undo during a pending step. `undo()` (8359) and `rollbackStep()` (8322) do not check `S.busy`, and the Undo button is not
     disabled while a step runs (it is only set at 8158, 8217, 8253). Undo pops the choice, its `step()` returns at once because busy,
     then the old reply is shown by `advanceTo`. The board is now one decision ahead of `S.choices`, so the next click is recorded
     against the wrong frame.
  b. New game / Next game during a pending step. `newGame()` replaces `S` with `busy:false` and has no guard. The old `step()` then
     resumes and writes the OLD game's decision into the new `S` (8239-8290 use the global, with no token).
  c. `/api/validate` failure. `commitLine()` (4047-4052) sets `S.busy=true` and awaits `post()` with no catch. If the server is
     restarting, `busy` stays true and Commit, Pass and step are dead until New game, which discards the game. `step()` has a Retry
     button for the same failure; `storeArtifact()` (4957) also has no catch and stays at "saving…".
- Server half of (b): the first request's handler falls through to `killIsession(); return runStep(...)` (server.js:661-662).
  `isession` is global, so it kills the NEW game's child and then replays the abandoned game with a blocking `spawnSync`. The new game
  waits for the old one.
- Change: a request counter on `S`, compared after each await; undo during a pending step either waits or cancels it; try/finally and
  the existing Retry panel in `commitLine`; on the server, kill only the session the handler owns and return "superseded" instead of
  falling back.
- Risk: low to medium (auto-advance and macros call these functions). Verify: client check with a delayed `fetch` stub for a, b and c.

### 3. Keep an unfinished game across a reload, crash or restart
- Kind: safety of user work. Effort M.
- Evidence (READ): the only stored game data is `mdt_pending_references_v1`, written when Save is pressed (8385-8441). There is no
  `beforeunload` handler and no server-side journal. New game and Next game discard the current game with no confirmation, including
  a WON game whose Save has not been pressed. A reload loses everything.
- Cost: long hand-played games (references go up to about 60 decisions with hand-sequenced lines) exist only in one tab. The code
  already records one such scare: "the game existed only in the browser" (server.js:424-430).
- Change: after each accepted step, store the identity, choices, steps and side channels in localStorage; offer "Resume <deck> seed N,
  decision K" on load. Ask before New/Next only when a finished win is unsaved. Drop the draft on save or explicit discard.
- Note: a resume replays on the current engine, so it needs item 4's check. Verify: jsdom test that reloads mid-game and compares the
  decision reached.

### 4. Close the save audit's restart hole
- Kind: safety (wrong reference saved). Effort M.
- Evidence (READ): `auditTrace()` (server.js:1476) compares against a ledger held in server memory. After a server restart that ledger
  has only frames served since, and those come from whatever engine is on disk now. Earlier frames count as `unverified`, which is
  returned (1593) but never shown: index.html does not read `verified` or `unverified`. The README says a restart leads to a refusal;
  that is only true if a pick is out of range or the board changes AFTER the restart.
  The engine also does not report picks left over when the game ends: `RunClaudePlay` finishes without comparing `cursor` with
  `choices.size()`, which is the "remaining picks were simply never consumed" symptom of the 2026-09-10 incident.
- Also: `frameFingerprint` (1448) compares counts (hand size, battlefield size), life and float, not card names. Two boards with the
  same counts look equal.
- Change: (i) add `choices_total` and `choices_used` to the result frame and refuse a save when they differ; (ii) let the client keep
  the fingerprint of each frame and send it with the save, so the check survives a restart; (iii) add sorted card names and tapped
  state to the fingerprint; (iv) show "N of M decisions verified".
- Risk: (iii) could refuse a good save if a name or tap state legitimately differs between live and replay; run it in report-only mode
  over real sessions first. (i) must allow a win that ends the game with auto-passes queued.
- Verify: viewer_save_parity_check.js plus a case that clears the ledger mid-game and swaps in a different binary.

### 5. Slow frames: do not kill at 120 s and then start over, blocking everything
- Kind: performance / bug. Effort M.
- Evidence (READ): `awaitIsession` gives up at `STEP_TIMEOUT_MS` = 120 s (server.js:80, 508). The caller kills the child and calls
  `runStep` (635-636, 661-662), which replays the whole prefix with `spawnSync` under a second 120 s limit (431-433). A frame that needs
  longer than that can never be reached: the user waits about 4 minutes for an error and the game is stuck. During the second half
  Node is blocked, so other tabs, hints and even the page itself do not load. Validation has the same shape (532, 702-706, 895).
  This already killed one game (docs/design/saturated-human-enumeration-collapse.md:33); that fix narrowed the menu, not this path.
- Also: a save replay is a `spawnSync` with no limit (431), correct for safety but the viewer is frozen until it ends.
- Change: wait on the live child with no limit, show elapsed time in the page and a Cancel button that kills it; use the stateless
  fallback only when the child DIED; make the fallback, validate and save spawns asynchronous through the existing
  `spawnAsyncCollect` (714). This also matches the repo's no-timeout rule.
- Risk: async saves need a "saving" guard so the pinned binary is not dropped mid-save. Verify: an MTG_BIN stub that sleeps.

### 6. A second tab or client can unpin the engine in the middle of a game
- Kind: bug / safety. Effort S/M.
- Evidence (READ): there is one `gsession` (server.js:1354). Any request for a different game key drops the current pin, deletes the
  copied binary and clears the ledger (1423-1434). The first game's next request pins again, from whatever build is on disk NOW, even
  though it is half played. The comment at 1414 says mid-game requests keep their pin; that holds only for a single client.
- Path: two tabs, or an agent posting to the live server while the user plays. If a build landed in between, this recreates the
  2026-09-10 failure, with an emptied ledger.
  Two tabs on the SAME game overwrite each other's ledger, and a good save can be refused.
- Change: a small map of sessions by game key (for example the last 4, evicted by age, never while a request is running), each with
  its pin, ledger and child. Add a per-tab id to the key to separate two tabs on one game.
- Verify: extend viewer_save_parity_check.js to interleave two games with a binary swap between steps.

### 7. Jitte prompt is keyed by a different turn number from its answer
- Kind: bug (can loop forever). Effort S.
- Evidence (READ): the engine looks up `jitte_by_turn.find(s.turn_number)` in the Jitte chooser, while firebreathe, storage-hold,
  attackers and tap-pref use `s.TurnSeq()`. The page stores the answer under `turnKey(d)`, which is `turn_seq` when present
  (index.html:2394, 7627), and the replay checker also writes `_tkey` (test/viewer_protocol_check.py:697).
- Path: `TurnSeq()` = turn_number + extra turns + free turns (GameState.h:962). `MTG_FREE_TURNS` is on by default, so an opponent with
  no land and no creature at end of turn gives a free turn. From then on, a double striker carrying the Jitte prompts, the answer is
  stored under seq, the lookup by round misses, and the same prompt returns. A later round can then pick up the stale answer.
- Reach: Kitty Equipment (and its archived lists) and Martyr Lifegain hold the card; it needs a double striker and an earlier free
  turn, so it is rare. MEASURED: only one saved game in those decks' references has a Jitte frame, and it has no free turn.
- Change: use `s.TurnSeq()`. It is identical when no free or extra turn was taken, so existing references are unaffected.
- Verify: a scenario with one free turn before the prompt; answer once and assert the game advances.

### 8. Reject requests that did not come from the viewer's own page
- Kind: safety. Effort S.
- Evidence: no route checks Host, Origin or Content-Type (server.js:1656-1858). MEASURED with the same body-reading logic on a
  throwaway port: a cross-origin `text/plain` POST is parsed as JSON and served. So any web page open in the browser can POST to
  localhost:8080: start engine processes, write files under logs/, or run a save, which writes under references/ and pushes a git
  branch. With no Host check, DNS rebinding would also expose replies. The devcontainer notes start it with `PLAY_HOST=0.0.0.0`
  (docs/design/bruna-state-2026-10-06.md:74), so other hosts on that container network can reach it as well.
- Not a problem: arguments go to `spawn` as an array (no shell), deck and version paths are properly confined, seeds are integers.
- Change: for POST, require `Content-Type: application/json` and, when an Origin header is present, that it matches Host; for all
  routes accept only localhost / 127.0.0.1 / [::1] Host names plus an optional `PLAY_ALLOWED_HOSTS`.
- Risk: a user reaching it by another host name needs that variable; the error should say so. Verify: a few requests in a test.

### 9. Reference safety: four small gaps in refsafe
- Kind: safety. Effort S. The layer is otherwise sound (see the end).
- Evidence (READ):
  a. A failed push is retried only by the NEXT save. The startup scan skips files already on the LOCAL autosave branch
     (refsafe.js `scanUnprotected`), so after a restart nothing pushes and the red banner is gone (`lastSaveBackup` is in memory).
  b. Before overwriting a reference, the result of `backupFile` is ignored (server.js:1824). If the copy fails, the save goes on.
  c. When origin is ahead, `pushAutosave` lays ALL local files over the remote tree, so an older local copy can replace a newer one
     saved on another machine at the branch tip. History keeps both.
  d. The save reply waits for `git push` with no bound, so a hung network looks like a hung save.
- Today: local and origin `references-autosave` are the same commit in this clone (MEASURED), so nothing is currently exposed.
- Change: at startup, push when the local branch is not contained in origin's and keep the banner until it is; refuse to overwrite if
  the backup failed; overlay only files changed since the merge base; reply after the commit with `pushed: pending` and let the page
  poll `referenceSafety` (the client already renders "push pending").
- Verify: viewer_reference_backup_check.js already uses scratch repos; add one case for each.

### 10. Record what a reference was played on (decklist hash, engine source, format number)
- Kind: process / replay robustness. Effort S to add, M to use.
- Evidence (READ): `WriteClaudePlayTrace` (main.cpp:7664) writes seed, result, mulligan and one key per past rule change. It does not
  write the deck, the list version, a decklist hash or the engine source. When a list changes in place, only the folder convention and
  the hand-kept `REFERENCE_DECK` map say which list a game belongs to. `play.sh` builds only when the binary is MISSING, so after a
  pull the viewer can record on an older engine and nothing says so.
- MEASURED: 1,169 references (209 MB); 16 `--legacy-*` replay flags in main.cpp; each stamp is absent from between 559 and 1,078
  references. Every new rule adds a key, a flag and a checker branch, and a missed stamp appears later as unexplained drift.
- Change: write `deck_sha`, `list_version`, `engine_src` and `format: N`. Future rule changes can then key on the format number. Have
  the checker report "decklist differs from the recorded one" before trying to replay. Show the engine's source tree in the viewer
  and warn when it is not HEAD:src. Never rewrite old files; they keep today's rules.
- Risk: additive keys; confirm ref_regenerate.py and the replay viewer ignore unknown keys. Conflicts: any branch adding a stamp.

### 11. The background reference bench can stamp results from an old engine as current
- Kind: bug / process. Effort S.
- Evidence (READ): opening the deck list calls `benchState`, which starts `ref_bench.py` for every stale deck (server.js:1115-1144).
  The script runs `build/Release/mtg` (ref_bench.py:40) but stamps `git rev-parse HEAD:src` taken when it WRITES (write_json). After a
  pull without a rebuild, old-engine results are marked fresh, and will not be re-run. No binary-versus-source check exists there.
  It also passes no `--threads`, so it uses the engine's automatic count beside the user's game and any large run, and it modifies the
  tracked test/ref_bench.json in the primary checkout.
- The USER asked for this background refresh (2026-08-27), so keep it. New here: the wrong stamp, and the later rule (2026-11-20) that
  small jobs beside a big run use at most 2 slots through scripts/box_lane.sh.
- Change: skip the refresh, with a visible reason, unless the binary matches HEAD:src (item 10 supplies the identity); take the stamp
  before the run and discard the result if it moved; run it through box_lane with 2 slots.
- Verify: `--stale-only` with a deliberately old binary must leave the row stale.

### 12. One helper for the positional choosers
- Kind: simplification. Effort M. Lowest priority.
- Evidence (READ): main.cpp repeats the same block for each decision type: read a pick, count it, write the trace entry, else print the
  markers, flush, wait, `goto claude_retry_N`, exit 70. MEASURED: 93 lines mention `claude_retry`. Every new decision type copies it,
  and the inconsistent Jitte key (item 7) sits in the sibling blocks for keyed prompts.
- Change: `template<class Emit> int NextPick(Emit emit)` that owns the loop, trace and markers; each chooser keeps only its emitter and
  its interpretation of the pick. Leave the main-phase chooser alone (validation and pins make it different).
- Benefit: roughly ten lines less per type, and one place to add the leftover-pick count (item 4).
- Risk: output must stay byte-identical; multi-integer replies need a variant. Verify: interactive_parity_check.py and
  viewer_protocol_check.py --strict before and after.
- Conflicts: every branch that adds a decision type; do it when those have landed.

## Small fix to fold into any of the above
- Child output and request bodies are joined as `string += Buffer` (server.js:147, 645, 720, 871). A two-byte letter split across chunks
  becomes replacement characters (MEASURED on "Kíli"). Two cards are affected: "Kíli the Resourceful" and "Galadriel of
  Lothlórien". Rare per frame; the queued line would then not match. Fix: `setEncoding('utf8')` on each stream.

## In-flight work
shrines-analysis changes the viewer area slightly (3 files, 15 insertions). Many origin/wip/* branches also touch main.cpp or
tools/play (the cantrips-* and bucket-bottom-* series about 80-180 lines; build-ccache and castorder-a..d about 1,500 lines). I stopped
that comparison part-way, so the list is incomplete. Items 1-3, 5, 6, 8, 9 are confined to tools/play; 7 is one line; 4, 10 and 12
touch main.cpp.

## Suggested order
1, 2 and 7 are small and independent. Then 6 with 4, then 5, then 3 (which benefits from 4). 8 and 9 fit anywhere.

## Checked and found sound
- Startup refusal for temp directories and linked worktrees; private-index autosave commit with compare-and-swap; backups never
  overwrite; the startup scan of untracked and modified files.
- Staged save: a diverged replay never reaches references/, and a pressed Save is kept in browser storage until it succeeds.
- Path handling and command construction in server.js (allow-listed version, basename, containment re-check, no shell).
- Cast-order and full-enum pins are written into the trace, so a saved reference carries them; the prefix and cast-order rules for
  reusing the live child are conservative.
- The search-default hint is cancelled when answered, cached, and never blocks the human; late hint replies are matched to their frame.
- Missing human decisions: I read the "Known gaps" list in tools/play/DECISIONS.md and found no further gap. I did not audit card by
  card, so this is not evidence that there is none.
