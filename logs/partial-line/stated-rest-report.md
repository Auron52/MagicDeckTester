# Viewer partial-line payment, step 2: the stated rest (2026-12-25)

Branch `wip/stated-rest-20261225` (from b810c6ad9). Design: `docs/design/viewer-partial-line-payment-2026-12-25.md`,
case 1 as widened by the USER follow-up. Step 1 (the measurement this re-runs): `logs/partial-line/measure-report.md`.

## USER rulings this work follows (verbatim)

> "Essentially partial line payments are all about the viewer or non-clairvoyant turn segments where the system doesn't
> know what will be played next."

> "I think for 3a we could just use the manual tap to solve that part. ... 1. We should also allow drawing a card when you
> know what it is and things of that nature. Essentially anything that gets a known card should be something we can
> handle in this way. Naturally if you played in 1v1 and the line was interrupted you would get to adjust it."

> "So essentially it would not be that the mana system searches, but that the search informs the mana system."

> "True, that's a good point. We could try just doing it without the hold idea first and see if it is sufficient."

> "We need to make the tricky payment decision before we reveal the new cards." / "Importantly we cannot look at our
> actual future first."

> "I'm not too worried about the order at this point ... I just want to be making progress toward the full solution I
> outlined."

USER (2026-12-25), relayed mid-task by the coordinator:

> "Okay, but we should have defaults for this and only use it when needed. If the user doesn't choose the engine can just
> do so. Honestly, the mentioned case here is the type we could technically fix based on just general scoring if it does
> more damage to the opponent and has the same results otherwise."

How it was applied: every stated-rest entry is an OPTIONAL override. With nothing stated the commit sends no token, and
the engine pays exactly as before (tested: the unit test's empty-rest case, the line-build check's empty-rest case, the
reference replay check, and the autonomous digest check). The engine-side attack default was NOT built (the parent
builds it after batch 5). The viewer's attack entry is one section of an optional "Plan ahead" picker behind a ghost
button.

## What was built

### The protocol: `rest=` tokens on the commit's "**" pin

A commit's `--cast-order` list may now carry, after its steps and its `need=` token, any number of tokens

    rest=<kind>/<ref>/<cost>/<name>

* `kind`: `cast` (a spell), `land` (a land drop), `act` (an activated ability), `cycle`, `atk` (attack with), `tok` (a
  token an earlier step makes).
* `ref`: empty (find the object by name), a card number, or `@k`, meaning the object rest item `k` makes (0-based over
  the commit's `rest=` tokens).
* `cost`: the mana cost as text, `{T}` included when the object taps itself (`{3}{T}` for Maze's End). Empty means the
  card's own cost (a cast) or its cycling cost (a cycle).
* `name`: everything after the third `/`, so a split-card name with `//` is fine. No token holds `|` or `;`.

The tokens are a DEMAND only. `ApplyHumanSequencePin` skips them, so they are never steps, and the engine never performs
anything they name. There is no "hold for <card>" marker. `need=` is unchanged and still rides beside them.

`src/ai/HumanStatedRest.h` parses them. `AIEngine::TakeTurn` (commit) and `PrepareHumanCommit` (the validation preview)
bind them for the apply under `HumanPlayActive()`. `ApplyPlanDirectBody` scopes them to the human's own apply board
(the "**"-pinned plan, or an apply nested on that board), so a search copy never sees them. Everything is held in
thread-locals, so `TurnSolver::Plan` did not change size.

### The engine: the line payer prices the stated rest

`LinePayStatedSteps` (TurnSolver.cpp) turns the rest into priced steps: the bound sequence's own later hand casts, then
the stated items, in order. `LinePayWalkStated` walks them from the board after the current payment, recorded under a
DemandScope, so a strand runs the line backtracker (HookA) over the segment's casts plus these records.

* **Restartable applies (a multi-cast segment):** the demand walk runs at the segment's LAST cast (`DemandCheck`), so the
  backtracker can re-choose every payment of the segment.
* **Applies that cannot restart (one cast, or a forced commit):** the one-cast demand (`OneCastPay`) runs at the cast
  that the bound sequence names.
* **Activations and attacks** are records whose `Rec::tap_first` is the object's own number (new in LinePayProbe). The
  object must be untapped when the record is reached. It is tapped there, except for an attack by a creature with
  vigilance. `RestBound` ignores the taps, which only makes it a looser (still sound) bound. The memo is skipped for a
  line holding a tap record.
* **Objects that do not exist yet:**
  * a permanent a queued cast makes keeps the card's number, and an act or atk item that names that number puts the
    permanent onto the walk's board;
  * a card cast from the library behind a tutor is found by name among the library's CONTENTS (the lowest number among
    the copies, whatever its position);
  * graveyard, exile and known-top cards are found by name or number;
  * a token is entered from its card-data definition under a fresh number, and `@k` binds an activation to it.
* **NC safety:** hand, battlefield, graveyard and exile are visible. The library is read for its contents only, never
  its order. The unit test checks that a different library order gives the same payment.
* **An item that cannot be resolved adds no demand.** The demand never refuses a cast: when no payment keeps the rest
  payable, the engine's own payment stands.

### The viewer

`tools/play/linebuild.js`:

* `restTokens(later, planned, info)` builds the tokens from the queued entries behind the committing segment (lands,
  casts, activations with their `{T}`, cycles; a pre-tap or Vial put adds nothing) and then from the PLANNED list.
* `pruneRest` drops planned items a commit realised, and attack items once combat is over.
* `removePlannedAt` removes an item together with the items bound to it.
* `oracleAbilities` and `oracleCyclingCost` read costs from the card data.
* `validationLine(seg, need, rest)` carries the rest, so the preview pays the segment as the commit will.

`tools/play/index.html` has an optional **"＋ Plan ahead"** ghost button on the plan bar. Planned items show as dashed
chips after the queue and can be removed with ✕. The picker offers:

| Entry | Bound to |
|---|---|
| Attack with <creature> | an untapped creature of ours |
| Cast later from hand (held for after a draw, say) | the hand card |
| Cast / play a card a tutor will find | the library's CONTENTS (deck list minus the visible cards) |
| Cast from the graveyard | the graveyard card |
| Cast the known top card | `me.library_top` when the engine shows it |
| Activate an ability | a permanent of ours, the permanent a queued cast makes (`bindNum`), or one a planned cast makes (`@k`) |
| Use a token a queued step makes | a Clue, Food or Blood token, entered and then activated (`@k`) |

A new turn clears the list, and attacks leave it at the first post-combat frame. With nothing planned and nothing
queued behind the segment, no token is sent at all. `tools/play/server.js` adds `/api/plan-cards` (the deck list and the
facts each card needs: cost, oracle text, land, creature, cycling).

## Measurement: the step-1 walk with the stated rest

`logs/partial-line/measure_rest.py` runs two arms for every paid human turn of every reference (1,159 references, 3,912
turns with a commit):

* **P** is step 1's arm. The engine pays each committed segment of turn T knowing only that segment: turn T's witnessed
  payments and manual taps are removed.
* **PR** is P plus the stated rest, taken from the reference's own later steps that turn. Each commit of turn T carries
  the later commits' lands, casts, cycles and activations (with their `{T}`), and the recorded attackers (by number when
  the board names the creature uniquely, as the viewer's picker does).

Only KNOWN objects are stated: a card in hand or in the graveyard, a card a tutor finds, a permanent on the battlefield
or one a queued step makes. A card drawn later is not stated. `compare_rest.py` judges both arms per turn with step 1's
`analyze.py`. The run used the worktree's Release binary, with the big-run lock held and 32 workers.

### The 5 strands: 3 fixed

| Strand (step 1) | Stated rest | PR |
|---|---|---|
| Maze's End `s6_gi5` T5 (Sylvan Scrying, then land + two Maze's End activations) | `land Gruul Guildgate`, `act #46 {3}{T}`, `act #43 {3}{T}`, the later Maze's End drops | **fixed**: the backtracker pays Scrying so both activations stay payable. Gruul Guildgate enters untapped under Gond Gate (the rest's land entries follow `LandWouldEnterTapped`) |
| Mirrorwing Dragon `s6_gi5` T4 (land, Fists of Flame; Gold Rush later) | `cast Gold Rush`, `cast Fists of Flame` | **fixed** |
| Wellwisher Elves `s4_gi3` T3 (Priest, Perfect; Llanowar Elves attacks) | `atk #46 Llanowar Elves` | **fixed**: the Elves stay untapped and attack, opponent 17 as in H |
| Boars `s8_gi7` T3 (Raggadragga; Zhur-Taa Druid attacks) | `atk #60 Zhur-Taa Druid` | not fixed in the replay: see below |
| Unpredictable Cyclone `s8_gi7` T4 (Seething Song, Cyclone; cycle Curator `{U}`) | `cycle {U} Curator`, `cycle Street Wraith` | not fixed in the replay: see below |

**Why Boars and Cyclone are not fixed: an old-reference artefact, not the demand.** Both references replay with
`--legacy-passive-opponent-lands`. The opponent's lands then sit on the battlefield, all with card number 0. The line
payer models only boards whose permanent numbers are unique (`LinePayProbe.cpp` `UnmodeledIn`: "duplicate-numbers"), so
the backtracker refuses the whole line, and nothing the rest states can act (the probe output shows
`res: unmodeled, unmod_why: duplicate-numbers`). Today's viewer gives the opponent no lands, so a live game does not hit
this. The unit test plays the Boars board without the opponent's lands: "attack with the Druid" keeps the Druid
untapped, and the Birds pay. I did NOT relax the uniqueness rule, because that would change how the line payer replays
every legacy reference, including those with no stated rest, which breaks the empty-rest identity the USER ruling
requires. A safe relaxation is possible: require uniqueness only among the active player's numbers, and among numbers
that collide with them. It is a line-payer change for the parent to weigh.

The two other P "strand" verdicts, Prevent_Damage `s11_gi10` T5 and Stompy `v1/s11_gi10` T6, are unchanged. Step 1's
judging classed them as not payment strands (a payment-value choice and a no-op step), and the stated rest leaves them
as they were.

### No identically-paid turn gets worse

| P -> PR (full run, 3,912 turns; 1,357 with a non-empty stated rest) | turns |
|---|---|
| same -> same | 3,894 (1,344 of them with a stated rest) |
| strand -> same | 3 (the fixes above) |
| strand -> strand | 4 (Boars, Cyclone, and the two non-payment verdicts) |
| resource / cost / better, unchanged | 10 |
| same -> strand | 1 (a measurement artefact, fixed and re-measured, below) |

* **The one same -> strand case was the measurement, not the engine.** Fungus `v1-sporesower-shelldweller/s4_gi3` T4
  dropped its Doubling Season commit in PR. That commit had no recorded "**" list, so `measure_rest.py` synthesised
  one, and restated a sac-outlet step (Utopia Mycon) as `act=`. A "**" pin runs only the steps it names, so the commit
  was lost. Fixed in ba4cf9ca8: such a commit is not restated. Re-measured: 0 turns worse.
* **The first full run was worse: 24 same -> strand, all the same artefact family.** Vial puts were restated as
  `cast=`, suspends as `cast=`, and adventures as `adventure=`. The viewer builds its own `sequenceTokens` and never
  does this; the measurement's step-token synthesis did. After the fixes (6e3c83077, ba4cf9ca8) none remain.
* **5 of the 3,860 turns that P paid exactly as H now pay differently mid-turn with the same end-of-turn result.**
  Examples: Creature_Giving `s11_gi10` T2, where the rest is Essence Warden, and Critter_Lifegain
  `v1/s2_gi1` T4, with four attackers. Each is a payment chosen to keep the stated rest payable; none loses a step.
* **2 turns that P paid differently from H now pay as H.**

The table is the full run with the script before ba4cf9ca8. The sac-outlet fix changes only commits that hold a sac
outlet and had no recorded "**" list. The affected reference was re-measured on its own and has 0 turns worse. A
confirming full re-run with the final script (`full3`) is queued behind the big-run lock:
`build/scratch/stated-rest/full3.jsonl`, compared with `python3 logs/partial-line/compare_rest.py <file>`.

Raw data: `build/scratch/stated-rest/full2.jsonl` and `compare2.txt` / `compare2.json` (the full run),
`five3.jsonl` (the 5 strands), and `worse2.jsonl` (the re-measure of every reference that moved in the first run).

## Tests

| Check | Result |
|---|---|
| Scenarios (`test/scenarios.sh`, worktree binary) | **797 passed, 0 failed** |
| Viewer line-build check (CI's "Viewer line-build check") | **0 FAIL**. 6,649 lines reconstructed; new `checkStatedRest`: token grammar, later queue + planned list, `@k` binding, prune / remove, oracle cost parsing, and an empty rest leaving the validation line byte-identical |
| Viewer client check (jsdom, loads `index.html`'s real script and plays games) | **42 passed**, panels render clean |
| Viewer decision-types / deck-beta / reference-safety / modal-escape | PASS |
| Reference replay check (`viewer_protocol_check.py --strict`, all 1,155 references) | b810c6ad9 and this branch give **identical per-reference verdicts and details**: 480 ok, 672 repaired, 1 beaten, rc 0. This is the explicit empty-rest test: no reference states a rest, and viewer play is unchanged |
| Autonomous byte identity (6 decks x 100 games, pooled, `MTG_PGO=0`, vs b810c6ad9) | **identical digests** for Angels, Mirrorwing Dragon, Boars, Wellwisher Elves, Maze's End, Unpredictable Cyclone (`build/scratch/stated-rest/ident.*.dig`) |
| Unit tests (`mtg-test`, built from this branch) | `Stated rest*` + line payer: **12/12 cases, 1,349 assertions**. Full suite: 5,419 of 5,420 pass; the one failure was the first draft of my own test, whose assumption I corrected (see below) |

The unit test that was corrected: a rest too big for the board (the Druid AND both Birds attack) is honoured in order
as far as it goes. The line payer realises the line up to its first strand, so the Druid's attack is kept. It is not
dropped wholesale, as my first draft assumed.

## Known gaps (inputs for step 3)

1. **Effects of rest items are not modelled.** Mana that a rest step makes (a ritual, a Treasure, a fetched land other
   than through a stated `land` item) is not counted, which is pessimistic. Maze's End passed without them (the Gates
   its activations fetch are not modelled; the land drop's entry under Gond Gate is). A Seething Song in the rest is priced as a cost with no yield.
2. **"Untapped by something in the rest" is not modelled.** An attacker is required to be untapped at its record. An
   untap effect between (a Vitalize, a blink) does not count.
3. **The demand fires on casts only.** An activation paid within the committing segment is not checked against the rest.
4. **Legacy references with duplicate opponent card numbers**: the line payer is inert there (Boars, Cyclone above).
5. **By-name items are approximate.** With two copies, the first untapped one is taken. The viewer sends numbers for
   anything on the battlefield, so this affects the measurement more than play.
6. **The viewer picker has no DOM test of its own.** The client check loads the page and plays games, but does not
   click "Plan ahead". The token building it relies on is covered by `checkStatedRest`.

## What is left for step 3 (case 3: search-informed demands)

The stated rest is now the channel through which a demand reaches the payer: a list of priced steps the line payer
keeps payable. Step 3 fills it from the search instead of from the human, in the USER's words: *"it would not be that
the mana system searches, but that the search informs the mana system."*

* For a viewer commit (or an NC segment), the search's own continuation after the segment is the natural demand. That
  is the plan it would play next from the post-commit board, restricted to known objects so it stays NC-safe.
* For the 3b "card in the deck" case (the Hinata example), the USER's ruling on 3b applies. The payer does not search;
  the search proposes, and only what it knows may be stated.
* The engine-side attack default (USER: *"we could technically fix based on just general scoring if it does more damage
  to the opponent and has the same results otherwise"*) is the parent's, after batch 5.
* Gaps 1-3 above are the obvious engine work if search-produced rests turn out to contain rituals, untaps or
  activations.

## Commits (branch `wip/stated-rest-20261225`, pushed; not landed)

* `ba4cf9ca8` measure_rest: a sac-outlet step is not restated as act= (it dropped a Fungus commit in arm PR)
* `6e3c83077` Stated rest: unit tests; a permanent an earlier item taps is not taken twice by name
* `c0154ea91` Stated-rest measurement: arm PR states each reference's own later steps as rest= tokens
* `98328c24d` Stated rest (engine): record under a DemandScope; by-name items may be tapped; lands use the board's entry rule
* `4bba6b63c` Stated rest (viewer): later queue and a Plan-ahead list ride each commit as rest= tokens
* `818f0949b` Stated rest (engine): the viewer's rest= tokens feed the line payer's known-rest demand
* (this report)

