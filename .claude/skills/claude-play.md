# Claude-Play Runner Skill

Authoritative guide for the **claude-play oracle** — an opt-in mode where a Claude
agent (not the encoded AI) drives a deck's main-phase decisions in the simulator.
Its purpose is **verification**: surface engine bugs (illegal/impossible plans,
missing legal plays, wrong state transitions) and AI-misplay candidates (games Claude
wins earlier than the search), feeding the analyze-deck convergence loop. Read this
before running the claude-player, building a player agent, or running a play sweep.

It assumes rules correctness per `.claude/skills/mtg-rules.md` and builds on the
engine in `.claude/skills/mtg-ai.md`. It is a verification companion to
`.claude/skills/analyze-deck.md` (Stage 5).

---

## RULE 0 — read cards.json before reasoning about any card

**Claude's recall of Magic cards is unreliable. Do NOT play or judge a card from
memory.** Before deciding (and before flagging anything as a bug), read the card's
real definition from the simulator's card database:

```
src/cards/data/cards.json
```

Confirm each relevant card's **mana cost**, **power/toughness**, **types**, **oracle
text**, and **parameters** (e.g. `on_cast_trigger_*`, `cascade_max_mv`, `retrace`,
`discard_land_damage`, `upkeep_adds_charge`).

**Scope the read to the deck you are playing — do NOT load the whole database.** The
decklist (`<deck>.txt`) bounds the relevant cards to a small set; read just those
entries once, up front, and keep them as your reference for the game:

```bash
# Print the cards.json defs for exactly the cards in this deck (counts stripped):
python3 - "<deck>.txt" <<'PY'
import json,sys,re
names=set()
for ln in open(sys.argv[1]):
    ln=ln.strip()
    if not ln or ln.lower() in ('sideboard','mainboard'): continue
    names.add(re.sub(r'^\s*\d+x?\s+','',ln).strip())
d=json.load(open('src/cards/data/cards.json'))
cards=d if isinstance(d,list) else list(d.get('cards',d.values()))
for c in cards:
    if c.get('name') in names:
        print(c['name'],'|',c.get('mana_cost'),'| P/T',c.get('power'),'/',c.get('toughness'),
              '|',c.get('oracle_text','').replace(chr(10),' '),'| params',c.get('parameters',{}))
PY
```

(For a one-off check of a single card, grep cards.json for that name instead.) This is
not optional. The two false positives from the first sweep were both card-data
errors: the player flagged a "missing two-sliver play" without knowing Muscle Sliver
({1}{G}) and Leeching Sliver ({1}{B}) are **2 mana**, not 1; and flagged a "Vial
deploying the wrong mana value" without knowing the deck's Vial is capped at 2 counters.
Reading cards.json would have prevented both.

**cards.json vs Scryfall — Scryfall is a TIEBREAKER, not a routine step.** cards.json
is what the simulator plays from, so it is the source of truth for judging ENGINE
behavior (does the engine do what its own card data says?). Reading cards.json is your
default and covers the common case. Whether cards.json faithfully reproduces the real
card is a *separate* question (the analyzer's job — see analyze-deck).

Consult Scryfall ONLY for a DATA-fidelity question — one of:
  (a) the engine faithfully matches cards.json, yet the result still looks wrong, or
  (b) a card's modeled cost / P/T / oracle text / params looks suspect.
Then check cards.json against reality (do NOT trust your own card memory — that
unreliability is the whole reason for Rule 0):

```bash
curl -s "https://api.scryfall.com/cards/named?exact=<URL-encoded card name>" \
 | python3 -c "import json,sys;c=json.load(sys.stdin);print(c['name'],'|',c.get('mana_cost'),'|',c.get('power'),'/',c.get('toughness'),'|',c.get('oracle_text'))"
```

(api.scryfall.com is reachable through the egress firewall.) Decision: engine ≠
cards.json ⇒ **engine bug** (fix the engine; no Scryfall needed); engine == cards.json
but ≠ Scryfall ⇒ **data bug** (fix cards.json via the analyze-deck loop); cards.json ==
Scryfall ⇒ **no bug** (your intuition was wrong).

Keep Scryfall use rare. analyze-deck ALREADY Scryfall-checks the high-risk data at
implementation time: Stage 2a fetches oracle text, and Stage 2d-bis (`audit_card_costs.py`)
audits every `mana_cost`/`cmc` and `cascade_max_mv` against Scryfall. So mana costs and
cascade are already covered — the runner's Scryfall backstop is for fields that audit
does NOT check (power/toughness, `on_cast_trigger_max_mv`/damage and other behavioral
params, oracle-derived flags), or a card that predates the audit. How much the runner
needs it scales inversely with analyzer quality; it is a backstop, removable if it never
usefully flags anything.

---

## The mode (opt-in, inert by default)

`--claude-play` is gated behind `AIEngine::SetExternalChooser`; with no chooser set the
normal autonomous engine is unchanged. It drives only the **main phases**; combat and
cleanup discards stay on the engine heuristics. Build Release first: `./build.sh`.

### Stateless-replay protocol

A game is fully determined by `(deck, seed, choices)`. Each invocation replays the
deterministic game applying the prior `--choices`, then prints the next decision and exits:

```bash
./build/Release/mtg <deck>.txt --profile <deck>.profile.json \
  --claude-play --seed <S> --max-turns 8 --reveal 6 --choices "<CSV>"
```

> **`--game-index` DOES NOT VARY THE GAME under `--claude-play` — do not sweep over it.**
> `RunClaudePlay` calls `SetupGame(deck, seed)`, so your library order and every draw come from
> the **seed alone**; `game_index` is passed only to `PopulateOpponentSpawns`, which populates the
> passive opponent's board (and those bodies never attack or block). The single-deck benchmark path
> (`--games 1`) ignores it for the same reason. Verified empirically: two game-indices at one seed
> deal byte-identical opening hands and report the same win turn. `--game-index` earns its keep in
> the **batch/reference** world, where it selects which game of a multi-game run you are addressing
> — a distinction worth keeping straight, because the viewer's saved references are named
> `claude_s<seed>_gi<index>`, which makes `gi` look load-bearing here when it is not.
> *(This warning exists because an earlier version of this section put `--game-index <GI>` in the
> example above. A 15-agent sweep was fanned over 15 game-indices and unknowingly played the same
> game 15 times; the agents only salvaged it by independently noticing and probing on their own.)*

> **REFERENCE GAMES ARE IRREPLACEABLE USER WORK (CLAUDE.md, first Repository Convention):** start the
> play viewer ONLY from the primary checkout (it refuses temp dirs and linked worktrees), commit + push
> any new `references/` file at once, and run `python3 scripts/check_references_safe.py` before
> removing any worktree (`scripts/safe_worktree_remove.sh`) and at session close.

- Start with **no** `--choices` (or empty). The command prints ONE decision between
  `<<<CLAUDE_DECISION>>>` and `<<<END_DECISION>>>` and exits **70** ("more input
  needed"). The JSON has: turn, phase, your life/battlefield/hand/graveyard
  (`retrace_gy` lists EVERY graveyard-castable spell, retrace or flashback; `flashback_gy` is the
  flashback subset -- a Lingering Souls under `retrace_gy` is expected, not a bug), `library_size`, `upcoming_draws` (next up-to-N draws if `--reveal N`), opponent
  life/battlefield, and an indexed `plans` array of enumerated PROPOSALS. The
  `plan_contract` is `enumerated_proposals`: these preserve the search's optimistic
  menu and are not certified complete legal lines. A plan's `declared_order_payability`
  is `known_drops` when `drops` lists casts that its order cannot execute, otherwise
  `not_verified` (which makes NO payability claim). Do not assume an absent `drops`
  means affordable; single-cast ritual proposals can be unpayable too. Check costs
  against the actual board; use `--validate-line` for an exact queued line. Direct
  `--choices` selects a proposal and may execute only its playable subset.
  **A line's `cast=` / `act=` keys are a SET, not an order** (CheckLine matches the plan holding
  the same actions); the order is declared only by `seq=<verb>=<name>|<verb>=<name>|...` (the
  viewer's whole-sequence pin), which the validation previews in that order. An `accept` on a
  line without `seq=` says nothing about order: the plan index you commit runs the plan's own
  `actions` order (check it). To force an order the menu does not offer in one plan (e.g. a
  Krosan Verge activation before Last Stand), commit the first step's plan, then the rest in the
  next `main_ordinal` frame (Last Stand sweep 2026-12-26, seed 52007).
  A big menu may carry `orders_folded`: each cast set is then listed in one cast order. Another order
  is picked with the same index plus `--cast-order "<main_ordinal>:Card A|Card B"` (kept on every
  later call).
- Choose exactly ONE plan index, **append** it to the CSV, re-invoke with the FULL
  accumulated CSV (e.g. ``→`"2"`→`"2,0"`→`"2,0,1"`…). Never drop earlier choices.
- **The plan index is each plan's `"index"` FIELD, never its position in the `plans`
  array.** The array is a capped, collapsed subset of the engine's plans (`plans_total` /
  `plans_hidden` say so), each listed under its real engine index, so it has GAPS. Never
  `enumerate()` it. Morph seed 8 T5 (2026-11-13): the line Might + Berserk x2 sat at array
  position 55 with `"index": 88`; replying 55 committed engine plan 55, a Temur Battle Rage
  line, and the resulting `step_dropped` warnings were misread as a plan-dedup fold.
- `-1` passes (cast nothing). When you see `<<<CLAUDE_RESULT>>> { "win_turn": N … }`
  `<<<END_RESULT>>>` (exit 0) the game is over.
- **Each decision has a `type`.** `"main_phase"` (the default — reply a plan index as
  above). `"vial_charge"` — an Aether Vial upkeep charge decision: reply **1** to add a
  charge counter this upkeep or **0** to hold (the Vial deploys a creature whose mana
  value EQUALS its counters; the JSON gives `current_counters` and the AI's
  `heuristic_default`). `"mulligan"` — a London keep/mulligan decision (one per attempt,
  emitted FIRST, before any turn): reply **1** to keep this `hand` or **0** to mulligan
  again; `ai_choice` is what the engine's KeepHand would do. `"bottom"` — after a keep,
  put one card on the bottom (fires `mulligan_count` times): reply the 0-based `hand`
  INDEX to bottom; `ai_choice.index` is the engine's pick and each hand card carries a
  `win_optimal` flag (depth > 0). **CAVEAT (2026-09-03 sweep finding): `ai_choice` at the
  `bottom` step is a per-step HINT, not a replay of the benchmark.** For a deck with no
  keep table (`ai_set: []`) it comes from a heuristic/lower depth and can differ from
  what the depth-5 autonomous game bottoms — three sweep agents observed it picking a
  bottom that costs the benchmark's win turn (and `win_optimal: true` on every card at
  such a step is not trustworthy). To reproduce the autonomous opening exactly, read the
  benchmark run's per-game log `mulliganSequence` (`--log-dir`) and bottom those exact
  cards; otherwise reason about the bottom yourself. Trigger-resolution decisions also
  exist: `"free_cast"` — a cascade / Breaching Dragonstorm / Creative Technique / Maelstrom
  Archangel "you may cast it without paying its mana cost": reply the candidate index to
  cast free or **-1** to decline (decline disposition differs per mechanic: cascade
  bottoms, BD banks to hand, CT leaves it exiled). `"demonstrate"` — copy yes/no: reply
  **1** to copy, **0** not to. `"target"` — an option-list pick at resolution (e.g.
  Sakashima's Protege's copy-an-entrant choice; `min_targets: 0` means an empty pick
  declines). **In an option-list `target` frame reply `options[].index`, NOT `legal_targets[].index`**:
  the latter is the game-object index (player seat / battlefield slot), not a reply (the
  `random_damage` frame is the one exception; its `note` says so). `"attach_host"` — pick which permanent an entering object attaches or pairs
  to: reply the `options` index, or **-1** to decline. Covers Equipment/Aura hosts **and
  soulbond pairing** (Silverblade Paladin). Each self-documents via its `note` field. All
  decision types share the one `--choices` stream in the order they occur (mulligan/bottom
  first, then per turn a vial_charge before its main_phase). Not emitted under
  `--force-mulligan` (that reconstructs a fixed hand on the engine).
  `"x_value"` — the X of a "target player draws X" spell (Stroke of Genius): human play
  offers ONE plan per target player and asks X at the cast; reply the X itself
  (`0..max_x`; `lethal_x` decks the opponent), or -1 for `heuristic_default`.
  `"upkeep_priority"` — a priority window (upkeep, main-phase response, cleanup, declare attackers;
  `priority_window` says which): reply the `options[].index`. Its spell and activation entries are
  only those the real cast/payment path can announce from this exact board (2026-12-27 sweep fix);
  an unpayable instant is NOT listed, so an absent Bolt with no red source is correct. A pool shown
  as `floating_mana {"R":1}` with `floating_reassignable {"U":1}` can still pay a {U}: an earlier
  generic pip this turn took a {U} unit and moves onto the {R} (the same units, another legal
  assignment) -- not a payment bug.
  **Combat pumps (firebreathing, team pumps such as Ezuri's {2}{G}{G}{G} Elves +3/+3) are a
  `"firebreathe"` decision ONLY with `--firebreathe-prompt`** (the viewer always passes it); its
  answer rides the turn-keyed side channel `--firebreathe "<turn>:<count>,..."`, NOT `--choices`.
  Without the flag the pump resolves greedily — that is not a missing decision, so do not flag it
  (three 2026-10-18 sweep agents did).
  **Fetchlands (zero-mana, pay-1-life: Arid Mesa, Wooded Foothills, ...) — targets + HOLD (USER
  2026-11-14).** Playing one from hand is one `main_phase` plan PER legal target (`fetch_target` names
  the land; the fetch resolves at the drop, 1 life) **plus one hold plan** whose `fetch_target` is
  `"(hold: crack later)"`: the fetchland enters uncracked and its activation shows up in later plans
  (`landsearch=<fetch>` / `act=<fetch>`, followed by a `tutor_etb` pick when it resolves). Holding is
  always offered, at every life total, even with a single legal target. With `--validate-line`, a bare
  `land=Arid Mesa` returns a `choose` over the targets and the hold; `act=Arid Mesa;cast=Lava Spike` on a
  held Mesa is ONE line (crack, then cast off the fetched land).

  > **`-1` IS NOT A UNIVERSAL "PASS" — check the `type` before you reply.** On a
  > `main_phase` decision `-1` means "cast nothing", which is a normal way to advance. On
  > `attach_host`, `free_cast` and `target` the same `-1` **declines the choice**, and the
  > effect is silently lost. This has already produced a false bug report: a 2026-09-26
  > sweep agent appended a routine `-1` to move a turn along, thereby declining a soulbond
  > pairing, and read the resulting single-strike damage as "soulbond's double strike is
  > missing". It dissolved the moment they inspected the decision they had answered. If a
  > mechanism looks absent, **replay the CSV printing each decision's `type`** and confirm
  > you did not decline it — before writing it up.
- `--reveal N` exposes the top N upcoming draws (partial clairvoyance). The search is
  fully clairvoyant; reveal gives the player a fair-ish, limited foresight.

Reproduce any game (e.g. to inspect a flag) by replaying its exact CSV.

### Handing a reference's board to the search (`--choices-then-auto`)

`--choices-then-auto` turns the replay into a bisect tool: the harness applies the `--choices`
stream and, when it runs out at a main-phase frame, the SHIPPED autonomous search plays the rest
of the game from that exact board (human play suppressed for good, every play chooser nulled,
play settings resolved the way `mtg <deck>` resolves them -- so the default is the bench's
depth/budget). The win turn it prints is "what the search does from here". Walking a human's
go-off turn one frame at a time finds the single decision the search cannot make, on the REAL
board (sick flags, the used land drop, the opponent's library as recorded) rather than a
hand-typed fixture. The wrapper:

```
python3 scripts/ref_handoff.py references/<Deck>/claude_s6_gi5.json --turn 4 [--frame 2] \
        [--phase pre_main|post_main|any] [--budget-ms 100] [--env MTG_X=1 ...] [--log-dir logs/x]
```

prints the board at the frame, the `[play]`/`[then-auto]` lines and the search's win turn;
`--log-dir` also writes the goldfish action log (`then_auto_s<seed>_gi<gi>_game.json`) for the
viewer. A hand-off at turn 1 frame 0 reproduces `scripts/ref_bench.py`'s cell for that reference
-- the fidelity check to run first. To freeze a frame as a `--scenario` fixture use the
`resume_at` + `floating_mana` keys (docs/design/scenario-harness.md).

---

## Playing well

The oracle is only trustworthy if Claude plays competently — an underplaying Claude
produces **false negatives** (the search looks optimal when Claude is just worse).
Read cards.json (Rule 0), then play to the deck's actual game plan. General principles:

- **Develop every turn**: play a land if offered; deploy threats. In goldfish the
  opponent is passive and cannot punish your life, so cards with self-damage downside
  (e.g. Eidolon of the Great Revel's own trigger) are nearly free — play the body.
- **Race**: maximize damage per turn toward the fastest kill; sequence noncreature
  spells before combat to capture prowess; use `upcoming_draws` to plan lethal.
- **Combo decks** (e.g. Treasure Hunt + Land's Edge): set up the engine before firing —
  understand each piece from cards.json before committing a line.
- A creature-target spell being **absent** when the opponent has no creature is correct,
  not a bug.

---

## Flagging bugs (the primary value)

While playing, act as a correctness sweep. A flag must be **verified against cards.json
+ the rules skill BEFORE reporting** (see Rule 0). Legitimate flags:

- a plan that is **illegal/impossible** for your actual mana + hand (check costs!),
- an obviously-legal play **missing** from the plan list (confirm it is truly legal —
  right mana, colors, additional costs),
- a state delta that is **wrong**: compute the expected life/board change from your
  chosen plan (using real card text) and compare to the next decision's state.

Merely-suboptimal plans are NOT flags. When the protocol does not expose enough state
to confirm (it currently omits some hidden permanent state, e.g. Aether Vial charge
counters), report the flag as **uncertain** rather than confirmed, and note what state
was missing.

Bugs found this way are real: the prototype caught an Eidolon on-cast self-trigger in
the rollout and a Throes-of-Chaos retrace cast that silently no-ops — both
enumeration↔execution / rollout-vs-real divergences in `ApplyPlanDirect`.

---

## Running a sweep (~15-20 games)

The external-play protocol is model agnostic despite the `--claude-play` flag name. **The
sweep's agents are the SAME TYPE as the parent session (USER 2026-11-11):** a Claude session
fans out Claude agents, a Codex session fans out Codex agents. The user switches between the two
as either runs low on budget, so the parent's type is the one with budget; never hand the sweep to
the other type. Use distinct seeds, verify flags
against `cards.json` and the rules, and record the actual driver in the deck ledger as
`## Claude-play sweep` or `## Codex-play sweep`. The verification gate accepts either
heading; do not label a Codex-run game as Claude-play.

To sweep across games/decks, run one player per game and compare each to the search
benchmark for the SAME game:

```bash
# benchmark (the current search) for one game (bottoming is on iff depth>0 — no flag):
./build/Release/mtg <deck>.txt --profile <deck>.profile.json --games 1 \
  --seed <S> --game-index <GI> --depth 5 --budget-ms 200
# -> "avg (turns) : N" (single game => N is the win turn; "No wins recorded." => no win)
```

A player agent: reads cards.json for its deck, benchmarks the AI, plays via the
protocol, and returns `{ai_win, claude_win, choices, flags[], summary}`. Aggregate:
`claude_win < ai_win` ⇒ AI-misplay candidate (inspect the search); any `flags` ⇒
engine-bug candidate (verify, then fix via the analyze-deck convergence loop). Fan the
players out with the Workflow engine (one agent per game).

**SWEEP SIZE — keep it SMALL (~15-20 games, never near 100).** This claude-play sweep is
the single most expensive step in the whole analyze-deck chain (each game is a full agent
driving ~10-17 subprocess replays + reasoning), so a large fan-out burns session/token
limits and can hit the session cap mid-sweep. ~15-20 games is plenty: Stage 5d's value is
bug-finding, and a clean small sample already establishes that; win-turn deltas are a weak
signal not worth more games. Only expand if a flag surfaces and needs more repros.

**RUN THE SWEEP AGENTS ON SONNET.** Cost-control for the chain's most expensive step: pass
`model: 'sonnet'` to the Workflow `agent()` calls (the sweep only needs competent
protocol-following + card-data checking, not the top model). The orchestration/verification
stays on the main model; only the per-game player agents drop to Sonnet.

This is the mechanism behind **analyze-deck Stage 5d**, the final validation sweep: pick a
base seed disjoint from the regression suite's seeds, fan ~15-20 game-indices out with the
Workflow engine (one Sonnet agent per game), and feed the aggregated flags back into that
skill's convergence loop. Legality/invariant flags are the gating signal; win-turn deltas
are weak. Any real issue found gets investigated and fixed, not averaged away.

**Expectation-setting:** against the strong, clairvoyant search a guided Claude is
competitive but rarely faster (early sweeps found 0 misplay candidates). The oracle's
proven worth is **bug-finding**, not beating the AI. Treat win-turn comparisons as a weak
signal and the invariant/legality flags as the strong one.

### Recording a sweep for the `claude_sweep` gate

`verify_deck.py` (the enforcement spine) has a `claude_sweep` gate that enforces this
step is done and clean. After a sweep, verify every flag against cards.json + the rules
skill, fix the real ones via the analyze-deck loop, then record the outcome in the
per-deck ledger `docs/design/analysis-<deck>.md` under a user-owned heading (OUTSIDE the
generated `verify_deck:begin/end` block), e.g.:

```
## Claude-play sweep
- commit: `<git sha the sweep ran at>`
- seeds: <base> games: <N>
- flags: 0 unresolved      # or N; list each unresolved one as a bullet below
```

The gate reads the `flags: N unresolved` line: **0 → PASS**, **≥1 → blocking FAIL**,
**absent → disclosed SKIP** (run the sweep). A recorded commit different from HEAD is
disclosed as a staleness note (re-run if play changed — the mechanical `play_invariants`
gate + the smoke digests track whether play changed live, so a doc-only commit needn't
trigger a re-sweep). The mechanical determinism/integrity/progress half is ALWAYS
enforced by `play_invariants` (`scripts/play_invariants.py`); this judgment half is what
the record covers.

---

## Known gaps / improvements

- No persistent game log yet — add `--log-dir` (write a per-game decision trace on
  completion) so flagged games are inspectable without re-deriving the CSV.
- Decision JSON should expose **card mana costs** and **Aether Vial charge counters**
  (and similar hidden state) to cut card-data false positives.
- Aether Vial upkeep counter is auto-charged to `vial_target_mv`; modelling it as a
  decision (the optional "may" counter) is a worthwhile engine enhancement.
