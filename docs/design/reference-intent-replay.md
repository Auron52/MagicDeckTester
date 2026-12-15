# Reference stability: intent replay for the protocol check (2026-07-30)

**Outcome:** `test/viewer_protocol_check.py` now replays references by INTENT (plan content +
engine defaults) instead of raw positional indices. On the same binary the same 140 references
went from `105 ok / 34 play-drift / 1 mull-drift` to
**100 ok / 38 repaired / 0 play-drift / 0 enum-gap / 2 shuffle-dead** — the two survivors being
the old Hinata2 refs (s2_gi1, s12_gi11; saved 07-02/07-08, pre-stable-shuffle), i.e. exactly the
already-accepted mid-game-shuffle class and nothing else. No engine change was involved — the
"drift" was a measurement artifact.

## Trigger

After pulling the accelerant-ordering/mana-bound commits (`cb806c8..e97c85a`), the viewer checks
reported 34 play-drift. A pre-pull A/B showed 33 of 34 were IDENTICAL pre-pull — the pull changed
exactly one reference (Dragonstorm s30_gi29, an index shift, its recorded line still wins T4).
The user (correctly) rejected "stale references" as an explanation and asked for root causes.

## Why index replay lied

A reference records each pick as a positional index into that step's plan list, PLUS the full
plan description (`summary`/`land`/`casts`) and the full decision frame. The positional stream
breaks — silently, in both directions — whenever the engine evolves:

1. **Inserted decision points.** A decision type added after a reference was saved (`target` for
   Searing Blood/Blaze 6fb1de6d, `land_entry` fc3d1c61, `sacrifice`, `replicate`, re-prompt
   main_phase frames from #12) consumes the NEXT recorded pick, sliding the whole stream by one.
   12 of burn's 16 references "did not terminate" this way — their lines were perfectly intact.
2. **Enumeration growth/reorder.** A wider or reordered plan list re-points a recorded index at a
   different plan ("pick 44 out of range", or worse, a coincidentally-valid wrong plan).
3. **False greens.** The desynced stream can accidentally reproduce `won/win_turn` — three
   references (Anti-Lifegain s8_gi7, Auras s3_gi2/s12_gi11) read "ok" while replaying a
   scrambled line. Index replay under-reported AND over-reported.
4. **The mulligan "8->0 cards" false positive.** The old check compared `me.hand` of the engine's
   first frame (a mulligan frame keeps its hand at TOP level; `me.hand` is empty) against the
   ref's post-draw T1 hand — reporting a mulligan divergence that never happened.

## The intent-replay walk (`check_reference`)

Aligns on decision IDENTITY `(type, turn, source)`, never stream position:

- **Aligned frame** → re-anchor the recorded pick by CONTENT: exact `summary` match first, then
  `(land, sorted casts)`. Among EQUAL matches prefer the recorded index — plans can be visibly
  identical yet distinct (an MDFC land's two faces emit the same summary; only the index
  separates {G}-Branchloft from {W}-Boulderloft, and taking the first match silently flips the
  face and starves downstream colour pips: Auras s3_gi2's Daybreak Coronet).
- **Inserted frame** (the ref predates the decision point) → consume NO recorded pick; answer a
  `main_phase` frame with PASS (the ref's own decisions already express everything the human cast
  that turn — a plan answer would cast cards the recorded line needs later, e.g. Anti-Lifegain
  s26_gi25's Invigorate), and every other type with the frame's own `heuristic_default`/
  `ai_choice` (= the unattended engine, per decision-indexed-choice-protocol.md).
- **Recorded plan not found** → root-cause before reporting: hand DIFFERS at that frame →
  `shuffle-dead` (a mid-game reshuffle moved the draws; the accepted class per
  antilife-reference-shuffle-alignment.md — only re-playing restores it). Hand IDENTICAL →
  `ENUM-GAP` (the engine stopped offering a plan for the same state — the loud category), with a
  caveat when defaulted upstream answers could have diverged hidden state.
- NO casts-only/any-land fallback tier: measured on s8_gi7 it compounds substitutions into a
  false loss. A shuffle-dead reference is dead; the checker says so instead of approximating.

Categories: `ok` / `repaired` (reproduces after index repair or default answers — no action;
the user is never asked to re-save) / `play-drift` (replays to a DIFFERENT outcome — real behaviour
change) / `shuffle-dead` / `ENUM-GAP` / `mull-drift` (like-for-like hand comparison). Exit code:
contract failures always gate; `--strict` also gates play-drift + enum-gap (the engine-moved
categories). shuffle-dead and mull-drift are accepted classes and never gate.

## What today's sweep actually contained

- **The pull was innocent**: 1 reference affected (index shift), repaired by content matching.
- **burn (12+2), treasure_hunt, most others**: inserted-decision desync → all repair.
- **Auras s3_gi2 / s12_gi11 / Hinata2 s1_gi0**: MDFC face-duplicate mismatch (checker defect,
  fixed by recorded-index preference) — NOT an engine regression. Chased to ground: the
  "missing" Coronet plan was a face-flip starving {W}{W}; `--validate-line` verdicts and a
  3-commit bisect confirmed enumeration never changed.
- **Anti-Lifegain s8_gi7**: first read as shuffle-dead (T4 draw Overgrown Tomb -> Windswept
  Heath), actually the SAME duplicate-index class: its fetch-land plans emit duplicate summaries
  (one per fetch TARGET), and taking the first match cracked a different fetch — different
  reshuffle, different draws. Recorded-index preference restores the recorded fetch target and
  the whole line reproduces (won T5).
- **Genuinely shuffle-dead (2)**: Hinata2 s2_gi1 (post-Ponder T2 draw Mystic Monastery ->
  Island) and s12_gi11 (T5 draw Ponder -> Ornithopter). Both predate the stable-shuffle/
  numbering work (saved 07-02/07-08) — the known, user-accepted class. Re-playing by hand is
  the only restoration; keeping or pruning them is the user's call (the 07-22 antilife audit
  pruned its equivalents).

## Stability contract (how references stay valid from here)

1. **A new decision type MUST carry its unattended default in the frame** (`heuristic_default`
   or `ai_choice` = exactly what the engine does when nobody answers). The checker then answers
   predated frames with it and old references survive by construction. Prefer a keyed
   side-channel (decision-indexed-choice-protocol.md) for new HUMAN choices; either way the
   default-in-frame rule holds.
2. **Plan identity is content + index-for-duplicates.** If two plans are semantically different
   they should differ in `summary` or `land`/`casts`; where they legitimately cannot (MDFC
   faces), the recorded index is the tie-break — do not reorder duplicate groups gratuitously.
3. **Run `bash test/viewer_checks.sh` after touching the emitter, the enumerator, or
   tools/play/** — `repaired` is fine (no action), `play-drift`/`ENUM-GAP`/`BOARD-DIVERGED` are
   findings an AGENT root-causes and fixes -- in the engine or the checker, never by asking the
   user to re-save (USER 2026-10-06: "I shouldn't need to re-save a reference. It is up to you to
   fix it if the reference broke.").
4. **References are commit-only** (CLAUDE.md): the checker never writes them. To make repairs
   permanent, `scripts/ref_regenerate.py` (user-directed, 2026-07-30) re-writes a `repaired`
   reference as a fresh engine trace of the SAME game -- overwriting only when the candidate
   passes all three gates: identical seed/gi/outcome (mulligan compared by RESULTING forced
   hand, since --force-mulligan may substitute an equivalent copy number), identical semantic
   line (turn/land/cast-multiset per main phase), and a round-trip through the checker as plain
   `ok`. All 38 repaired refs were regenerated this way; the reference set now sweeps
   **138 ok / 0 repaired** and any future `repaired` can be flattened the same way.

## Artifacts

- `logs/viewer_checks/run_e97c85a.log` — the misleading post-pull index-replay sweep.
- `logs/viewer_checks/protocol_PREPULL_bd4b367.log` — pre-pull A/B (proved the pull innocent).
- `logs/viewer_checks/protocol_final_e97c85a.log` — final intent-replay sweep.
- `logs/viewer_checks/probe_*.log` — per-reference stuck-frame dumps used for root-causing.
- `scripts/ref_line_replay.py` — now imports the shared `plan_key`/`find_plan` from the check.
  *(2026-09-03: moved to `scripts/attic/ref_line_replay.py`, 85fe9044.)*

## 2026-12-15: Buyback s1_gi0 / s2_gi1 after the buyback-badge / auto-convoke viewer change (aaf229673)

Both references were hand-played on the viewer before aaf229673 and replayed on the engine before it
(s1: ok, win T6). After it, the sweep read s1 as **play-drift** (no win vs T6; "8 decision(s) the ref
predates answered by engine default ... 48/74 recorded decisions unused") and s2 as **shuffle-dead** at
T7 ("recorded plan 'land=Island; cast: Whispers of the Muse → buyback:mana' no longer enumerated (nplans
6->2); hand differs (ref-only ['Island'])"). Neither was an engine regression and neither was a lost
plan: aaf229673 changed two protocol shapes the recordings use, and the checker did not translate them.

**Cause 1 -- the buyback step token (s2's first divergence, and s1's from T5 decision 32 on).** Until
aaf229673 a mana buyback was a MODE of the plan: the viewer's queued step said `cast=Whispers of the
Muse`, the committed plan carried `tutor_target: "buyback:mana"`, and the recording's `cast_order` (the
`--cast-order` pin the checker rebuilds) says only that. aaf229673 moved buyback onto the line (the
kicker shape, `cast=<card>+buyback`), and `HumanStepMatches` now treats a bought-back and a plain cast of
a buyback card as different steps -- so the legacy pin's step "matches nothing in the committed plan --
it was NOT applied" and the bought-back cast silently drops out of the turn. s2: T6 decision 26 commits
"Birds of Paradise, Whispers of the Muse → buyback:mana" with pin `**|cast=Birds of Paradise|cast=Whispers
of the Muse`; only Birds was cast, Whispers never drew Capsize, every later draw came one card late, and at
T7 decision 32 the Island the second Whispers drew was not there. The "nplans 6->2" is downstream of that
missed draw, not an enumeration loss.

**Cause 2 -- the deleted per-creature convoke picker (s1's first divergence).** Pre-aaf229673 each convoked
Sprout Swarm raised a dig frame "Sprout Swarm (convoke green #1)" naming the Saproling to tap; aaf229673
deleted it (the cast taps free bodies first by itself). s1 T5 decision 28 casts the 1-body arm, the engine
taps Saproling #1000 and returns straight to the next main-phase frame, but the walk still held the recorded
dig frame (decision 29) at `ri`. The deletion branch only skipped DECLINED frames, so the next main-phase
frame was answered as an inserted PASS, the turn ended with 22 recorded Sprout casts stranded, and the game
never won. Also from that commit, the convoke arm's summary changed ("(convoke: choose exact creature at
cast)" became the named bodies), so the recorded plan fell to the (land, casts) tier, where the 0- and
1-body arms are indistinguishable.

**Fix (checker only, `test/viewer_protocol_check.py`; no engine change):**
1. `legacy_buyback_cast_order` (applied in `side_channel_args`): the k-th `cast=<card>` token of a recorded
   pin gains `+buyback` iff the k-th action of that card in the recorded plan was bought back (the old
   matcher claimed a card's actions in plan order). A pin that already says `+buyback` (every recording
   since aaf229673) or whose plan bought nothing back is untouched, so it only rewrites a pin the engine
   would refuse.
2. `find_plan` CONVOKE COUNT tier: among equal hits, keep the arm whose per-action `convoke` {pip, other}
   equals the recorded one (absent = 0). Inert unless the hits differ in convoke count.
3. The deletion branch skips a recorded "<card> (convoke green|generic #N)" dig frame, but VERIFIES it:
   the body it named (examined[chosen].number) must be tapped on the next aligned board, and that board
   must equal the recorded one by (name, permanent number, tapped) -- Saprolings share a name, so the
   usual `board_key` could not see a different body. A mismatch reports `board-diverged`.

(1) and (3) are load-bearing, measured: without (1), s1 goes board-diverged at T5 (the pinned frames drop
their cast) and s2 stays shuffle-dead; without (3), s1 is play-drift as before and s2 reads a FALSE
`repaired` (its no-win outcome reproduced with 33/72 recorded picks stranded -- the false-green class).
(2) changes neither reference today (where both arms are offered, the recorded index still lands on the
recorded count); it is kept so the old convoke summaries resolve by content rather than by index luck.
With all three both references replay
`repaired` to their recorded outcome (s1 won T6; s2 no win by T8), and every main-phase frame of both
(42 and 48) matches the recording exactly in board (name, number, tapped), hand and life totals. Unit
cases: `test/viewer_protocol_check_unit.py` sections 7-8.

Full sweep on the rebuilt Release binary of HEAD src (unchanged from aaf229673), `viewer_protocol_check.py
--strict --threads 6`: **458 ok, 647 repaired, 1 beaten, 0 play-drift, 0 shuffle-dead, 0 board-diverged,
0 enum-gap, 0 mull-drift, 0 contract-fail (1106 refs), rc 0**. The other convoke decks' references
(Melira_Pod, Vampires: 20) read byte-identical verdicts under the old and new checker. The validate-line
check (`node test/viewer_validate_check.js Buyback`) reads 106 accept, 7 choose, 0 REGRESSION over the
four Buyback references.
