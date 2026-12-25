# Duel viewer protocol: the human side of a duel (stage 1c) and the viewer's duel mode (stage 1d)

Status: BUILT on `wip/duel-viewer-ui` (stage 1c + 1d of `docs/design/duel-references.md`, section 8). This is the
contract between the engine's human duel side and the play viewer (`tools/play/server.js` + `index.html`). It extends
the goldfish `--claude-play` protocol; it does not replace it. The two-process wire protocol (stage 1a/1b,
`docs/design/duel-protocol-v1.md` on `wip/duel-viewer-proc`) is a separate layer underneath: the human side is the
DRIVER's half (side A), and each of its opponent's-turn frames is the human answer to one of that protocol's section 5
decision callbacks (mapping in section 3 below).

## 1. Invocation

```
mtg <EE deck> --claude-play --duel-opponent <opponent deck file> [--duel-opp-seed N] --seed <ee_seed>
    --game-index <gi> [--max-turns 15] [--depth D --budget-ms B] [--choices i,j,...] [--interactive] [--log-dir DIR]
```

* Side A = the `<EE deck>` (played by the human), side B = `--duel-opponent` (the engine).
* `--seed` is EE's shuffle seed, `--duel-opp-seed` the opponent's (default `seed + 1`). `--game-index` is the duel's.
  Play/draw follows EE's seed (`GoldFishRunner::SetupGame`) and the opponent takes the other (`parity_forced` in the
  result says when the two seeds' parities forced it).
* `--max-turns` defaults to **15** for a duel (rounds; unresolved after that = neither side won).
* The opponent plays at its SHIPPED duel settings: its play profile (`ResolvePlaySettings`), its keep table and
  sidecars (loaded as the batch duel block loads side B), its duel provider, and every duel default of the manifest's
  `"duel"` block (blocks searched, channel full, race on, land_life searched, gifts searched, fetch ruled, vexing
  defender, respond on, develop on with 3 turns + alt, fov ties race). Its mulligan runs on the shared-mulligan helper
  thread, as the batch route does. Human play is per-THREAD in a duel (`HumanPlayThreadOff`, GameLogger.h): only EE's
  side thread plays human, so the opponent plays byte-for-byte as in an engine-vs-engine duel.
* EE's own `develop` forecast is off (it only feeds EE's own search, which the human replaces).
* `--interactive` keeps one persistent child per game, exactly as in goldfish (the stateless route re-runs every
  opponent search on every step and is for recovery only).

## 2. Frames

Every goldfish decision type keeps its shape (mulligan, bottom, main_phase, target, ...): they are EE's own decisions
on EE's own turn. Every frame (goldfish types included) gains one key from the board context:

```
"duel": { "opponent_deck": "Giants", "opponent_turn": false,
          "opp": { "life": 20, "poison": 0, "hand_size": 6, "library_size": 47, "mulligans": 0,
                   "battlefield": [ ...the goldfish "battlefield" element shape... ],
                   "graveyard": ["Lightning Bolt"], "exile": [] },
          "log": [ { "round": 1, "half": "opp", "text": "Mountain entered the battlefield" }, ... ] }
```

* `opp` is the opponent's PUBLIC state (duel-references.md question 3's default: everything public in real MTG). Its
  battlefield is its real state's (during its turn: live, as of this decision); hand and library are sizes only.
  **It is current at every decision, and it is the opponent block the viewer reads** (duel sweep 8, 2026-12-23): on
  your own turn it is the opponent's real state brought up to date from yours (the life it lost, creatures that died,
  counters spent), since its real state catches up only when the half ends. `me` is likewise current on the
  opponent's turn (your life after a Bolt, your creatures that died or were tapped, a token it gave you), and
  `opponent` (below) is rebuilt from the opponent's real state. Mechanism: `src/duel/DuelView.h`. The one field not
  brought forward is your hand after an instant cast in a window on the opponent's turn (it leaves at the turn's end).
* `opponent_turn` = this decision is made during the opponent's turn (its board is the live one).
* `log` is the CUMULATIVE public turn log (round, `half` = "ee" | "opp", text). It is a diff of the opponent's public
  zones (entered / left the battlefield, put into the graveyard, exiled, life and poison changes, "mulliganed to N"),
  so it can never leak a hidden card. Since duel sweep 9 it also carries, on the opponent's halves, the spells it cast
  ("cast <name>"), its attacks ("attacks with ..."), and what happened to your side ("your <name> left the
  battlefield", "your life a -> b", "<token> entered the battlefield under your control"); `duel_result.opponent_log`
  holds the same lines per half (before, a half with a response window kept only the part after it). The engine's
  own responses in a window reach your `events` as `duel_response` ("Opponent responds: ... -- <spell> is
  countered"). A `duel_priority` frame (formerly `duel_window`) names the spell or trigger it responds to (`spell`, `spell_num`).
* Before both sides are set up (EE's own mulligan frames) the key is `{ "opponent_deck": ..., "pregame": true, "log": [] }`.
* The goldfish `"opponent"` key keeps its meaning: the opponent as EE's state sees it (its projections: life, the
  permanents EE's engine sees).

### 2.1 The new decision types (the opponent's turn and the duel's own windows)

All of them share one shape. Reply = ONE integer, the option index; **index 0 is always the do-nothing option**
(pass / no block / hold / don't cast), except `duel_fov_pitch` (a committed cast has no pass).

```
{ "decision_index": 12, "type": "duel_block", "turn": 3, "prompt": "Block with Sythis 3/3?",
  "options": [ { "index": 0, "label": "No block", "cards": [] },
               { "index": 1, "label": "Block Stone Giant 3/4", "cards": [57] } ],
  <type-specific keys>, "heuristic_default": 0, "me": {...}, "opponent": {...}, "duel": {...},
  "note": "... Reply with an option index (0 = No block)." }
```

`cards` lists the card numbers an option involves (the viewer highlights them; an opponent number is its own card
number, as in `duel.opp.battlefield`; an EE number is EE's own).

| type | when | options | extra keys |
|---|---|---|---|
| `duel_block` | the opponent's declare-blockers step, ONE frame per EE potential blocker that can legally block something | 0 no block, then each attacker this blocker may block (its label ends "(attacking the player)" or "(attacking <walker> (loyalty N))") | `blocker` (EE number), `attackers` [{num,label,menace,attacking,attacking_walker}] (`attacking_walker` 0 = the player) |
| `duel_wave` | after the opponent's attackers (and their triggers), EE has live Parallax Wave fade counters; repeated until "done" or counters/targets run out; BEFORE the block frames | 0 don't use / done, then each attacker the Wave can target | `counters_left` |
| `duel_fov` | Force of Vigor is castable (EE's hand, mana or a green card to pitch): in response to a cycling (`window` "a cycle"), at the opponent's declare-attackers step ("declare attackers", before the Wave), at its end step ("the end step") | 0 don't cast, then each legal target | `window`, `pitched` |
| `duel_fov_second` | after a first FoV target | 0 only the first, then each other target | `window`, `pitched` |
| `duel_fov_pitch` | the FoV was cast by pitching and EE holds more than one green card | each green card (no pass) | |
| `duel_devil` | the opponent's Vexing Devil entered | 0 let it stay (no damage), 1 take the damage (it is sacrificed) | `amount`, `life` |
| `duel_fetch_crack` | the end of the opponent's turn, EE holds an uncracked fetchland | 0 hold, then each fetch target | `fetch` (number) |
| `duel_sweep` | an end step with EE's Parallax Wave + Opalescence out and a sweep that would change something: `own_end` true (EE's end step) or false (the opponent's) | 0 hold, 1 sweep | `own_end` |
| `duel_priority` | W3-R9 (replaces `duel_window` and the exchange's `duel_answer`): the human holds priority at a node of the response exchange (a WP10 window's root as the responder, or any later node: a re-response, an act after a resolution, a second act stacked on its own) and has at least one legal action | 0 pass, then each act of the human's unpruned menu, labelled with its target object | `window`, `level`, `stack` (top first: `ord`, `mine`, `name`, `num`, `target`), `spell`, `spell_num` |
| `duel_tax_pay` | W3-R9: a tax counter resolves against the human's object and the human can pay (asked after the human's Pass) | 0 do not pay, 1 pay {N} | as `duel_priority` + `choice` |
| `duel_follow_up` | W3-R9: an object of the human's resolved and offers a follow-up (a Chain Lightning copy-back; Gearhulk / Snapcaster with R7) | 0 decline, then each follow-up | as `duel_priority` |
| `duel_res_choice` | W3-R9: any other resolution choice of the human's without its own prompt type | candidate 0 = the default, then the rest | as `duel_priority` + `choice` |
| `duel_owner_choice` | a choice the human's own window action makes while it resolves (Brainstorm's put-back, Long-Term Plans' / Worldly Tutor's card, a Curator scry, Unpredictable Cyclone's free cast): ONE frame per choice, every legal candidate (WP-S2) | each candidate (no pass: option 0 is the engine's default) | |
| `duel_annihilator` | the opponent's annihilator trigger resolves and the human controls more permanents than it must sacrifice: one frame per sacrifice (CR 702.86a, the defending player chooses) | each permanent the human still controls (no pass) | `annihilator`, `left` |
| `duel_attack` | the human's OWN declare-attackers step (sweep 2: the engine used to attack for the human): ONE frame per creature that can attack, in battlefield order (CR 508.1a/b) | 0 don't attack, 1 attack the opponent, then each planeswalker the opponent controls; `default_index` is the engine's own declaration | `attacker`, `engine_attacks`, `walkers` [{num,loyalty}] |

A menace attacker left with a single blocker (or a "can't be blocked by more than one" attacker with several) is
corrected to a legal declaration after the last block frame; the correction is said on stderr.

An out-of-range pick exits 2 with a message on stderr (never silently mapped to another option).

### 2.2 Mapping to the wire protocol (duel-protocol-v1.md section 5)

| frame(s) | wire decision callback |
|---|---|
| `duel_block` | `blocks` |
| `duel_wave` (+ the `duel_block` frames that follow) | `combat_response` |
| `duel_fov` at "declare attackers" | `combat_response` |
| `duel_fov` at "a cycle" | `cycle_response` |
| `duel_fov` at "the end step" | `end_step_response` |
| `duel_priority`, `duel_tax_pay`, `duel_follow_up`, `duel_res_choice` | inside `window` (a human responder: in its own process; a human active side: nested `human_ask` from the responder's process, no `active` state) |
| `duel_devil` | `devil` |
| `duel_fetch_crack`, `duel_sweep`, `duel_attack` | none: EE's own state, decided in the driver |

## 3. Result and trace

The `<<<CLAUDE_RESULT>>>` frame keeps the goldfish keys (`me`, `opponent`, `duel` from EE's final state, `won`,
`win_turn` = the round EE won in or -1, `decisions_made`, `mulligan`) and adds `duel_result`:

```
"duel_result": { "kind": "duel", "format_version": 1, "opponent_deck": "Giants",
  "opponent_list_path": "decks/Giants/Giants.txt", "ee_list_path": "decks/Enchanted Evening/Enchanted Evening.cod",
  "seeds": { "ee_seed": 5, "opp_seed": 6, "game_index": 0, "ee_on_play": true, "parity_forced": false },
  "config": { "max_turns": 15, "ee_depth": 0, "ee_budget_ms": 10, "opp_depth": 5, "opp_budget_ms": 20, ... },
  "outcome": { "winner": "ee" | "opp" | "draw" | "none", "round": 7, "ee_life": 4, "opp_life": -2,
               "abandoned": false, "ee_digest": "...", "opp_digest": "..." },
  "opponent_mulligans": 0,
  "opponent_log": [ { "round": 1, "half": "ee", "public_events": [...], "opp_digest": "...", "ee_digest": "..." }, ... ] }
```

`opponent_log` has one entry per half-turn; `opp_digest` / `ee_digest` fingerprint each side's FULL state after it
(hidden zones included; never shown). The save audit (section 4) compares them.

With `--log-dir DIR` the engine writes `DIR/duel_s<ee_seed>-<opp_seed>_gi<gi>.json`: the goldfish trace keys (`seed`,
`game_index`, `won`, `win_turn`, `mulligan`, the replay-compatibility stamps, `decisions` [{chosen, intent?, decision}])
plus `"duel": <duel_result>`. A duel decision's trace entry also carries `intent: {type, label}` (the option it picked,
by content: duel-references.md section 2's "recorded by INTENT").

## 4. The viewer's duel mode (stage 1d)

* **Inert unless chosen.** Goldfish play, its routes and its tests are unchanged; a game is a duel only when the client
  sends an `opponent` (the opponent deck name) with its step.
* **Opponents offered:** the gauntlet: Burn, Giants, Anti-Lifegain, Creature Giving, Critter Lifegain, Dragons,
  Landfall Elementals, Merfolk, Mill, Modern RW Burn, 1 Drop Burn, Prevent Damage, Spirits, Stompy Surprise,
  Unpredictable Cyclone (NOT Breaching Dragonstorm: the USER removed it from 1v1). EE is the human side.
* **Undo** (duel-references.md 5.3, question 2's default): free within EE's own half-turn until anything of the
  opponent is revealed. Concretely: the client may rewind to decision index `k` only if no frame after `k` up to now has
  `duel.opponent_turn` true, is a `duel_*` type, or shows a `duel.log` longer than frame `k`'s. Every undo is logged
  (`session.undo_events`).
* **Seed pairs** already saved by the user (any `references/duel/<EE>/vs-<Opp>/duel_s<ee>-<opp>_gi*.json`) are
  offered only with `seed_seen_before: true` on the save.
* **Save:** `references/duel/<EE slug>/vs-<Opp slug>/duel_s<ee_seed>-<opp_seed>_gi<gi>.json` (slug = the folder name
  with every non-alphanumeric run replaced by `_`). The file is the engine trace plus provenance (`kind`, `ee`,
  `opponent`, `engine`, `session`) per duel-references.md section 2. Every reference-safety rule applies unchanged
  (backup copy, autosave branch, the red banner).
* **Save audit:** `/api/save` re-runs the full choice stream in a FRESH stateless process on the pinned binary and
  compares the per-decision fingerprints AND every `opponent_log` digest with the live game's; a mismatch refuses the
  save (kept under `logs/play/diverged/`).
