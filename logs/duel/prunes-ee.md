# prunes-ee: card roles, Parallax Wave windows, the EE cast order, re-solving after draws, and the addition forecasts

Agent "prunes-ee", 2026-12-31. Branch `wip/prunes-ee` off `origin/wip/ctl-int13i` 240fc0995b. Worktree
`.claude/worktrees/prunes-ee`. Inference only: no build and no unit-test run (per the brief); every changed translation
unit passed `g++ -fsyntax-only` with int13i-heldup's flags (`build/scratch/s10fix-prunes-ee/syntax.sh`). The parent's
combined build runs the tests.

| Task | What | Flag / default | Files |
|---|---|---|---|
| A | Duel card-roles table, ONE reader | data only (no play change) | `src/cards/data/duel_card_roles.json`, `src/ai/duel/CardRoles.{h,cpp}` |
| B | Parallax Wave own-turn windows | `MTG_EE_WAVE_WINDOWS` (heurarm `EE_WAVE_WINDOWS`), DEFAULT OFF (lossy prune) | `EnchantedEveningDuel.{h,cpp}` |
| C | EE cast order V2: Presence first | `MTG_EE_CAST_V2` (heurarm `EE_CAST_V2`), DEFAULT OFF (USER-owned order) | `DecisionProviders.{h,cpp}` (eecastorder) |
| D | Re-solve after Enchantress draws | not built: no sound reuse worth building | analysis: `logs/duel/prunes-ee/D-resolve.md` |
| E | What the addition forecasts cover | no code | explanation: `logs/duel/prunes-ee/E-addcf.md` |

Also: two heurarm slots appended (`HeuristicArm.h`), `CardRoles.cpp` + `test/unit/test_prunes_ee.cpp` added to
`CMakeLists.txt`. Tests: `test/unit/test_prunes_ee.cpp` (5 cases).

---

## A. Card classification for prune definitions

USER (item 3): *"We should probably have all cards classified with information on this to help with prune definitions."*

**Where it lives, and why there.** One shared JSON file, `src/cards/data/duel_card_roles.json`, keyed by card name, read
by one reader, `duelroles::Find(name)` (`src/ai/duel/CardRoles.h`).
* **Per card, not per deck.** The USER, 2026-12-30: *"doing it based on certain cards may be even better"*. A card's facts
  hold for every deck that runs it and every deck that faces it. A per-deck file would repeat Forest, the fetches and the
  shocks five times.
* **Not inside cards.json `parameters`.** CardDatabase's reviewed lists (`DuelAddInertFromJson`, `DuelCrossSideFromJson`)
  fail toward false on any parameter key they do not know. A new key on Presence, Exploration, Grove or O-Ring would
  silently switch off the `MTG_DUEL_FC_ADD_BLIND` fold for them, and so change play. cards.json is also rules data under
  the mtg-rules review. This table holds prune judgement, never rules: no rules code reads it.
* **Fail safe.** A card the table does not hold returns `nullptr` (UNKNOWN). A missing or malformed file leaves the table
  empty and prints `[duel-roles] ...` once. Every consumer must keep the option when it gets `nullptr`.
* **Deterministic.** The file is read once per process. Path: `MTG_DUEL_CARD_ROLES_FILE` if set, else the binary's own
  tree (`ResolveHeuristicDefaultsPath`, the heuristic_defaults.env rule). So a staged binary reads the tree it was built
  from, even with a copied cards.json beside it.

**Axes per card** (closed vocabularies; an unknown token fails the load, and a unit test checks the file's own
`vocabulary` block against the reader's tables):

| Field | Meaning | Examples |
|---|---|---|
| `roles` | what the card is for | lord, mana, draw_engine, removal, counter, lock, combo, tutor, finisher ... |
| `benefits_others` | what it gives OTHER creatures / permanents of its controller | static_pt (lords), static_evasion (islandwalk), team_mana (Priest, Archdruid), cost_reduction (World War Hulk), free_deploy (Vial, Ghalta), others_etb (Vaultborn Tyrant), shroud_grant (Grove), animate_others (Opalescence), type_grant (Evening) |
| `cost_reduction` | none / self / others | Chandra's Incinerator self; WWH, Vial others |
| `etb`, `etb_retrigger_helps_controller` | ETB value; whether a TEMPORARY exile (Wave outside the loop) returning it gives its controller the ETB again | Silvergill Adept, Hornet Queen, Terastodon, Craterhoof: true (a blink helps THEM); our O-Ring: true (re-target) |
| `dies` | dies value that an exile dodges | Worldspine Wurm tokens, Vaultborn copy |
| `evasion`, `blocker`, `pump` | combat relevance | Hornet Queen flying + deathtouch blocker; lords grant islandwalk |
| `mana`, `mana_kind` | mana per activation (-1 scales) | dorks 1, Sol Ring 2, Priest scaling, Seething Song ritual 5 |
| `combo_with`, `lock_piece` | combo / lock pieces | Wave + Opalescence; Evening + Calming Verse (a one-sided wipe of every permanent of theirs); Cyclone + creature cyclers + Eldrazi |
| `interaction[]` | kind (destroy / exile / bounce / damage / fight / minus / counter / edict / land_type / mill), targeted, mass, types hit, max, amount, timing, temporary | Terastodon: destroy, targeted, noncreature_permanent x3, etb. Remand: counter, spell, instant, temporary. Hexcatcher: counter noncreature_spell, soft (unless {1}) |
| `punishes` / `exposes` | punisher pattern pairs: what the card punishes the OTHER player for / what it exposes ITS controller to | Spreading Seas and Tide Shaper punish `forest_host_aura`; Utopia Sprawl exposes it. Price of Progress punishes `nonbasic_land`; shocks / fetches expose it. Cosi's Trickster punishes `library_shuffle`; fetches and tutors expose it. Merfolk lords punish `controls_island`; Steam Vents / Watery Grave / Island expose it. Sterling Grove punishes `targeted_removal`. Hexcatcher punishes `noncreature_spell_tapped_out`. Remand and Sink punish `expensive_spell`. Phantasmal Image exposes `dies_when_targeted` |
| `resists` | protection it has or grants | Grove shroud_others; Ulamogs indestructible; Emrakul protection_colored + uncounterable |
| `value` | context-free 0..3 importance as a permanent | 3 = lock / finisher (Opalescence, Wave, Evening, Cyclone, Eldrazi, Hoof, Hornet Queen); 2 = core engine / lord; 1 = support; 0 = spells and lands |

Coverage: all 89 distinct main-zone cards of the five decks (basics included), each checked against cards.json oracle
text and parameters. The unit test fails if a main-zone card of any small-set deck is missing.

**Shared predicate:** `duelroles::BenefitsOtherCreatures(role)`, the class behind the Wave exception (B).

**Interface for the shared duel permanent ranking** (wip/prunes-deck, Terastodon targets):
* Base key: `value` (0..3).
* The reasons: `roles`, `benefits_others`, `lock_piece`, `combo_with`, `interaction`, `punishes`.
* Board context stays the ranking's job: a lord's live team, a combo's other half on the battlefield, a land's colour
  need. Where a deck declares `DecisionProvider::ThreatTier`, those tiers stay authoritative; the table fills in for
  decks and cards that declare nothing.
* Example: with no Opalescence on our board, `Find("Parallax Wave")->value == 3` and `lock_piece` still rank it high.
  Terastodon's lands rule (USER 12-31: "destroying their lands so they cannot land Cyclone") reads the `land` role plus
  the opponent's `combo` / `lock` pieces still in hand or library.

**Follow-ups (not built):**
* A checker that lists any card in any duel deck with no roles entry. The unit test covers the small set only.
* Moving OpponentProfile's hand-coded card tests (`has_interaction`, `punishes_nonbasics`, ...) onto this table, so one
  classification feeds both.

---

## B. Parallax Wave counter windows (MTG_EE_WAVE_WINDOWS, DEFAULT OFF)

The proposal: *"use counters only in the opponent's combat, at the opponent's end step, on EE's own Wave attack, or in
response to removal of Wave; exile only creatures that matter"*. USER (item 3): *"That makes sense for most creatures. The
only case where you might wnat to remove earlier is say if the opponents creature provides some benefit to other
creatures via ETB or cost reductions. ... Otherwise this seems reasonable."*

**Where the Wave can act today (from code):**
* **The opponent's turn.** Our Wave acts only through the WP10b response menu (`EnchantedEveningDuel::DuelResponseMenu`):
  * begin combat: attack-trigger threats only (Emrakul, Ulamog);
  * after attackers: the creatures that pump the attack (lords);
  * after blockers: our threatened blockers;
  * after a cast: removal aimed at our permanents, or a pump / Aura on theirs;
  * the loop sweep, and the end step (WP9's sweep).

  The joint Wave + block search (`Blocking.cpp`) is their combat. These are already the USER's windows, so they are not
  changed.
* **Our Wave attack.** The after-blockers exile of blockers is `opresp::ActiveBlockExiles`. Not changed.
* **Our own main phase.** This is where the extra branching is. `TurnSolver` offers one activation per admitted target at
  every plan step (`FadeExileAdmittedTargets`, TurnSolver.cpp ~7295 / ~59671). The provider hook
  `FadeExileCreatureTargets` may only restrict or order, and that is where the lever acts.

**The rule (lever on), on OUR turn's main phases, for OPPOSING targets only.** A target is admitted when it:
1. benefits other creatures (`duelroles::BenefitsOtherCreatures`): a lord / evasion grant, a cost reducer, a free
   deployer, team mana, or a watcher that rewards OTHER creatures entering (Vaultborn Tyrant). `IsLordPermanent` also
   catches a Phantasmal Image copying a lord. This is the USER's exception, in either main.
2. is a mana creature (mana denial). A dork exiled on our main is missing for their whole next turn; exiled at their end
   step it is missing one turn later. This is my addition; see question Q-B1.
3. in main 1, is untapped while a creature of ours can attack this turn. Clearing a blocker before attacks is part of the
   Wave's own attack. An exile after blockers leaves the attacker blocked (CR 509.1h), so the pre-attack exile is the one
   that gets damage through.
4. is unclassified by the roles table (fail safe).

Every other opposing creature waits for the opponent-turn windows, where the menu still offers it.
* **Untouched:** our own targets (the Wave's self-blink, an animated O-Ring / Grove reset), the whole-loop sweep action,
  the idle pass, human play, and the unpruned gate.
* **Why the loop key survives:** while the loop is live the Wave targets itself under Opalescence, so the site-9 re-plan
  key that needs a non-empty admitted list is still emitted.

**Play change / prune class:** lossy prune, DEFAULT OFF. Adoption needs a held-out A/B on EE's four pairings, a d8 b0 /
DPE check that the removed lines hold no best line, and the USER's agreement (12-22 prune rule).

**Set10 instances it would change (lever on).** Own-turn main-phase Wave activations in the set10 EE traces:
* `R14__EE__MBurn__01` r3 seq 36-37: exiled both Monastery Swiftspears in main 1, with no attacker of ours. **Pruned.** EE
  keeps the counters for Burn's combat (the joint block search) or its end step.
* `R14__Stompy__EE__01` r5 seq 70: exiled Elvish Mystic, after Worldly Tutor publicly put Terastodon on top. **Admitted**
  (mana rule). Without rule 2 this line would be gone; that is why rule 2 is there.
* `R14__Merfolk__EE__02` r4 seq 53: exiled Merfolk Mistbinder (a lord). **Admitted** (exception).

**Repro for the combined build:** job `R14__EE__MBurn__01` (from `build/scratch/duel/set10/manifest.json`),
`duel.stop_after_round` = 3, with `MTG_EE_WAVE_WINDOWS=1`. Expected: no Parallax Wave activation in EE's r3 main 1 (seq
36-37 today). The Wave stays at its counters into Burn's r3 turn.

**Unit test:** `prunes-ee B` in `test/unit/test_prunes_ee.cpp`. It covers:
* lever off: every target;
* lever on, main 2: the lord plus our own target;
* main 1 with an attacker: plus every untapped opposing creature;
* main 1 with only a sick creature: same as main 2;
* the opponent's turn: untouched;
* an unclassified card and a mana creature: admitted.

---

## C. Enchanted Evening cast order: Presence first (MTG_EE_CAST_V2, DEFAULT OFF)

USER (item 2): *"I would like to see a full cast order for the deck, but yes we should play the presence first if we
can."*

**What EE runs today.** The duel default is the USER's own draft, adopted 2026-12-22 (`eecastorder::Table()`,
DecisionProviders.cpp; `duel::SideConfig::ee_cast_draft`). It is already a full list, one item per position. In it,
Enchantress's Presence is at position 3, behind only Idyllic Tutor, and Idyllic Tutor draws nothing itself. So "Presence
first" is nearly the current behaviour already. V2 makes it literal and changes nothing else.

**The V2 order: a USER review item.** One item per position, every nonland card of the list, plus the two abilities.

| Pos | Item | Reason |
|---|---|---|
| 1 | Land drop | Not a rank: the engine plays the plan's land before every cast, so every cast has the most mana. Holding a land stays searched. |
| 2 | **Enchantress's Presence** (range) | Every later enchantment cast this turn draws a card, Auras included. Its range falls behind Sprawl / Growth / Exploration only when the line cannot pay for Presence first ("if we can"). |
| 3 | **Idyllic Tutor** (range) | A sorcery, so it draws nothing itself: after Presence. It finds the missing piece early enough to cast it this turn, and that cast draws off Presence. Same range. |
| 4 | Utopia Sprawl | 1 mana; draws; adds a mana for the rest of the turn, and its chosen colour can be the W the lock pieces need. |
| 5 | Wild Growth | Same as Sprawl, but G only, so after it. |
| 6 | Exploration | Draws; its extra land drop matters only with a second land in hand. |
| 7 | Sterling Grove (cast) | Draws; its shroud then covers every enchantment cast after it (O-Ring, Wave, Evening, Opalescence) against targeted answers. |
| 8 | Sterling Grove: tutor (an already-out Grove's lead activation) | Puts the missing piece on top just before the casts that draw it. |
| 9 | Oblivion Ring | Removal before the lock pieces, while the target is still the threat; draws. |
| 10 | Parallax Wave (cast) | Protection and removal before the combo pieces land; draws. |
| 11 | Enchanted Evening | Makes every opposing permanent an enchantment for the two cards after it. |
| 12 | Force of Vigor (hard cast) | After Evening it can take ANY two of their permanents. |
| 13 | Calming Verse | After Evening, a one-sided wipe of their whole board. USER 11-29: "always cast with all of our lands tapped". |
| 14 | Opalescence | Last: it completes the lock; with Evening every land is a 0/0 and dies. |
| 15 | Parallax Wave: exile | A label: every Wave activation trails every cast. |

**Diff against the current (USER 12-22) draft:**
```
- 2  Idyllic Tutor           (range 20 -> 44, 54, 64)
- 3  Enchantress's Presence  (range 30 -> 46, 56, 66)
+ 2  Enchantress's Presence  (range 20 -> 44, 54, 64)
+ 3  Idyllic Tutor           (range 30 -> 46, 56, 66)
  4-15 unchanged
```
The rungs are re-paired so that Presence still comes before the Tutor when both fall back behind the mana enchantments.

**Lever.** `MTG_EE_CAST_V2=1` (per job: heurarm `EE_CAST_V2`). It needs the duel draft (`ee_cast: "draft"`, the duel
default). Off, the draft is byte-identical to today. Cast order is USER-owned, so it stays OFF until the USER approves.
The unit test `prunes-ee C` checks, under both tables, that every nonland card has a unique position.

---

## D. Re-solving after Enchantress draws

USER (item 2): *"It's kind of messy we end up re-solving so much. We might want to only consider cases that diverge
because of the draw somehow. I'm not sure if that is worth it, but it feels like we are redoing a lot of the same work."*

Full analysis with code refs: `logs/duel/prunes-ee/D-resolve.md`.

**What happens at a draw (code):**
* All of a plan's Presence draws are batched into ONE breakpoint after its casts (`MTG_EXEC_PUT_DEFERRED`,
  AIEngine.cpp:11207).
* At that breakpoint the executor runs one search on one sampled world (AIEngine.cpp:8733-8752). Then the phase loop sees
  the unknown draw and re-enters (GameEngine.cpp:1817-1881), which runs a full 8-world vote with fresh budgets.
* Every world's library is re-sampled after the draw, and the caches are wiped on every world switch (DuelRunner.cpp:4689).
* Inside one world's lookahead, "search only continuations that use the new card" already exists and is ON by default:
  `MTG_BP_NEW_ONLY`, TurnSolver.cpp:7099-7186.

**Numbers (12 set10 EE turns with mid-turn draws):**
* Post-draw searches are 45-48% of those turns' search units.
* But 90.6% of those turns' CPU is the forecast counterfactual games (40.4M of 44.6M CPU-ms). Those games are cached by
  the set of added permanents for the whole half-turn, so the searches after a draw reuse them already.
* So the search redo is about 4% of an EE draw turn's CPU. That is the ceiling on what any search reuse could save.

**Verdict: no sound reuse is worth building. Not built.**
* **Carry the transposition table / plan caches across the draw, keyed on the hidden cards a line read.** Sound, but about
  0 hits: every world is re-sampled, and every line reads the library (next turn's draw, the rollouts).
* **Keep each world's old library order minus the drawn card.** Hits only in the ~6% of worlds whose sampled draw was the
  real card (~0.4% for two draws). It is itself a play change, and saves under 0.3% of CPU.
* **Search only the new-card lines and keep the old scores.** LOSSY:
  * the old scores came from different samples;
  * the hand now holds the new card, which the leaf and playout see;
  * seeing a card can rightly change what to do with the old cards (R14__Stompy__EE__01 r6: Force of Vigor drawn, hold it
    or remove now).

  That is a loss a non-clairvoyant player would notice, which the USER rules a defect.
* **Presence first (C)** does not reduce the number of breakpoints: there is already one per plan section. It only draws
  more cards in that section, which is the play reason to do it.

**Where the cost really is:** the addition-forecast games (90%), and 8 full own-world searches per vote even when the
menu is trivial. R14__EE__Cyclone__02 r5 spent ~720k units on 8 budget-exhausted searches that all agreed on one
candidate.
* The USER-approved super-majority shortcut and adaptive K (items 13/14) address the second.
* A one-candidate vote is also a candidate SOUND fold (no choice, no search). Whether the logged "cands 1" includes the
  idle pass needs checking first. Not built: it lives in the shared vote code, outside this group's files.

**One small optional change (a play change, not a reuse; not built):** in duel mode, drop the executor's one-world
breakpoint search and request the phase re-entry, which runs the 8-world vote anyway.
* It removes a decision made on ONE sample from the real game, against the USER's K-sample ruling. Example:
  R14__Merfolk__EE__02 r4, where the single-world pick could not be paid and the vote re-decided the same cast.
* It saves ~1.5-2% of draw-turn search units and under 1% of CPU.
* About 40 lines in 4 files plus a unit test; the spec is in D-resolve.md section 4. A parent / USER call.

---

## E. For the USER: what the addition-counterfactual forecast games cover (item 1)

USER: *"I'm not entirely sure how this impacts things, so it is difficult to rule fully. The problem is that they might
not impact this turn, but would in a future turn?"*

Full explanation, matrix and code refs: `logs/duel/prunes-ee/E-addcf.md`.

**You are right, and the proposed fold would miss exactly that case.**

**What a forecast is.**
* Before each of our real turns, a copy of the opponent's own engine plays the opponent's next **three** turns
  (`develop_turns = 3`), over K=8 worlds, at its forecast settings.
* **Our side does nothing inside the forecast.** Our turns are played in our own search, which reads round k of the
  forecast each time its lookahead crosses into the opponent's turn. From that round it takes: our life loss, what the
  opponent did to our permanents (removal), its developed board, its attackers and its spells. Our lookahead then replays
  the combat on the real board.

**The addition counterfactual (`MTG_DUEL_FC_ADD_CF`, default ON).**
* A lookahead line that ADDED one of our noncreature, nontoken, non-Aura permanents reads a forecast replayed with that
  permanent on the board, from the round it entered to the end of round 3. So the opponent's own engine can answer it:
  Terastodon it, bounce it, Ulamog it, or play around it.
* An addition that matters only on the opponent's **second or third** turn IS seen.
* The opponent's search inside the forecast also looks past the turn it is playing. It can hold Terastodon for the
  enchantment it wants, or keep elves home in front of a Wave. So "does not touch the opponent's turn" is the wrong test
  for a fold.
* Past round 3, no forecast is read at all, with or without a fold.

**What already folds soundly.** `MTG_DUEL_FC_ADD_BLIND` (default ON) drops an addition the opponent provably cannot see:
a vanilla projection, plus an opponent list entirely on the reviewed blind list with no type-static source on its board.

**Which EE cards are additions:** Enchanted Evening, Opalescence, Parallax Wave, Oblivion Ring, Sterling Grove,
Enchantress's Presence and Exploration.
* Utopia Sprawl and Wild Growth are Auras, so the code never makes a game for them (already "one game").
* Calming Verse, Force of Vigor and Idyllic Tutor are never permanents.

**Who can read what, on any forecast round:**

| Addition | Stompy | Merfolk | Cyclone | Midrange Burn |
|---|---|---|---|---|
| Enchanted Evening | Terastodon target | Sink into Stupor target | Ulamog target | reads (cross-side; with Opalescence every land dies) |
| Opalescence | our enchantments become creatures: blockers, Altisaur fights, no longer Tera targets | animated blockers, Image copies, Sink | Toxic Deluge, Ulamog | animated enchantments become burn targets |
| Parallax Wave | Stompy holds dorks / tutors in front of it; Tera target | defender model; Sink's top target | exiles Emrakul (pro-colored SPELLS only); Ulamog | Swiftspear attacks change |
| Oblivion Ring | Terastodon | Sink | Ulamog | blind (folded today) |
| Sterling Grove | Terastodon | Sink | Ulamog | blind (folded today) |
| Enchantress's Presence | Terastodon | Sink | Ulamog | blind (folded today) |
| Exploration | Terastodon | Sink | Ulamog | blind (folded today) |
| Sprawl / Wild Growth (not additions) | would be read: Tera on the Aura or its host | would be read: Spreading Seas / Tide Shaper islandize the Sprawl's Forest | Ulamog | blind |

**Recommendation.**
* Do not adopt item 1 as proposed. Against Burn the four engine additions are already folded soundly. Against Stompy,
  Merfolk and Cyclone each has a real reader (Terastodon, Sink into Stupor, both Ulamogs), so folding Grove, Presence,
  Exploration or O-Ring into one game there is a **lossy** prune. It would miss "Natural Order -> Terastodon kills our
  Presence on their turn 2", "Merfolk bounces our Grove" and "Ulamog exiles our Exploration".
* Additions that could share one game, with their risk:
  * **Burn:** O-Ring, Grove, Presence and Exploration already share one game. No risk: proven blind.
  * **Stompy / Merfolk:** an addition covered by OUR OWN Sterling Grove (shroud blocks Terastodon's and Sink's targeting)
    might share one game. Risk: Terastodon can still target the Grove itself, and the model's Grove shroud does not
    reach start-of-turn enchantments (gap G3). Not proven sound; it needs a code review before it could be called sound.
  * **Cyclone:** none. The Ulamogs' cast triggers target any permanent, and Grove's shroud stops them only for covered
    enchantments, with the same G3 caveat.
* Cost options that drop nothing: the two budget re-prices (`MTG_DUEL_FC_ADD_CF_CHARGE`, `MTG_DUEL_FC_ADD_CF_AFFORD`;
  default OFF, your call after an A/B), and a prefix-resume reuse of the forecast game (not built).

**Model gaps found while answering (not fixed; for a later group):**
* **G1:** a Sprawl / Wild Growth cast in the line is invisible to the opponent's forecast. Merfolk's Spreading Seas and
  Stompy's Terastodon care about it.
* **G2:** a card exiled by an O-Ring we added is not linked to that O-Ring in the addition game. Fairly sure; to confirm.
* **G3:** a newly added Grove does not shroud the enchantments already on the board in the opponent's game.
* **G4:** an addition from our NEXT turn is dated to round 1 when read at round 3.

---

## USER questions (each with the default taken)

1. **Q-C (cast order, USER-owned):** approve the V2 order above (Presence 2, Idyllic Tutor 3, the rest of your 12-22
   draft unchanged)? Default: built behind `MTG_EE_CAST_V2`, OFF; your 12-22 draft stays live until you answer.
2. **Q-B1 (Wave windows, mana creatures):** your exception names creatures that benefit others "via ETB or cost
   reductions". I also admit opposing MANA creatures on our main phase, as mana denial. A dork exiled on our turn is
   missing for their whole next turn; at their end step it would be missing one turn later. Example: R14__Stompy__EE__01
   r5 seq 70 exiled Elvish Mystic just after Worldly Tutor publicly put Terastodon on top. Keep mana creatures in the
   exception? Default: yes, the less lossy reading.
3. **Q-B2 (Wave windows, "via ETB"):** I read "provides some benefit to other creatures via ETB" as a creature that
   rewards OTHER creatures entering (Vaultborn Tyrant: draw + 3 life per power-4+ entry), which is admitted. I did NOT
   include a one-shot ETB team pump (Craterhoof): its pump has resolved by the time we can target it, and a temporary
   Wave exile would return it with the ETB again. Is that your meaning? Default: as described.
4. **Q-E (item 1):** with the explanation above, the proposed fold has no sound part beyond what ships. Build the lossy
   per-opponent fold (default OFF, A/B'd) or drop it? Default: dropped. The re-prices that drop nothing come first.
5. **Q-D (optional play change):** replace the executor's one-world breakpoint search with the 8-world re-entry vote in
   duels (a small play change, ~1-2% of draw-turn search, removes a one-sample decision)? Default: not built.
