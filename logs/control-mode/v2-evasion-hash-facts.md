# What a cards.json evasion-param addition changes (facts for the open USER question)

2026-12-02, branch `feature/control-mode` at `e1873680c`, read from the code (no run). Question: should the missing
evasion (census `.claude/worktrees/ctrl-blocking/logs/ctrl-blocking-evasion-census.txt`: HIGH 6 decks, MED 16) be
modelled as new params in `src/cards/data/cards.json`? Nothing here decides it.

## Short answer

* **No artifact or gate in the repo is keyed on the raw cards.json hash.** Keep tables, keep-gen journals, regression
  GT and value-leaf freezes are keyed on **play** (per-game decision-stream digests). A param that goldfish never reads
  only re-stamps the hashes; nothing has to be regenerated or re-accepted, **provided smoke + regression show 0 play
  changes**.
* **"Goldfish never reads it" is not quite automatic.** The loader keeps about 6 fail-toward-reader WHITELISTS of raw
  param keys: fold and prune premises in which any key not on the list marks the card a "reader". A new key on an
  audited card turns that fold off for every state holding the card. The fold is sound, so the result at unlimited
  budget is the same, but a budgeted search can spend differently and a digest can move. Only smoke and regression can
  tell. If a deck moves, it is a play change (GT accept, and the deck's keep-gen battery digest moves too).
* **The control replay cache is the real cost, and only if the timing is wrong.** Cells are stamped with `HEAD:src`
  (cards.json is under `src/`) and the freeze pins a cards.json copy. The v2 cache starts EMPTY anyway (new src tree:
  blocking + re-ranking), so a cards.json change made BEFORE the v2 freeze costs the cache nothing. Made AFTER it, the
  change forces a v3 refresh: a new baseline (~0.6 core-h), new EE control games (~4 core-h) and the whole replay again
  (~100-250 core-h). That is why the full v2 replay waits on this answer.

## Consumer by consumer

| consumer | keyed on | does an unread param invalidate it? | what to redo |
|---|---|---|---|
| `CardDatabase::DefHash` (per card; FNV over the entry minus `name`, `oracle_text`) | raw JSON | changes for the edited cards | nothing by itself. Read only by keep-gen's change-detection carry (`ExhaustiveKeep.cpp` ~1453 / ~1637), and only when the play digest has ALREADY changed: it narrows the carry to the cards whose defs moved |
| `CardDefinition::behaviour_identity` (same digest; a Gate keeps its name) | raw JSON | changes for the edited cards | it is a FOLD key (FOLD_XNAME hand-card hash, equip-copy fold, LandSearch / RevelationPackages, Blood Sun land identity). It only matters when the card had an identity TWIN. Twins among the census cards: **Rancor = Audacity, Armadillo Cloak = Unflinching Courage, Lord of Atlantis = Master of the Pearl Trident**. Give each pair the same edit and the folds stand |
| raw-key whitelists in `CardDatabase.cpp`: BpPut inert-land reader (~l.82), Overlord upkeep fold (`kAuditedParams` ~278, `kDrawbackParams`), hand audit (`kHandAuditedParams` ~352), seq-walk (`kWalkMechanismParams` / `kWalkInertParams` ~449), inert-fodder prune (`kInertParams` / `kOutletManaParams` / `kBoardParams` / `kDeckParams` ~514), Blood Sun land classification (`LandAbilityClasses.h`; a LAND with an unclassified key is refused by a Blood Sun list) | raw key NAMES (and some keyword lists) | **can change play**: a new key fails toward "reader" and disables that fold or prune for the card | run smoke + regression at `MTG_PGO=0`. If 0 play changes, nothing. If a deck moves, find which premise flipped. Then either accept it as a play change or add the key to that whitelist. **Caution:** "no reader" is only true while `ctrl_block == 0`. Under blocking, evasion makes an inert-fodder creature NOT inert, so a whitelist entry needs a ctrl_block-aware premise, not a bare list entry. `Rogue's Passage` is a land: a new key on it would hit the Blood Sun classification. The existing `tap_target_pump_grants_unblockable` is already listed there |
| play digest / play identity (`RolloutConfigDigest`: a fixed 64-game goldfish battery per deck at the gen config) | behaviour | no, unless play moves | keep-gen resume gate (`PlayIdentityAllows`) and carry: an unchanged digest reuses the whole prior pool. The commit hash is a fallback only when a side has no digest |
| keep tables (shipped `.keepmodel.exhaustive.profile.json.gz`, binary cache `~/.cache/mtg/keeptable`) | `play_digest` / `commit` are recorded, NOT gated at load; the binary cache keys on the profile file | no | nothing. A regen after a real play change is the USER's call (mulligan-profile Rule 0) |
| keep-gen journals (`mullgen.sh`) | R / K / depth / budget / bucket_fp / deck_fp / **play_digest** | no, unless play moves | nothing |
| `MTG_ENGINE_FP` (`cmake/EngineFingerprint.cmake`) | `.h/.cpp` under `src/` only; card data deliberately excluded | no | nothing |
| value sidecars (`<deck>.value.json`) | presence-gated at load; no stamp is checked | no | nothing |
| value-leaf generation freeze (`valueleaf.sh`) | `HEAD:src` (moves), with a play-fingerprint fallback (smoke-fold digests + a 24-game per-deck probe) that ACCEPTS a play-neutral src move | moves the src stamp; accepted if play is unchanged | nothing if smoke shows 0 play changes. No VL run is in flight on this branch |
| regression GT / `gt_logs/*.wins` | per-game `<gi> <win_turn> <digest>` | no, unless play moves | nothing to accept if smoke / regression are byte-identical; otherwise a normal GT accept |
| batch per-game persistence (`mtg --batch` resume) | the exe + cards.json files are identity files | a changed cards.json disables RESUMING an in-flight batch | only an interrupted batch |
| control replay: baseline tables + cell stamp (`CELL_STAMP_KEYS`: decklist sha, artifacts, `src_tree`, ...) and the freeze (`freeze.json`: binary sha + cards.json sha + heuristic_defaults sha) | `HEAD:src` + frozen cards.json copy | **yes**: every cell and the baseline go stale | before the v2 freeze: nothing (the v2 cache is empty). After it: `refresh` to a new version, a new baseline, new EE control games, the full replay. The v1 cache (`logs/control-mode/mapping/`, `fc188e216e2a`) is untouched either way: it is a closed version |
| push queue (`scripts/push_queue.py`) | `src/` is a GATED prefix | a cards.json edit is a gated push | on the SHARED branch it goes through the queue with rebuild + smoke. `feature/control-mode` is not shared |

## Is there a mechanism to exclude params from the hash, and would routing evasion through it be sound?

* **There is none for params.** `DefHash` and `behaviour_identity` drop exactly `name` and `oracle_text` (a Gate keeps
  its `name`). Nothing else excludes keys. The `[bracket note]` text lives in `oracle_text` because the engine never
  reads it.
* **Adding one would be unsound for `behaviour_identity`.** Its own comment names the failure: "omitting a relevant
  key ... licenses a wrong collapse". Under `ctrl_block` an evasion key IS read, so two cards that differ only in
  evasion would fold as one in a blocking replay. For `DefHash` an exclusion would be harmless (keep-gen is goldfish)
  but it buys nothing, because the play digest already decides reuse.
* **It would not help the whitelists either.** They test key NAMES, not the hash.
* **The only real "around the hash" route** is a separate control-mode evasion table outside cards.json, read only by
  `Blocking.cpp` (name-keyed, e.g. `src/ai/data/ctrl_evasion.json`). Goldfish stays byte-identical by construction, and
  DefHash, identities and whitelists are untouched. Costs:
  * card behaviour splits across two files, against the "card behaviour is params" convention;
  * the same wrong-collapse risk inside blocking replays for any identity twin (the three pairs above, if edited
    differently);
  * it still moves `HEAD:src`. So the timing point about the control cache does not change.

## The six existing params no combat code reads, and what wiring them covers (no cards.json change)

`Blocking.cpp` reads only printed keywords (`HasKeyword` Flying / Reach / Menace / Trample / Islandwalk / Swampwalk)
and `protection_from_everything`. Six existing params already carry evasion and are read by nothing in combat:

| param | cards (gauntlet use) | census coverage | wiring needed (src only) |
|---|---|---|---|
| `tap_target_pump_grants_unblockable` | Merfolk Sovereign x4 + Rogue's Passage x3 (Merfolk Turns); The Black Gate (Maze's End, inert: no creatures) | **Merfolk Turns, HIGH: fully** | a "can't be blocked this turn" bit on the target at resolution (none exists today), read in `Unblockable()`. **Also:** `MerfolkTurnsProvider` folds away the Sovereign's target choice and prunes Rogue's Passage on the premise "the passive opponent never blocks" (`DecisionProviders.cpp` ~1307-1325), so those prunes must not apply when `ctrl_block != 0` |
| `AuraColorBonus::unblockable` | Steel of the Godhead x1 (Bruna; blue host) | Bruna, MED: partly. **Not in the census:** the census missed this card | read in `Unblockable()` like `CreatureHasLifelink` reads the lifelink half (host colour test) |
| `cast_trigger_team_pump_trample` | Decimator of the Provinces x4 (Boars) | Boars, MED: partly (End-Raze Forerunners' ETB team trample needs data) | an until-end-of-turn trample bit per permanent (none exists; the pump only adds `temp_power_bonus`), read in `HasTrample()` |
| `cast_trigger_untap_pump_grants_trample` | Raggadragga x3 (Boars) | Boars, partly | same bit |
| `tap_target_pump_grants_trample` | Kessig Wolf Run (in NO current gauntlet deck) | none | same bit |
| `creature_count_anthem_keywords` "Trample" | Jetmir x1 (Shadowborn) | Shadowborn, LOW | `HasTrample()` asks the existing tier function (`SpellEffects.h` ~9602) |

Coverage: 1 of 6 HIGH decks fully (Merfolk Turns) and parts of 2 MED decks (Boars, Bruna) plus one LOW. That is 5 of
the 51 distinct census cards, plus Steel of the Godhead. **The other 46 need new card data:** 13 HIGH-deck cards
(the Auras package, Chariot / Nylea / Surrak, Serpent of Yawning Depths, the two Sliver flying lords, Hunted Phantasm),
28 MED and 5 LOW.

The new per-permanent state (an until-end-of-turn trample or unblockable bit) is a `GameState` change. Goldfish never
sets it, so a state hash that folds the field is byte-identical while it is 0. That is a smoke check, as for the
blocking steps (255/255, 0 play changes).

## Recommendation (the USER decides; no default is taken on cards.json)

1. **Decide before the v2 freeze.** Afterwards the same change costs a full replay refresh.
2. **Wire the six existing params now. They are src-only, stay inside the control-mode branch's scope, and cards.json
   is untouched.** This covers Merfolk Turns (HIGH) and parts of Boars, Bruna and Shadowborn. It also includes gating the
   Merfolk Turns "never blocks" prunes on `ctrl_block`. Validate as the blocking steps were: unit tests, then smoke at
   `MTG_PGO=0` with 0 play changes.
3. **For the other 46 cards, cards.json params are the right home:** one source of truth, and the classifier and
   readers are already keyed on params. Expected cost if the smoke and regression tiers come back byte-identical:
   re-stamped hashes only, with nothing regenerated or re-accepted.
   * Give each twin pair the same edit.
   * Watch the whitelists: Rogue's Passage is a land, and the inert-fodder prune's premise is false under blocking.
   * If a deck's play moves, root-cause the flipped premise, then decide whether to accept the play change.
4. **Not recommended:** an exclusion in the identity hash (unsound under blocking), or a name-keyed side table. The side
   table is the fallback only if the USER wants the goldfish tiers untouched by construction.
