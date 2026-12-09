# Duel wire protocol, version 1

Status: SPEC, stage 1a/1b of `docs/design/duel-references.md` (section 3.2 and section 8). Branch
`wip/duel-viewer-proc`. This file is the contract between the two processes of a duel and the thing the viewer
agent (stage 1c/1d, branch `wip/duel-viewer-ui`) codes against. The protocol is APPEND-ONLY: a later version may add
message types and optional fields, it may never change the meaning of an existing one (design 3.2 item 1).

## 1. Processes and roles

A duel has two sides, A and B. Each side's `GameState`, `AIEngine`, keep table and helper thread live in exactly one
process, its OWNER. Nothing outside the owner ever reads that side's hidden zones (hand, library) or runs that side's
decision code.

* **DRIVER** (`mtg --duel ...`, a batch duel job, or the viewer's interactive EE child): owns side A and runs the duel
  loop (`duel::RunDuel`): who takes which turn, when the channel crosses, when the game is over.
* **OPPONENT SERVER** (`mtg --duel-opponent-server`): owns side B of every session it hosts. It never runs a duel loop;
  it answers the driver's requests and, during its own turn, asks the driver for side A's decisions.
* In the bench (stage 2) the server is a FROZEN binary (an older engine); in the viewer and in the stage-1 gates it is
  the same binary as the driver.

The in-process duel (today's `RunDuel`, both sides in one process) remains the default and is unchanged. The two-process
duel is selected per job (section 7).

## 2. Transport and framing

* Default transport: the driver starts the server as a child process (`--duel-opponent-exec <path to mtg>`, default
  the driver's own binary) and talks to it over the child's stdin (driver -> server) and stdout (server -> driver).
  The server's stderr is the server's log (its `[duel-*]` lines), passed through to the driver's stderr.
* One frame = one JSON object on one line (UTF-8, `\n`-terminated, no embedded newline). No other bytes on stdout.
* Frame header fields:

  | field | meaning |
  |---|---|
  | `v` | protocol version of the sender (1) |
  | `t` | message type (section 4, 5) |
  | `duel` | session id (a string chosen by the driver, unique per process lifetime); absent for `hello` and `bye` |
  | `id` | present on a REQUEST: the sender's request number (each endpoint numbers its own requests) |
  | `re` | present on a REPLY: the `id` of the request it answers (a reply always answers a request the RECEIVER sent) |

* Calls are synchronous and may NEST. While the driver waits for the reply to `turn`, the server may send requests
  (`blocks`, `window`, ...) for side A's decisions; the driver answers each and keeps waiting. A side never has more
  than one outstanding request per session, so the nesting depth is at most 2 (turn -> callback; a callback never calls
  back).
* Errors: `{"t":"error","re":<id>,"msg":"..."}`. A receiver that sees an unknown `t` replies `error` with
  `"code":"unknown-type"`; an older peer asked for something it cannot do replies `"code":"protocol-gap"` and the
  driver marks the duel PROTOCOL-GAP (design 3.2 item 1).
* Sessions: every frame after `hello` carries `duel`. The server runs each session on its own side thread, so one
  server hosts many concurrent duels (the bench's one-server-per-frozen-version, design 3.2 "Memory").

## 3. Data types

All numbers are JSON integers unless stated. 64-bit values (seeds, digests, masks) are lowercase hex STRINGS, because
JavaScript numbers lose bits above 2^53. Enumerations are sent by NAME (stable across engine versions), never by their
C++ ordinal.

### 3.1 Card

```
{"name":"Lightning Bolt","n":17,
 "types":["Instant"],"super":["Legendary"],"colors":["Red"],"kw":["Haste"],
 "p":3,"t":2,                       // absent = no power / toughness (std::optional empty)
 "cost":{"red":1},                 // ManaCost by member name; zero members omitted; arrays as lists
 "sub":["Goblin","Warrior"],
 "staged":false,"impulse_no_land":false,"staged_expiry":0,
 "ts":{"mask":0,"p":0,"t":0}}       // the type-statics save slot (RestoreTypeStatics); absent = all zero
```

* `n` is the card number IN THE STATE IT WAS TAKEN FROM. Projection numbers are `duel::kProjBase + owner's number`
  (`kProjBase` = 700000), exactly as in memory.
* Only fields that differ from their default are sent (except `name` and `n`). The receiver starts from a
  default-constructed `Card`, sets the name, and applies the fields. It never re-derives fields from its own
  `cards.json`: what was sent is what the card IS (a projection is BAKED, design 3.1).
* `cost` mirrors `ManaCost` member for member (`generic white blue black red green colorless has_x x_pips
  hybrid_count hybrid_pair phyrexian_count phyrexian_color twobrid_count twobrid_color snow_pips`); zero members are
  omitted.

### 3.2 Permanent

```
{"card":Card, "ctl":1, "own":1, "tapped":true, "token":false, "fade_counters":2, "temp_power_bonus":1,
 "aura_attached_to":700034, "counters":[["PlusOnePlusOne",2]], ... }
```

Every `Permanent` data member is on the wire under its C++ member name (`ctl` / `own` / `token` abbreviate
`controller_index` / `owner_index` / `is_token`), and only when it differs from the default. The member list is one
X-macro (`src/duel/DuelWire.cpp`), so a member added to `Permanent` is a compile-time reminder to add it to the wire.
`counters` is a list of `[type name, count]`. Interned names (`copy_printed_name`, `lens_imprinted_land`) are strings.

### 3.3 Turn-level channel (design 3.1): PublicView, Msg, Given

```
PublicView {"life":17,"poison":0,"perms":[Permanent...],"searched":false,
            "library":[Card...]}                 // present only when has_library (E8: a library-reading viewer)
Msg        {"kind":"Destroy","number":34,"amount":0,"name":"Llanowar Elves",
            "link":0,"src_life":0,
            "gift":Permanent,                    // Gift only
            "life_ev":[{"kind":"Damage","flags":1,"amount":3}]}   // Life with events only
Given      {"life":20,"poison":0,"perms":[[700034,true]],"linked":[[700012,56]],"library":[...],"island":[...]}
```

`Msg.kind` names: `Life Poison Destroy Exile Bounce Tap Gift Return Mill ExileTop ExileUntilMv ExileName Sacrifice
Dies Tuck Counters SearchBasic Island` (`duel::MsgKind`). `life_ev.kind`: `Damage Gain SourceDealt`; `flags` bit 0 =
combat, bit 1 = unpreventable (`DuelLifeEv`). `Given` never crosses between the processes in v1 (the projecting side
keeps it); it has a wire form for references and logs.

### 3.4 Public-state export

What one side's process exports so the OTHER process can rebuild a scratch state of it (design 3.2 item 4a). It is
built ONLY from public information plus counts: the hidden zones are never read beyond their sizes and the open
decklist.

```
Export {
  "deck": "decks/<Deck>/<Deck>.cod",      // the exporter's open decklist (the rebuilding side loads it)
  "seat": 0,                              // the exporting side is player `seat` in `perms` below (always 0 in v1)
  "turn": 7, "active": 0, "on_the_play": true, "phase": "Combat",
  "players": [ {"life":14,"poison":0,"hand_n":3,"library_n":41,"graveyard":[Card...],"exile":[Card...],
                "lands_played":1,"spells_cast":2,"storm":2, ...},     // seat 0: the exporter
               {"life":17,"poison":0} ],                               // seat 1: the other side as projected here
  "perms": [Permanent...],                // the WHOLE battlefield as it stands in the exporter's state:
                                          // its own real permanents (real names, controller 0) and the other
                                          // side's projections (controller 1, baked)
  "unseen": ["Forest","Forest","Llanowar Elves", ...],   // open list minus every public zone (Determinise's pool)
  "turn_flags": { ... }                   // the GameState per-turn fields the combat / response searches read
}
```

The rebuilding side starts from `GoldFishRunner::SetupGame` of the exporter's deck (same seed and game index, both
sent in `open`), replaces battlefield, graveyards, exiles, life and poison with the export, fills the hand and library
with `hand_n` / `library_n` cards drawn from `unseen` by the window's determinisation seed, and copies `turn_flags`.
What the export does not carry is a scratch-state fidelity loss; it is MEASURED (design 3.2 item 3), never hidden.

### 3.5 Combat view and response sites

```
Combat {"active":Export, "atk":[56,57,61], "declared_n":2, "exalted_bonus":0,
        "blocks":[[700034],[],[700040]],     // AfterBlockers only: per attacker, its blockers' numbers
        "untapped_lands":3}                    // the attacker's untapped lands (the block prune's trick test)
Site   {"window":"after-cast","atk":[...],"declared_n":0,"exalted_bonus":0,"blocks":[...],
        "spell":{"card":Card,"controller":0, ...}}   // AfterCast only: the spell about to resolve
```

`atk` and `blocks` hold CARD NUMBERS of the active side's state (never battlefield indices: indices do not survive a
rebuild). Window names are `duelhook::WindowName`: `begin-combat after-attackers after-blockers end-step after-cast`.

### 3.6 Patch: a decision's effect on the asking side's state

A decision taken in the OWNER's process acts on the OTHER side's state (a Wave exiles an attacker, a removal spell
destroys a creature). The owner computes it on its scratch copy and replies with an ordered list of edits, which the
asking process applies to its REAL state. Each edit names a card number of the asking state:

```
{"op":"fade_exile","wave":700077,"target":56,"linked":true}   // FadeExilePermanent (Parallax Wave)
{"op":"destroy","n":56}  {"op":"exile","n":56,"link":700077}  {"op":"bounce","n":56}  {"op":"sacrifice","n":56}
{"op":"tap","n":700081} {"op":"untap","n":56}  {"op":"damage","n":56,"amount":3}
{"op":"pump","n":56,"p":-2,"t":-2}  {"op":"counters","n":56,"type":"MinusOneMinusOne","delta":1}
{"op":"life","seat":0,"delta":-3}   {"op":"perm","perm":Permanent}   // replace a projection's characteristics
```

An effect a patch cannot express (a discard from the hidden hand, a library manipulation) is a PROTOCOL-GAP note on
the reply (`"gaps":["..."]`) and is logged as one; it is never approximated silently.

## 4. Session messages (driver -> server)

| `t` | request payload | reply payload |
|---|---|---|
| `hello` | `{"provenance":Provenance}` | `{"provenance":Provenance,"versions":[1]}` |
| `open` | `{"side":SideSpec,"other":OtherSpec,"duel":DuelSpec,"force_play":-1\|0\|1}` | `{"on_the_play":bool}` |
| `begin` | `{"force_play":0\|1}` | `{"hand":[numbers],"mull":0\|1\|2,"setup_cpu_us":n,"life":20}` |
| `pre_turn` | `{"round":r,"extra_turn":bool}` | `{"deferred_ends":n,"sweep_out":bool}` |
| `view` | `{"round":r,"oi":k,"reads_lib":bool,"respond":RespondSpec}` | `{"view":PublicView}` |
| `export` | `{"round":r}` | `{"export":Export}` |
| `turn` | `{"round":r,"extra_turn":bool,"view":PublicView,"deferred_ends":n,"other_blocks":"Searched\|Rule\|None"}` | `TurnResult` |
| `apply` | `{"msgs":[Msg],"from_life":n,"after_turn":bool}` | `{"changed":bool,"reply":[Msg],"lost":bool,"life":n,"view_life":n,"library_empty":bool}` |
| `end_sync` | `{"round":r,"own_end":bool,"view":PublicView}` | `{"msgs":[Msg],"notes":[...],"lost":bool}` |
| `finish` | `{"winner":0\|1\|2,"round":r}` | `{"units":n,"abandoned":bool,"cpu_us":n,"digest":"hex","view_life":n,"cost":SideCost}` |
| `close` | `{}` | `{}` |
| `bye` | (no reply; the server exits after its sessions close) | |

* `Provenance` = the `mtg --version` object (section 6).
* `SideSpec` = the server's own side: `name`, `deck` (path), `profile` (path), `seed` (hex), `game_index`, and every
  `SideConfig` field by its manifest name (`depth`, `budget_ms`, `turn_budget_ms`, `second_main`, `blocks`,
  `channel`, `life_taken_only`, `race`, `develop`, `develop_turns`, `develop_alt`, `respond`, `block_prune`,
  `land_life`, `gifts`, `fetch`, `ee_tutor`, `ee_cast`, `vexing`, `pitch_res`, `fov_turns`, `fov_race_ties`,
  `fov_close_opp`, `fov_k`, `share_key`, the heuristic / value arms).
* `OtherSpec` = what the server may know of the driver's side: its `name`, `deck` (the OPEN list: ArmCrossSide,
  TricksOf, ReadsOpponentLibrary, the forecast's deck), `profile` (its engine config for the server's own model of it),
  `seed` (the public determinisation seeds are keyed on it).
* `DuelSpec` = `game_index`, `max_turns`, `abandon_units`, `log`, `job`, `trace_dir`.
* `TurnResult` = `{"msgs":[Msg],"notes":[...],"lost":bool,"won":bool,"life":n,"view_life":n,"dead":{"x":bool,"y":bool},
  "extra_turn_next":bool,"lines":[...],"cost":{...}}`.

## 5. Decision callbacks (the turn's owner -> the other side, nested inside `turn`)

Each one is a decision of the side that RECEIVES it, made in its own process on a scratch state rebuilt from the
attached export (design 3.2 items 2 and 3). "Pass" (no blocks, no response) is always a legal reply.

| `t` | when (engine hook) | request | reply |
|---|---|---|---|
| `blocks` | the defender declares blockers (`ctrlblock` duel block hook) | `{"combat":Combat}` | `{"plan":[[blocker numbers] per attacker],"cands":n,"deviated":bool}` |
| `combat_response` | after attackers, the defender's Parallax Wave (`t_combat_response`) | `{"combat":Combat}` | `{"patch":[edits],"exile":[numbers],"plan":[[...]]\|null,"changed":bool}` |
| `annihilator` | the defender's edict (`t_annihilator`) | `{"combat":Combat,"n":k}` | `{"victims":[numbers],"patch":[edits]}` |
| `cycle_response` | a cycling the other side may answer (`t_cycle_response`) | `{"active":Export,"cycled":"<card name>"}` | `{"patch":[edits],"changed":bool}` |
| `end_step_response` | the active side's end step (`t_end_step_response`) | `{"active":Export}` | `{"patch":[edits],"changed":bool}` |
| `window` | a generalised window (`t_window`, WP10: begin-combat, after-attackers, after-blockers, end-step, after-cast) | `{"site":Site,"active":Export}` | `{"y":k,"label":"...","patch":[edits],"countered":bool,"turn_over":bool,"x_dead":bool,"y_dead":bool}` |
| `counter` | the responder's chosen action, for the ACTIVE side's own answer (one level, WP10) | `{"site":Site,"answering":"<label>","patch":[edits of the action]}` | `{"x":k,"label":"...","patch":[edits]}` |
| `devil` | Vexing Devil's ETB choice (`t_devil`) | `{"active":Export,"amount":4,"devil":56}` | `{"through":bool}` |
| `export` | the turn's owner forecasts the other side (`MakeForecast`, design 3.2 item 4a) | `{"round":r}` | `{"export":Export}` |

A deciding side keeps its OWN record of what it did (Wave counters spent, a Force of Vigor cast, its pitch) and applies
it to its own state when the driver sends the next `apply` with `"after_turn":true` (today's `ApplyResponses`).

## 6. `mtg --version`

Prints one JSON object and exits 0:

```
{"protocol":1,"commit":"<sha>","src_tree":"<HEAD:src tree hash>","src_dirty":false,
 "build_mode":"Release","compiler":"GNU 13.2.0","built":"<UTC ISO time of the stamp>"}
```

Stamped at BUILD time (`cmake/BuildInfo.cmake`, regenerated on every build, rewritten only when its content changes).
`src_dirty` is true when `git status --porcelain -- src` was non-empty at build time. A build without git (a source
tarball, CI without history) prints `"unknown"`. The binary's own sha256, the `cards.json` hash and the deck file
hashes are computed by the RECORDER (the viewer, design 2), not by the binary.

## 7. Selecting the two-process duel

* Batch manifest, duel block: `"proc": "inproc"` (default) | `"split"` (side B in a child `--duel-opponent-server`
  of `"opponent_exec"`, default the driver's own binary). One server child per batch process, shared by every
  worker thread (sessions keyed by duel id).
* Env `MTG_DUEL_WIRE_LOOPBACK=1` (diagnostic, default off): the in-process duel sends every turn-level crossing
  (PublicView, Msg) through encode -> decode. It proves the wire is lossless for the turn-level channel: a loopback
  run must be byte-identical to the plain in-process run.

## 8. Versioning rules

* A receiver ignores fields it does not know (forward compatibility of optional fields).
* A new message type or a new edit `op` is a new protocol version only if an older peer cannot ignore it; then the
  newer side must not send it to an older peer (it negotiates on `hello.versions`) and either degrades it to an older
  form or marks the duel PROTOCOL-GAP.
* Enumerations travel by name. A name the receiver does not know is a PROTOCOL-GAP, never a silent default.
