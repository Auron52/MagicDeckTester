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
Dies Tuck Counters SearchBasic Island RevealTopLand Loyalty Discard DiscardOwner RevealHand GraveExile Emblem Steal HandExile LibExile ShuffleDraw` (`duel::MsgKind`; `Loyalty` = loyalty an owner's planeswalker lost in the other state, R2-33; the last five are wire version 2, W3-LDF: `Discard` `number` = the owner's card an effect discarded from its real hand, `DiscardOwner` `amount` = cards the owner discards by its own choice, `RevealHand` = its hand was revealed, `GraveExile` `number` = its graveyard card exiled, `Emblem` `name`/`amount` = a crossing emblem granted; `Steal` is W3-MODAL's wire version 3 (C8, a control change): `number` = the owner's card number, `amount` 0 = the sender took the receiver's permanent (the receiver lends it and replies), 1 = the receiver controls the sender's permanent, which `gift` carries as it stands in the owner's state; Given gains the optional `stolen` [projection numbers] (absent = no steal); W3-CC's wire version 5 adds `Steal` `amount` 2 = back to the receiver, 3 = back to the sender, 4 = entered under the receiver's control (`DuelChannel.h` `kSteal*`); W3-ZN's wire version 6 adds `Steal` `amount` 5 (`kStealReanimate`) = the sender REANIMATED the receiver's graveyard card `number` (the receiver lends it from its graveyard and sends no reply: the sender's permanent, carried in `gift`, is already the real card), and the kinds `HandExile` `number` (+ `name`, the fallback) = the owner exiles that card from its real hand (The Stone Brain searched the revealed hand), `LibExile` `number` (+ `name`) = the owner exiles that card from its real library, `ShuffleDraw` `amount` = the owner shuffles its library, then draws `amount`). Version 2 also adds optional keys: PublicView `zones` {`graveyard`,`hand_n`,`hand`,`unseen`} and `emblems` [[name,n]], Given `graveyard`/`emblems`/`zone_hand`, export seat `zone_hand`, brief `real_hand` (absent = the version-1 message; `src/duel/DuelZoneWire.cpp`). `life_ev.kind`: `Damage Gain SourceDealt`; `flags` bit 0 =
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

As implemented (2026-12-10, `DuelWire.cpp` ExportOf): each seat also carries its face-up out-of-play zones,
`"staged": [{"card":Card,"expiry":N}]` (Player::staged_cards, Light Up the Stage) and
`"suspended": [{"card":Card,"arrive":N}]` (Player::suspended_cards); they are public and are NOT in the hidden pool
(without them the scratch's hidden zones gained the staged cards, the "pool size != hand_n + library_n" fidelity
notes). The OTHER side's seat (`players[1]`) also carries `"library": [Card...]` when the exporter's state models that
library (Project's view library, dealt to a library reader such as Ulamog: the other side's own cards, top first);
2026-12-11 (twelfth agent): without it the scratch's projected library was empty, so Ulamog's attack exile decked the
other side in the scratch scorer and never in-process (the cyclone e000_g09R end-step Force flip). The top level
carries the between-turns state the scratch's next turn reads: `"next_token"`
(GameState::next_token_number), `"boundary_dredge_active"`, `"opponent_library_dealt"`, `"opp_searched"`
(GameState::duel_opp_searched), and `"sideboard"`: the exporter's sideboard as it stands (Player::sideboard, card
numbers), i.e. the open list's sideboard minus each card a wish REVEALED and took into the game; the rebuilding side
keeps those numbers in its scratch sideboard and puts every other dealt sideboard card into the hidden pool (a wished
Vito / Tamanoa in Prevent Damage's hand left the pool one card short), `"extra_turns": [pending, taken, in_extra]`
(GameState::pending_extra_turns / extra_turns_taken / in_extra_turn; omitted when all zero) and `"islandize_seen"`
(GameState::deck_has_islandize, a sticky stamp set when an islandized land was seen; ORed into the scratch's own).
The rebuilding side also arms the scratch for its OWN open list exactly as the
exporter's real state was armed at the duel's start (ArmCrossSide), so the deck-stamped cross-side flags
(`deck_has_type_statics`, `deck_has_draw_cap`, `deck_has_creature_enter_watcher`, `dmg_events_armed`) match.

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
        "spell":{"card":Card,"controller":0, ...},   // AfterCast only: the spell about to resolve
        "chain":"Chain Lightning"}                   // chain-copy only: the card being copied
```

`atk` and `blocks` hold CARD NUMBERS of the active side's state (never battlefield indices: indices do not survive a
rebuild). Window names are `duelhook::WindowName`: `begin-combat after-attackers after-blockers end-step after-cast draw-step etb-trigger chain-copy`.
`chain-copy` is the driver's window inside a Chain Lightning's resolution (core/DuelResponseHooks.h); its reply carries
`chain_next` (the player who may continue the chain, an index of the active state; absent = nobody).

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

## 4. Session messages

REVISED 2026-12-09 to the first implementation (`src/duel/DuelSplit.inc`; nothing had shipped on v1). The shape is
SYMMETRIC: a half-turn always runs in the ACTIVE side's process, and the RESPONDER's operations (section 5) are
requests to whichever process holds the responder. The driver owns side A, the server side B. When A is active the
driver sends B's responder operations directly; when B is active the driver sends `turn` and answers the server's
responder operations for A as nested callbacks (spec 2).

Driver -> server, session control:

| `t` | request payload | reply payload |
|---|---|---|
| `hello` (session `""`) | `{"provenance":Provenance}` | `{"provenance":Provenance,"versions":[1]}` |
| `open` | `{"side":SideSpec,"other":SideSpec,"spec":DuelSpec,"force_play":0\|1}` | `{"on_the_play":bool}` |
| `begin` | `{"force_play":0\|1}` | `{"hand":"n,n,...","mull":0\|1\|2,"setup_cpu_us":n,"life":n}` |
| `turn` | `{"round":r,"oi":k,"extra_turn":bool}` | `{"half":HalfOut,"gaps":n}` |
| `finish` | `{"winner":0\|1\|2,"round":r}` | `{"units":n,"abandoned":bool,"cpu_us":n,"digest":"hex","view_life":n,"blocks_searched":n,"cost":SideCost,"gaps":n}` |
| `close` | `{}` | `{}` |

* `Provenance` = the `mtg --version` object (section 6).
* `SideSpec` = a side as the server builds it: `name`, `deck` (path), `profile` (path), `exh` (keep-table override,
  "" = shipped), `exh_bottom` (-1 unset), `value_profile` ("" = none), `provider` (`"duel"` \| `"goldfish"`), `seed`
  (hex), `game_index`, and the `SideConfig` scalars: `depth`, `budget_ms`, `turn_budget_ms`, `second_main`, `blocks`,
  `channel` (0 Full, 1 Damage), `life_taken_only`, `starting_life`, `share_key`, `race`, `land_life`, `gifts`, `fetch`,
  `ee_tutor`, `ee_cast`, `vexing`, `block_prune`, `respond`, `develop`, `develop_turns`, `develop_alt`, `pitch_res`,
  `fov_turns`, `fov_race_ties`, `fov_close_opp`, `fov_k`. `side` is the server's own side; `other` is the driver's
  side, from which the server builds its MODEL of it (open list: ArmCrossSide, TricksOf, ReadsOpponentLibrary; profile
  and settings: its forecasts of that side; seed: the public determinisation seeds). The per-job heuristic / value
  ARMS are not sent in v1 (a side with non-default arms is modelled with defaults by the other process).
* `DuelSpec` = `game_index`, `max_turns`, `abandon_units`, `log`, `job`, `trace_dir`.
* `HalfOut` = `{"over":bool,"draw":bool,"winner":0|1|2,"abandoned":bool,"msgs":n,"extra_next":bool}`; `winner` is
  RELATIVE: 1 = the side that took the turn, 2 = the responder.
* `SideCost` = the `[duel-cost]` counters (`DuelSplit.inc` CostToJson).

## 5. Responder operations (to the process holding the responder Y, while X takes its turn)

Every reply except `export`, `blocks` and `devil` carries Y's facts: `"life":n` (Y's real life, a bounce's
`from_life`), `"lost":bool` (Y has lost), `"vlife":n` (Y's view life). `"log":true` in a request asks for the applied
lines (`"lines":[...]`) the in-process `[duel-msg]` log prints.

| `t` | when | request | reply |
|---|---|---|---|
| `view` | before X's turn (RunDuel: Y's snapshot and response setup) | `{"round":r,"oi":k,"reads_lib":bool}` | `{"view":PublicView,"view_life":n,"blocks":"Searched\|Rule\|None","respond":bool,"inert":bool,"fov":bool,"window":bool,"devil_removal":n,"devil_soon":bool}` |
| `export` | X forecasts Y (`MakeForecast`, design 3.2 item 4a) | `{}` | `{"export":Export}` |
| `blocks` | Y declares blockers (`ctrlblock` duel block hook) | `{"combat":Combat,"active":Export}` | `{"plan":[[blocker numbers] per attacker],"deviated":bool}` |
| `combat_response` | declare attackers: Y's Force of Vigor and Wave exiles, searched jointly with its blocks (`t_combat_response`); asked only when Y is not inert | `{"combat":Combat,"active":Export,"given":Given}` (`given` only when `fov`) | `{"ops":[Op...],"changed":bool}` |
| `cycle_response` | a cycle a replacer would replace (`t_cycle_response`: Y's Force of Vigor); asked only when `fov` | `{"cycled":"<card name>","active":Export,"given":Given}` | `{"ops":[Op...],"changed":bool}` |
| `end_step_response` | X's end step (`t_end_step_response`: Y's Force of Vigor); asked only when `fov` | `{"active":Export,"given":Given}` | `{"ops":[Op...],"changed":bool}` |
| `annihilator` | the defender's searched edict (`t_annihilator`, R2-7 / R2-8); asked whenever Y's blocks are `Searched` | `{"combat":Combat,"n":k,"active":Export}` | `{"ops":[[number,wave]...],"rebuilt":bool,"chosen":bool,"victims":[numbers]}` |
| `defender_pick` | W3-ZN (wire 6): the defender's choice OUTSIDE combat (`t_defender_pick`): Portal to Phyrexia's edict (`kind` 1, creatures), Relic of Progenitus's graveyard exile (`kind` 2); asked in every blocks mode | `{"kind":k,"n":n,"active":Export}` | `{"chosen":bool,"picks":[numbers]}` |
| `exchange_choice` | W3-CC (wire 5): the NON-ACTIVE side's choice for an exchange trigger that fires on the active side's real state (`t_exchange_choice`: Confusion in the Ranks' "exchange control of ... you don't control" when the entrant is the active side's; `SearchExchangeChoice` scores every legal target with DefenderLeaf; a human gets the `duel_res_choice` frame) | `{"active": <X export>, "entrant": <card number>, "cands": [card numbers]}` | `{"pick": <card number>}` (0 = none: the active side's provider pick stands, as with no hook) |
| `devil` | Vexing Devil's ETB choice (`t_devil`) | `{"active":Export,"amount":n,"devil":number}` | `{"through":bool}` |
| `apply_turn` | after X's turn: Y's own responses (`ApplyResponses`), then X's batch | `{"msgs":[Msg],"from_life":n}` | `{"y_lost":bool,"reply":[Msg]}` |
| `hop` | a bounce hop delivered to Y | `{"msgs":[Msg],"from_life":n}` | `{"reply":[Msg]}` |
| `end_view` | an end-step sync's snapshot of Y | `{}` | `{"view":PublicView}` (life = Y's view life) |
| `end_apply` | an end-step sync's batch delivered to Y | `{"msgs":[Msg],"from_life":n}` | `{"o_lost":bool,"reply":[Msg]}` |
| `end_half` | the half-turn's end (Y books its response counters) | `{}` | `{"lines":[...]}` (the `[duel-resp]` lines) |

`inert` = Y holds no Force of Vigor, no Wave counters and names no window: every response hook declines, so the
active side's stubs answer for it without a call. `fov` = Y holds a Force of Vigor.

The responses (`combat_response`, `cycle_response`, `end_step_response`, and the `annihilator` edict) run Y's
unchanged hook on a scratch import of the export. `ops` lists the hook's changes to that state in order; an `Op` is
`[n, wave]` = attacker `n` exiled by Y's Parallax Wave `wave` (Y's card number; X links the exile to the Wave's
projection with `FadeExilePermanent`), `[n, 0]` = a plain exile, or `{"op":"destroy","targets":[numbers]}` = Y's Force
of Vigor destroying those permanents. X replays them on its real state and, in combat, re-finds the attackers by number
(once, after every op; the annihilator says when with `rebuilt`). The joint search's block plan stays in Y's process
and answers the `blocks` request that follows. `changed` is the hook's result. With a Force in hand the window scorer
plays X forward with X's engine and X's projection record of Y: `given` carries the latter, and Y's process builds a
fresh engine for its model of X (the open spec's profile and settings; in-process it is a copy of X's live engine).

THE WINDOW (WP10; design: `duel-proc-split-plan.md` "The window split under NC", status "eleventh agent"):

| `t` | direction | request | reply |
|---|---|---|---|
| `window` | X -> Y | `{"site":Site,"active":Export,"given":Given}` | `{"patch":Patch,"taken":bool,"countered":bool,"spell_targets":[n...]?,"after":id?,"chain_next":n?,"added":[[n,tapped]...],"x_dmg":n,"turn_over":true?,"x_dead":bool?,"hand_pool_miss":n?}` |
| `window_hand` | Y -> X, NESTED in `window` or a response request | `{}` | `{"hand":[Card...]}` (X's real hand) |
| `window_x_op` (W3-R45 / R4, wire version 4; written as 3, renumbered at the W3 pre-merge) | Y -> X, NESTED in `window` or a response request, once per library operation of the exchange's REAL path | `{"xop": {"op":"draw","n":k} \| {"op":"lib_top","card":Card} \| {"op":"lib_bottom","card":Card}}` | `{"drawn":[Card...],"hand":[Card...]}` (applied RAW to X's real state; X's real hand after it). An unclassified library change is the gap `window_xop_unsupported` (`"xop_unsupported": n` in the window / response reply) |
| `window_after` | X -> Y, when the spell of a taken enters-trigger option has resolved | `{"after":id,"active":Export}` | `{"patch":Patch}` |

Y's process runs GenericWindow unchanged on a scratch import of X (`given` + a fresh engine for its model of X feed the
scorer). Under `nc` Y's choice is searched on its MODEL of X (canonical sample of X's hidden zones, the in-process seed);
only then does Y's process ask for X's real hand (`window_hand`), which X's answers and their application need. The
hand therefore never reaches Y's choice. With `nc` off the legacy joint search reads it first, as in-process. A Force
response's counter step (FovCounterStep) fetches the hand the same way, and its answer crosses as an op
`{"op":"patch","patch":Patch}` in `ops`.

`Patch` = the scratch's change: `gs` / `p0` / `p1` = every changed scalar member by name (64-bit as hex), `bf` = the
battlefield in order (a card number = X's own unchanged permanent; `{"perm":Permanent}` = a new or changed one),
`exile`, `p0.gy`, `p1.gy`, `stack` (StackEntry codec), `p0.hand` (only once the real hand was fetched), and `gap` =
the members the patch could not carry (the responder checks its patch against its own state after, member for
member). X applies it to its real state; a `gap` is a counted `[duel-split] GAP window_patch:...` line.

The export (3.4) carries `limbo` (the card numbers of the exporter's list in no zone: the spell being cast while its
window is open, a dropped staged card) and `stack`; the importer excludes limbo from the hidden pool.

Each decision is the RECEIVING side's, made in its own process on a scratch state rebuilt from the attached export
(design 3.2 items 2 and 3). "Pass" (no blocks, no response) is always a legal reply.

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
  of `"opponent_exec"`, default the driver's own binary -- `opponent_exec` is NOT implemented yet: the child is
  always `/proc/self/exe`, started with the batch's `--cards-json`). One server child per batch process, shared by
  every worker thread (session id `<job>:<gi>#<seq>`). Each duel prints `[duel-split] job= gi= gaps=`.
* Env `MTG_DUEL_WIRE_LOOPBACK=1` (diagnostic, default off): the in-process duel sends every turn-level crossing
  (PublicView, Msg) through encode -> decode. It proves the wire is lossless for the turn-level channel: a loopback
  run must be byte-identical to the plain in-process run.

## 8. Versioning rules

* A receiver ignores fields it does not know (forward compatibility of optional fields).
* A new message type or a new edit `op` is a new protocol version only if an older peer cannot ignore it; then the
  newer side must not send it to an older peer (it negotiates on `hello.versions`) and either degrades it to an older
  form or marks the duel PROTOCOL-GAP.
* Enumerations travel by name. A name the receiver does not know is a PROTOCOL-GAP, never a silent default.
