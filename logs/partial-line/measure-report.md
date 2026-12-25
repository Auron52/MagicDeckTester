# Partial-line payment: how often does paying a turn segment by segment strand a later human step? (2026-12-25)

Step 1 ("Measure first") of `docs/design/viewer-partial-line-payment-2026-12-25.md`. This is a measurement only: no
`src/` change, no default changed, nothing under `references/` touched (read-only). Branch
`wip/partial-line-measure-20261225`, binary = Release built from `84b7734ad`'s tree (`HEAD:src` `e5723296a`).

## USER rulings this measurement serves (verbatim)

- "Essentially partial line payments are all about the viewer or non-clairvoyant turn segments where the system doesn't
  know what will be played next."
- "For the viewer we are a bit restricted ... tutors or casts after which we [use] an ability of the new permanent are
  things that the user actually plans to do, but cannot express them currently in the viewer. The only really tricky
  part are the 'hold up mana after draws' whether it be for a card in hand or a card in the deck."
- "I think for 3a we could just use the manual tap to solve that part." / "We should also allow drawing a card when you
  know what it is and things of that nature. Essentially anything that gets a known card should be something we can
  handle in this way."
- "it would not be that the mana system searches, but that the search informs the mana system." / "We could try just
  doing it without the hold idea first and see if it is sufficient."
- "We need to make the tricky payment decision before we reveal the new cards." / "Importantly we cannot look at our
  actual future first."

## Result in one paragraph

All 1,159 references replay. I tested 3,912 human turns, each with the human's own steps and order fixed. In 3,860 of
them, today's engine pays each committed segment exactly as the recording did (same sources tapped). That holds with
the witnessed payments and the manual taps removed, knowing only the segment being committed. **Arm P strands a later
human step on 5 turns (0.13%), in 5 games.** Three are spells or abilities in a later segment of the same turn
(Maze's End activations, Gold Rush, a Curator cycle). Two are attacks: the payer tapped a creature the human attacked
with. **All five stranded objects were known when the stranding payment was made.** Each was already in hand or on the
battlefield, and three of the four strands in a main phase had no hidden information between the payment and the
step. By class: (1) not-yet-existing known object **0**, (2) hand card after a draw **1**, (3) unknown drawn card
**0**, other **4** (2 known-rest-across-a-commit, 2 attacks). Two more turns lose value without losing a step: a
pain-land payment whose triggers were the point, and a storage land whose last counter the next turn needed. Of the 13
turns with a manual tap, **6 taps were necessary** and **7 were not**; for 5 of those 7 the engine taps exactly the
same sources itself. Removing the viewer's `need=` demand changed nothing on any of the 37 turns that carry one.

## Method

### Arms

- **H (as saved).** The reference replayed by `test/viewer_protocol_check.py`'s own walk
  (`_walk_reference`, imported unmodified; content-anchored plan matching, every side channel it reconstructs). Two of
  those channels carry payments:
  - `--tap-pref`: the sources the recording tapped for each committed segment, read off the board delta between the
    commit and the re-prompt (`recorded_tap_prefs`);
  - the human's manual taps: `tap=` tokens in the recorded `"**"` sequence.

  H must reproduce the recorded line and outcome (`ok` / `repaired` / `beaten`). I used the checker's escalation:
  plain, then the recorded line pinned by name, then the legacy Orchard taps, then the viewer's own plan-space bound.
  H is payable by construction. Its pre-draw payments were made without knowledge of the draw (by the engine of the day,
  or by the human's manual taps).
- **P (partial, as the viewer works today), per turn T.** Same replay with turn T's payment pins AND manual taps removed.
  Everything else is kept, including the order pin and `need=`. So at every commit of turn T the engine pays the segment
  knowing only that segment. This is exactly the viewer's situation:
  - human play is active, so the line payer runs under the NC guard;
  - the joint prepay runs, since no manual tap was declared.

  All other turns keep their pins. Each P walk stops at the first aligned frame of a later turn and compares state
  with H there, or runs to the terminal.
- **P0.** P plus the `need=` token removed, on the 37 turns that carry one.
- **F (full knowledge, CLAIRVOYANT upper bound): not computed as a separate engine arm, and why.** The engine has no
  channel to receive a later segment's steps at an earlier commit. The viewer sends only `need=` colours, and the line
  payer's known-rest demand reads only the current plan's own hand casts (`LinePayKnownRest`). Building that channel IS
  design step 2. On every examined turn H is a witness that F can pay: H realises all of the human's steps with payments
  chosen without later knowledge, and full knowledge can only add options. So "P strands a step that F pays" equals "P
  strands a step that H pays" here. The caveat: an engine F also needs the line payer to find H's payment, which this
  measurement does not exercise.

### Which turns P runs on, and why that covers every paid turn

P runs on every turn that has a witnessed payment pin, a manual tap or a `need=` token: 3,912 turns. On every other paid
turn, H already replays with the engine's own segment payment (there is no pin to remove) and reproduces the recording,
so P is H there and strands nothing. Coverage is therefore every paid human turn in the corpus (4,614 turns with a paid
cast or activation; a few pinned turns are land- or fetch-only, which is why per-deck "tested" can exceed "paid").

### Verdicts (`logs/partial-line/analyze.py`, judged at the end of turn T)

- **same:** P realises the turn as H does, possibly paying from different sources. Differences inside the turn that are
  gone by its end do not count.
- **strand:** a step H made is missing in P. Any one of these counts:
  - a card P still holds (a dropped cast);
  - a nonland permanent H has and P lacks;
  - less damage to the opponent (an attack or ping lost);
  - a recorded plan no longer offered inside the turn;
  - a different game outcome.
- **resource:** every step is realised, but a non-renewable source differs: a storage land depleted, or a fetch cracked.
- **cost:** only our own life differs.
- **better:** P dealt more damage.

Each non-`same` turn was then read by hand (`logs/partial-line/cases.txt`); the hand-read classes are below.

### Exposure census (`logs/partial-line/census.py`, from the recordings alone)

The census takes every mana-spending step committed in a later segment than the turn's first paid commit, and
classifies it by what the first payment could have known:

- **0a:** existed, same main phase, no hidden event between (the human split the line, or the viewer forced a split:
  a tutor's resolution, a cycle commits alone);
- **0b:** as 0a but in the later main phase;
- **1:** did not exist yet but was known: a permanent or token made this turn and then activated, a named tutor, a
  graveyard return, a buyback recast, a put-back top card;
- **2:** in hand, cast after a draw or look;
- **3:** arrived by an unknown draw.

"Hidden event" means a `drew` entry, or a reveal/look frame between the two commits (dig, scry, reorder, surveil,
dredge, free_cast). This is a heuristic count of how often each case occurs, not a payability test.

### Selection bias (read the low counts with this in mind)

A reference holds the lines the human completed. The viewer shows the board after every commit. A human who saw the
engine strand a planned step could rewind and add a manual tap, which the manual-tap count captures. Or the human could
silently play something else, which nothing in a reference can show. And the recording-time payments were mostly the
engine's own: in 3,860 of 3,912 turns today's engine taps the identical sources. So the strand count measures how often
**today's** segment payments break lines the human actually played. It is a lower bound on how often the human was
constrained by not being able to state the rest.

## Coverage

- References: **1,159 replayed in arm H, 0 skipped.** 1,153 replay plain or name-pinned. Six needed the follow-up: one
  (`1_Drop_Burn/claude_s9_gi8`) replays only at the viewer's own plan-space bound, as the checker's CLI retry does; five
  hit a harness sort bug of mine (None card numbers), fixed and re-run.
- Turns tested in P: **3,912**. P0: **37**. Turns with a manual tap: **13**.
- Run cost: 5,071 pooled walk tasks, 222 s wall on 32 workers under the shared big-run lock, plus 157 re-run tasks.

## Results

### Arm P verdicts, all decks

| verdict | turns |
|---|---|
| same (identical payment) | 3,860 |
| same (paid from different sources, every step realised) | 35 |
| strand, hand-read (below) | 5 later-step strands + 1 value loss + 1 not a strand |
| resource (storage land / fetch; every step realised) | 5, of which 1 costs the NEXT turn's line |
| cost (P paid less life) | 3 |
| better (P dealt more damage) | 2 |

### The strands, hand-read

| # | deck / file / turn | earlier payment (P) vs what works (H) | stranded step | why the rest was unknown | class | manual tap? |
|---|---|---|---|---|---|---|
| 1 | Maze_s_End `claude_s6_gi5` T5 | Sylvan Scrying paid with Baldur's Gate + Sea Gate (P) vs Simic Guildgate + Thran Portal (H, 1 life) | land Gruul Guildgate + Maze's End activated twice: walk fails, "recorded plan ... no longer enumerated" | the objects existed; the turn split at the tutor's resolution, and `need=` carries no generic | other: known rest across a commit (census 0a) | yes, necessary |
| 2 | Mirrorwing_Dragon `claude_s6_gi5` T4 | land Mountain + Fists of Flame paid with Mountain + Gruul Turf (P) vs Sandstone Needle RR (H) | Gold Rush {1}{G}, IN HAND at the first commit: no G left | Fists of Flame draws between the two commits | **2** (hold for a hand card after a draw) | yes, necessary |
| 3 | Unpredictable_Cyclone `claude_s8_gi7` T4 | Seething Song {2}{R} paid with Island, Island, Mountain (P) vs Mountain, Mountain, Island (H) | cycling Curator of Mysteries {U} (in hand). Without it the line falls apart: H wins T5, P does not win | no hidden event; the viewer commits a cycle as a line of its own, so it cannot be queued with the casts | other: known rest across a commit (census 0a) | yes, necessary |
| 4 | Wellwisher_Elves `claude_s4_gi3` T3 | Priest of Titania + Imperious Perfect: P taps Llanowar Elves vs H taps Elvish Archdruid | the attack with Llanowar Elves (3 damage; opp 20 vs 17 at T4) | combat comes after the commit; the queue cannot state an attacker | other: attack | yes, necessary |
| 5 | Boars `claude_s8_gi7` T3 | Raggadragga paid with Zhur-Taa Druid (P, pings 1) vs Birds of Paradise (H) | Zhur-Taa Druid's attack (opp 19 vs 16 at T4) | as 4 | other: attack | no (the recording-time engine paid with the Bird) |
| - | Prevent_Damage `claude_s11_gi10` T5 | Rhox Faithmender: H taps four pain sources on purpose (Tamanoa / Vito triggers); P pays without pain | no step lost; the payment's own value: opp 3 vs 6, our life 19 vs 16 at T6 | none: the value is in the payment itself | other: payment value (3a manual-tap territory) | yes, necessary |
| - | NivMizzetCombo `claude_s6_gi5` T3 (resource) | Izzet Signet: P spends Saprazzan Skerry's last counter (sacrificed) vs H's Spirebluff Canal + Izzet Signet | T4's recorded line (Niv-Mizzet, Brainstorm, Generator Servant) is no longer payable (walked to game end) | the next turn | other: cross-turn resource | yes, necessary |
| x | Stompy_Surprise `v1-arborelf-worldspine4/claude_s11_gi10` T6 | Turntimber Symbiosis: P also taps Wirewood Lodge (an over-tap) | the recorded later step, "Wirewood Lodge (other)", was a NO-OP in H (board identical before and after), so nothing is lost; the walk fails only because the Lodge is tapped | n/a | not a strand. P's extra tap is a wasted source, noted for the payer | no |

Of the other four resource turns, two are Fungus `candidate-b-2026-09/claude_s8_gi7` T4/T5 (Peat Bog depleted) and two
are Five_Colour `claude_s6_gi5` T5 and `claude_s13_gi12` T4 (a fetch cracked). All four reach the same game outcome
when walked to the end.

### Strands by class (the task's classes)

| class | turns exposed (census) | P strands |
|---|---|---|
| (1) object did not exist yet but was KNOWN (cast then activate, token, named tutor, graveyard return, buyback, known top) | 128 | **0** |
| (2) card already in hand, cast after a draw / reveal | 115 | **1** (Mirrorwing Gold Rush) |
| (3) card drawn from the unknown deck | 130 | **0** |
| other: known rest that existed, across a commit the viewer forces (census 0a/0b) | 105 + 10 | **2** (Maze's End, Curator cycle) |
| other: attack by a creature the payment tapped | not in the census (combat) | **2** (Llanowar Elves, Zhur-Taa Druid) |
| other: payment value / next-turn resource | - | 2 value losses, no step stranded this turn |

Per deck: `logs/partial-line/tables.md` has refs, paid turns, turns tested, P paid differently, each verdict, turns with
2+ paid commits, and turns exposed per class. Decks with any non-`same` turn:

| deck | tested | P paid differently | strand (hand-read) | resource | cost | better |
|---|---|---|---|---|---|---|
| Boars | 42 | 2 | 1 (attack) | 0 | 0 | 0 |
| Five_Colour | 13 | 2 | 0 | 2 | 0 | 0 |
| Fungus | 133 | 2 | 0 | 2 | 0 | 0 |
| Maze_s_End | 49 | 9 | 1 | 0 | 0 | 0 |
| Mirrorwing_Dragon | 93 | 7 | 1 | 0 | 0 | 1 |
| NivMizzetCombo | 46 | 1 | 0 (next-turn resource) | 1 | 0 | 0 |
| Prevent_Damage | 50 | 1 | 0 (payment value) | 0 | 0 | 0 |
| Soldiers | 121 | 3 | 0 | 0 | 3 | 0 |
| Stompy_Surprise | 51 | 5 | 0 (no-op step) | 0 | 0 | 1 |
| Unpredictable_Cyclone | 56 | 1 | 1 | 0 | 0 | 0 |
| Wellwisher_Elves | 42 | 1 | 1 (attack) | 0 | 0 | 0 |

The other 70 deck folders: every tested turn is `same`.

### Manual taps: necessary vs unnecessary (13 turns)

| file / turn | taps | P without them | verdict |
|---|---|---|---|
| Maze_s_End `claude_s6_gi5` T5 | Simic Guildgate, Thran Portal | strands Maze's End x2 | necessary |
| Mirrorwing_Dragon `claude_s6_gi5` T4 | Sandstone Needle | strands Gold Rush | necessary |
| Unpredictable_Cyclone `claude_s8_gi7` T4 | Mountain, Mountain, Island | strands the Curator cycle; game not won | necessary |
| Wellwisher_Elves `claude_s4_gi3` T3 | Elvish Archdruid | loses the Llanowar Elves attack | necessary |
| Prevent_Damage `claude_s11_gi10` T5 | Reflecting Pool, Grand Coliseum, Brushland x2 | loses the pain-trigger drain (3 damage) | necessary |
| NivMizzetCombo `claude_s6_gi5` T3 | Spirebluff Canal, Izzet Signet | spends Saprazzan Skerry; T4's line unpayable | necessary |
| Eldrazi_Displacer_Flicker `claude_s6_gi5` T4 | (tap=) | different sources, every step realised | unnecessary |
| Boars `claude_s7_gi6` T3 | (tap=) | different sources, every step realised | unnecessary |
| Accomplished_Alchemist `claude_s12345681_gi12345680` T3 | Forest, Forest, Arbor Elf | identical payment | unnecessary |
| Keep_Mana `claude_s11_gi10` T5 | (tap=) | identical payment | unnecessary |
| Wellwisher_Elves `claude_s1_gi0` T3 | (tap=) | identical payment | unnecessary |
| Spirits `claude_s9_gi8` T4 | (tap=) | identical payment | unnecessary |
| Extra_Turns `claude_s2_gi1` T7 | (tap=) | identical payment | unnecessary |

**6 necessary, 7 unnecessary.** For 5 of the 7 unnecessary taps the engine taps exactly the same sources itself. What
the necessary taps protect:

- 3 protect a known rest: 2 that already existed, and 1 hand card after a draw;
- 1 protects an attack;
- 1 is a payment chosen for its own value (the USER's 3a ruling, "use the manual tap", already covers it);
- 1 protects a non-renewable source for the next turn.

### `need=` (P0)

All 37 turns that carry `need=` are `same` without it, so `need=` is not load-bearing anywhere in the references.

## What it implies for the design's cases

1. **Most worth building first: the engine half of case 1, sending the queued remainder as a real rest across a
   commit, read by the line payer's demand.** Of the 5 strands, 3 lost a step whose object was known and present when
   the stranding payment was made (rows 1-3), and the cases split as follows:
   - Two (rows 1 and 3) are not about tutors or not-yet-existing objects at all. The rest was simply not transmitted:
     the viewer forced a commit boundary (a tutor's resolution, a cycle that commits alone), and `need=` carries only
     non-generic pips. Maze's End's `{3}` produced no `need=` at all, and the cycle could not be queued.
   - The third (row 2) is case 2.

   One mechanism covers all three: a stated known rest fed to `MTG_LINE_PAYER_DEMAND` / `ONECAST`. That is NC-safe by
   construction, since everything in it was known at the payment. The viewer half adds three things:
   - queue entries for not-yet-existing known objects (tutor target, the new permanent's ability, a token);
   - a cycle / dig that can sit in the queue as part of the rest;
   - the rest sent after a tutor's resolution.

   The data gives no strand that needs the not-yet-existing entries (class 1: 128 exposed turns, 0 strands). They are
   still the expressiveness the USER asked for, and they ride on the same engine change.
2. **Case 2 (hold for a hand card after a draw): one real instance, Mirrorwing Gold Rush.** The human held {G} across
   Fists of Flame's draws with a manual tap. With the USER's "without the hold idea first" ruling, the case-1 rest
   covers it only if the human queues the cast behind the draw. The search-informed demand (case 3's mechanism) would
   have to propose it otherwise. 115 turns are exposed and 1 strands, so it is real but rare.
3. **Case 3 (unknown draw): 130 exposed turns, 0 strands.** This matches the NC guard-lifted A/B, which found nothing to
   recover. The references give no evidence that the search-informed demands are needed for the viewer yet. Build it
   last, or for 1v1 / NC search, where the step-1c census found real restarts past hidden events.
4. **Not in the design: attacks.** 2 of 5 strands are a creature tapped for mana in main 1 that the human then attacked
   with: Llanowar Elves, where Elvish Archdruid was available, and Zhur-Taa Druid, where Birds of Paradise was available.
   The viewer's queue cannot state attackers, and the segment payer does not know combat follows. Two remedies would
   cover it: an attacker entry in the stated rest, or treating "an untapped creature that can attack this turn" as
   demand where an equal source exists. This is a design question for the USER, not something I changed.
5. Two payment-value cases need no new mechanism. Pain-land triggers and saving a storage land for the next turn are
   what a manual tap is for, per the USER's 3a ruling.

## Files

Scripts:
- `logs/partial-line/measure.py`: the arms, as one pooled `(reference, turn)` queue. It imports the checker's walk and
  splices a frame hook into an in-memory copy.
- `analyze.py`: the verdicts.
- `census.py`: exposure.
- `tables.py`: the per-deck table.
- `dump_case.py`: per-case frames.
- `run_to_end.py`: resource cases walked to the game end.

Outputs:
- `tables.md`, `cases.txt` (every non-`same` turn, H vs P per frame), `analyze.txt`, `census-summary.txt`.
- Raw per-walk records (53 MB), `judged.json` and `census.json` are in `build/scratch/partial-line/` (regenerable).

Reproduce:

```
MTG_BIN=<Release mtg> python3 logs/partial-line/measure.py --out <x>.jsonl
MTG_BIN=<Release mtg> python3 logs/partial-line/measure.py --out <x>.jsonl --redo-modes
python3 logs/partial-line/analyze.py <x>.jsonl --json judged.json
python3 logs/partial-line/census.py --json census.json
```
