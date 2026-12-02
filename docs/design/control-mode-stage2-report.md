# Control-scoring mode, stage 2: the control score as a REPORT (build design)

Status (2026-11-28): the scoring library, the card classifier, the engine's `[ctrl-sched]` log (cm-sched,
`9f3fbcd96`, `docs/design/control-inject-harness.md` section 11), the PREFIX-REPLAY DRIVER
`scripts/control_replay.py` and the `deck_compare.py` control guard are BUILT (section 13 has the driver as built,
its mapping choices and how to run it). Nothing has been replayed at scale: the 40-seed baseline and the pooled
replay batch are planned, not launched. (Written 2026-11-27 as a design; the original status line said the engine
side and the driver were not built.) Parent design:
`docs/design/control-scoring-mode.md` (the "parent doc" below; its section numbers are written as §n).
The harness grammar this design uses is the PROTOTYPE's (`src/core/ControlInject.h`,
`scripts/control_inject_probe.py`). Every place that needs the stage-1 extension (cm-engine, to be documented in
`docs/design/control-inject-harness.md`) is marked **[EXT]**.

**Summary.**
* **Built:** `scripts/control_score.py` (the objective of §4: per-pair E, the two-level equal-weight mean,
  `P_g(W)`, `LB(t)`, the race-win share with and without each effect kind, and the horizon and censoring rules of
  Q5), `test/control_score_test.py` (`python3 test/control_score_test.py`, 69 checks, all pass), and
  `scripts/control_card_class.py` (which cards are control-based, derived from `cards.json`; section 2).
* **Stage 2 needs no search change.** The engine gets one executor-side log line, off unless a job asks for it.
  Python turns the log into effect schedules. ONE pooled batch replays each distinct schedule prefix through
  the gauntlet's fixed baseline seeds, and the library scores the pairs.
* **Pairing:** every `goldfish: true` suite deck at equal weight. Each deck gets 40 fixed held-out seeds
  (8,100,001 + i): 20 on the play and 20 on the draw. Each control game consults the 20 of the OPPOSITE
  parity. This replaces `pool[seed % 50]`, which the score never reads.
* **Three findings about the parent doc** (section 10): a slip in the §4.4 arithmetic (6.0 should be 4.0); the
  claim in §3.2/§5.4 that the passive opponent draws the gauntlet's own cards in order is false; and §4.2's
  survival step is pessimistic (the "chain" form, open question S1).
* **Cost is the main risk** (section 6). One schedule key costs at most 0.92 core-hours against the full
  gauntlet at its regression shapes. Screening with the baseline, early stopping and key dedup cut that a lot.
  Before any replay, a `plan` step prints the projection.
* **Open questions S1-S8** (section 11), each with the default taken.

## 1. What stage 2 computes

For each game of a control deck: its kill round W, its effect schedule `(T_k, kind, harness spec)`, and for
every gauntlet deck d and each of d's 20 opposite-parity baseline seeds s, the gauntlet game's kill round with
each schedule prefix applied. `control_score.py` then gives:

| quantity | function | definition |
|---|---|---|
| pair score | `pair_score(w, rounds, delays, form)` | `min_k max(T_k, W - D_k)`, `D = inf` for a lock (§4.1) |
| deck score | `two_level_mean` / `score_game` | mean over d's games, then equal-weight mean over decks (§4.1) |
| partial score | `deck_partial(w, rounds, delays_per_game)` | `P_d(W)` (§4.5) |
| search bound | `lower_bound(t, rounds, delays_by_deck)` | `LB(t) = mean_d P_d(t)`; no continuation scores below it (tested) |
| race-win share | `race_win(e, K, on_the_play, h)` | `K >= E` on the play, `K > E` on the draw, `E <= H` (§4.2, §4.6) |
| horizon | `censor_w`, `delay`, `unwon_share` | Q5: W unwon -> H+1 (H = 12..15); see below |

**Horizon and censoring (Q5).** The mapping and the baseline are built at 15. A deck's horizon H defaults to 12
and may be raised to 15 (`control_max_turns`). Its control games are run at `max_turns 15` and censored at H in
Python. One run then gives the score at H and the unwon share at 12 (validation V9 checks that running at 15 does
not change any game won by round 12).
* W: no kill by H -> `H + 1`.
* `D = K' - K` from the two kill rounds measured at 15. It may be negative (a disrupted gauntlet can re-plan into
  a faster line). The `k = 0` term then wins the min, so a negative D never helps.
* A delayed game that does not kill by 15 counts as a **lock**, `D = inf` (S2). `censored="bound"` uses the lower
  bound `16 - K` instead, a pessimistic variant.
* An undisrupted baseline game that does not kill by 15 gets **no credit**, `D = 0` (S2). No delay can be measured
  against a game that never threatened us.

**Two forms** (S1). `form="prefix"` is the §4.1 formula and the default. It reproduces §4.3a exactly (3 / 4 / 6 / 9;
mixes 3.5 and 4.65) and §4.4 (7.0). `form="chain"` is the exact race once each earlier prefix's delay is allowed
to keep us alive for a later effect: `E = min_k max(max_{j<=k}(T_j - D_{j-1}), W - D_k)`. It is never above the
prefix form. On §4.3a it gives 3 / 3 / 6 / 9 (mixes 3.0 and 4.35). Both forms satisfy every property in §4.3 and
the LB bound. The test checks each form against a direct simulation of its race condition on 5,000 random pairs.

**Race-win share (§5.6).** For each pair, our side wins the race iff `K >= E` (on the play) or `K > E` (on the
draw), where K is the undisrupted kill. The library reports it for each gauntlet deck: with the full schedule,
with no control (`E = W`), and with each effect kind removed. "Without kind X" is scored from the MEASURED
replays of the filtered schedule (its own keys, section 5). It is never the full schedule's delays with terms
deleted, because the delays are joint.

## 2. The control-based classification (Q11), with the per-deck output for the USER to correct

`python3 scripts/control_card_class.py [deck ...] [--markdown | --json]`. The classifier reads each card's
effect parameters, template, types and keywords. It never uses a hand list of names. Every finding has a
**kind**, a **role** and a **source**:
* **Role.** `primary` makes the card control-based: the guard in section 7 fires on it. `incidental` is a rider
  on a card whose goldfish job is the clock: burn that may also hit a creature, a threat's cast, attack or
  combat-damage trigger, a life-gain rider, or our enchantments becoming creatures. It is listed but does not
  gate.
* **Goldfish-credited.** Worldfire's exile-everything leaves the opponent no lands, hand or creature. The
  free-turn rule credits that from the opponent's real state, and the USER kept Worldfire in goldfish, so it does
  not gate either.
* **Sources:**
  * `param:` / `template:` / `keyword:`: the implementation.
  * `deck:`: two cards' parameters in the same deck. Under Enchanted Evening an enchantment-destroy is also land
    destruction. Enchanted Evening plus Opalescence makes every land a 0/0 that dies. Opalescence plus Parallax
    Wave is the exile-for-good loop. Damage to every creature in a deck with damage reflectors (Stuffy Doll) is
    that deck's clock, so it is demoted to incidental.
  * `oracle(inert)`: ONLY for `goldfish_inert` cards, which have no effect parameter. Their printed text, before
    the engine's `[note]`, is matched against fixed clause patterns.
* **Unmodelled clauses.** A printed control clause on a card that IS cast but whose implementation does not
  model that clause (Reality Spasm's tap mode, Magma Opus's tap) is listed as information.
* **Correction channel.** A USER correction goes into the card's own parameters as `"control_kind": [...]`
  (`[]` = none), which replaces the derived findings. No card sets it yet.
* **Harness column.** `proto:` is the prototype grammar; `ext:` is **[EXT]**.

Across the whole pool, 60 of 950 cards are control-based. 36 of 67 deck folders hold at least one, so the guard
reaches about half the decks (section 7).

**Enchanted Evening** (`decks/Enchanted Evening/Enchanted Evening.cod`): 6 control-based cards / 20 copies; 1 incidental-only card / 4 copies; 11 of 18 main-board cards have no finding.

| card | n | control-based | primary kinds | incidental kinds | source | harness |
|---|---|---|---|---|---|---|
| Enchanted Evening | 4 | **yes** | land_destruction/all, lock_piece | - | `deck:static_all_permanents_enchantments + static_animate_other_nonaura_enchantments_mv` | ext:wipe:T (every land); ext:lock:T (per lock rule) |
| Calming Verse | 3 | **yes** | sweeper/enchantments, sweeper/all_permanents, land_destruction/all | - | `param:destroy_opp_enchantments_then_own_if_untapped_land`; `deck:with static_all_permanents_enchantments (Enchanted Evening)` | ext:wipe_type:T:enchantment; ext:wipe:T (every permanent, lands included) |
| Sterling Grove | 4 | no | - | lock_piece | `param:grants_other_enchantments_shroud` | - |
| Opalescence | 4 | **yes** | land_destruction/all, lock_piece, lock_piece/wave_opal | blocker | `param:static_animate_other_nonaura_enchantments_mv`; `deck:static_all_permanents_enchantments + static_animate_other_nonaura_enchantments_mv`; `deck:fade_exile_target_creature + static_animate_other_nonaura_enchantments_mv` | ext:wipe:T (every land); ext:lock:T; ext:wave_loop:T |
| Force of Vigor | 4 | **yes** | removal/art_ench, land_destruction | - | `param:destroy_up_to_artifacts_enchantments`; `deck:with static_all_permanents_enchantments (Enchanted Evening)` | ext:nonland:T:i with an artifact/enchantment filter; proto:land:T:i |
| Parallax Wave | 4 | **yes** | removal/exile_until, lock_piece/wave_opal | - | `param:fade_exile_target_creature`; `deck:fade_exile_target_creature + static_animate_other_nonaura_enchantments_mv` | ext:exile_until:T; ext:wave_loop:T |
| Oblivion Ring | 1 | **yes** | removal/exile_until | - | `param:etb_exile_nonland_until_leaves` | ext:exile_until:T |

No finding: Utopia Sprawl, Wild Growth, Forest, Temple Garden, Exploration, Windswept Heath, Enchantress's Presence, Plains, Idyllic Tutor, Wooded Foothills, Sunpetal Grove.

**Hinata** (`decks/Hinata/Hinata.cod`): 4 control-based cards / 8 copies; 4 incidental-only cards / 13 copies; 15 of 23 main-board cards have no finding.

| card | n | control-based | primary kinds | incidental kinds | source | harness |
|---|---|---|---|---|---|---|
| Hinata, Dawn-Crowned | 4 | no | - | tax | `param:hinata_cost_reducer` | - |
| Crackle with Power | 4 | no | - | removal | `template:direct_damage` | - |
| Distorting Wake | 2 | **yes** | removal/bounce | - | `oracle(inert)` | ext:bounce:T |
| Icy Blast | 1 | **yes** | fog/tapdown | - | `oracle(inert)` | ext:tap:T:n |
| Soulfire Eruption | 4 | no | - | removal | `template:direct_damage` | - |
| Reality Spasm | 4 | no | - | - | - (unmodelled printed clause: "Tap X target permanents", fog) | - |
| Remand | 3 | **yes** | counter_to_hand | - | `param:counters_target_spell_to_hand` | ext:counter_to_hand:T |
| Memory Lapse | 2 | **yes** | counter_to_top | - | `oracle(inert)` | ext:counter_to_top:T |
| Magma Opus | 1 | no | - | removal | `template:direct_damage` (unmodelled printed clause: "Tap two target permanents") | - |

No finding: Forbidden Orchard, Izzet Boilerworks, Cascade Bluffs, Island, Sol Ring, Mountain, Mystic Monastery, Reflecting Pool, Expressive Iteration, Ornithopter of Paradise, Ponder, Preordain, Gamble, Irencrag Feat.

**Unpredictable Cyclone** (`decks/Unpredictable Cyclone/Unpredictable Cyclone.cod`): 2 control-based cards / 6 copies; 3 incidental-only cards / 6 copies; 17 of 22 main-board cards have no finding.

| card | n | control-based | primary kinds | incidental kinds | source | harness |
|---|---|---|---|---|---|---|
| Emrakul, the Aeons Torn | 4 | no | - | land_destruction | `param:annihilator` | - |
| Ulamog, the Ceaseless Hunger | 1 | no | - | removal | `param:cast_trigger_exile_target_permanents` | - |
| Ulamog, the Infinite Gyre | 1 | no | - | removal, land_destruction | `param:cast_trigger_destroy_target_permanents`; `param:annihilator` | - |
| Remand | 4 | **yes** | counter_to_hand | - | `param:counters_target_spell_to_hand` | ext:counter_to_hand:T |
| Toxic Deluge | 2 | **yes** | sweeper | - | `oracle(inert)` | proto:sweep:T |

No finding: Unpredictable Cyclone, Brainstorm, Street Wraith, Scalding Tarn, Island, Mountain, Steam Vents, Curator of Mysteries, Watery Grave, Cascade Bluffs, Myriad Landscape, Xander's Lounge, Ponder, Blood Crypt, Brainsurge, Long-Term Plans, Seething Song.

**Niv-Mizzet Combo** (`decks/NivMizzetCombo/NivMizzetCombo.cod`): 1 control-based card / 4 copies; 2 incidental-only cards / 6 copies; 16 of 19 main-board cards have no finding.

| card | n | control-based | primary kinds | incidental kinds | source | harness |
|---|---|---|---|---|---|---|
| Niv-Mizzet, the Firemind | 4 | no | - | removal | `param:draw_trigger_damage` | - |
| Niv-Mizzet, Parun | 2 | no | - | removal | `param:draw_trigger_damage` | - |
| Remand | 4 | **yes** | counter_to_hand | - | `param:counters_target_spell_to_hand` | ext:counter_to_hand:T |

No finding: Curiosity, Tandem Lookout, Island, Cascade Bluffs, Ponder, Izzet Signet, Sol Ring, Generator Servant, Saprazzan Skerry, Sandstone Needle, Preordain, Spirebluff Canal, Brainstorm, Gitaxian Probe, Ferrous Lake, Sulfur Falls.

**Worldfire** (`decks/Worldfire/Worldfire.cod`): 1 control-based card / 2 copies; 1 goldfish-credited card / 4 copies; 1 incidental-only card / 4 copies; 19 of 22 main-board cards have no finding.

| card | n | control-based | primary kinds | incidental kinds | source | harness |
|---|---|---|---|---|---|---|
| Worldfire | 4 | no (goldfish-credited) | sweeper/all_permanents, land_destruction/all, discard | - | `param:exile_all_permanents_hands_graveyards` | ext:wipe:T; proto:bigdisc:T |
| Rift Bolt | 4 | no | - | removal | `template:direct_damage` | - |
| Memory Lapse | 2 | **yes** | counter_to_top | - | `oracle(inert)` | ext:counter_to_top:T |

No finding: Mountain, Island, Steam Vents, Lotus Bloom, Seething Song, Mercadian Bazaar, Mystical Tutor, Ponder, Scalding Tarn, Keldon Halberdier, Brainstorm, Flooded Strand, Sandstone Needle, Saprazzan Skerry, Personal Tutor, Overmaster, Irencrag Feat, Mistrise Village, Preordain.

(Sideboard cards are not classified. Hinata's and Cyclone's sideboards hold cards that are not in `cards.json`.)

## 3. The executor-side schedule log (engine; no search change)

**What the engine does.** A batch job may carry `"ctrl_log_cards": {"<card name>": ["<kind>", ...], ...}`, written
by the replay driver from the classifier (all classified cards, primary and incidental). With the field absent
nothing changes. With it present, the REAL game's executor writes one stderr line per event of a listed card.
Rollouts and mulligan trials never log; the guard is the same as ctrl-inject's (`InRolloutForCtrlInject`). The
engine does no classification and makes no decision. Play is byte-identical with and without the field (V2).

    [ctrl-sched] job=<name> gi=<i> seed=<s> otp=<0|1> round=<turn_number> side=<own|opp> card=<name>
                 num=<m_number> event=<resolve|enter|leave|activate> target=<self|opp|none> detail=<...>

* `resolve`: an instant or sorcery resolving (Calming Verse, Force of Vigor, Toxic Deluge).
* `enter` / `leave`: a listed permanent's presence interval (Parallax Wave, Opalescence, Enchanted Evening,
  Oblivion Ring). Static and lock effects are derived from these intervals.
* `activate`: a listed permanent's activation (each Parallax Wave fade-counter exile). `target` says whose
  object it hit in OUR game. The replay chooses its own targets, so this is a census, not an instruction.
* A `target=self` event is logged and then ignored by the schedule builder: it is not an effect on the opponent.
  Remand is modelled as self-targeted only, so in stage 2 a Remand is never an effect (S7).
* W comes from the job's `.wins` file. Nothing new is needed for it.
* **As built** (`docs/design/control-inject-harness.md` section 11): `detail` is comma-separated `key:value` pairs;
  every presence interval is closed, at game end by a `leave ... detail=ctrl:own,why:game_end` that the builder
  does not treat as a real leave; `detail.ctrl` says whose permanent it is (a `ctrl:opp` one is the passive
  opponent's and is ignored); a `resolve` is `target=opp` if anything of the opponent's changed, else `self` if
  any of ours left (S13). The builder is `scripts/control_replay.py schedule` (section 13).

**The credited round is our game's `turn_number` when the event happens, on the play and on the draw.**
`GameEngine::RunTurnFrom` advances the counter only at our turn start, so on the draw the opponent's turn after
our turn t still runs under `turn_number == t`. That is exactly §4.6's rule: the opponent's own turn t is
credited to round t on the play and to round t - 1 on the draw. **The injection turn in the gauntlet game** is
`turn_number + (0 if we are on the play else 1)`, for our-turn and opponent-turn events alike. On the play, our
turn t comes before the gauntlet's turn t. On the draw, the gauntlet's turn t comes first, so our round-t effect
first touches its turn t + 1. The prototype applies a board or hand effect at the start of the gauntlet's turn
(an "opponent's sorcery on its preceding turn") and a counter during the turn, which matches both timings. An
instant aimed at the gauntlet's combat (a tap-down, a fog, flash removal) needs a mid-turn application point
**[EXT]**.

**Log -> schedule** (`scripts/control_replay.py schedule`, to build). For each game:
1. Turn each event into effects through the classifier's harness mapping. Use primary findings by default;
   `--with-incidental` adds the riders. The deck-context lock rules build effects from presence intervals:
   * `wave_loop` from round `max(enter(Wave), enter(Opalescence))` while both are present and at most one Sterling
     Grove is ours (§4.3a), **[EXT]**;
   * a land wipe from `max(enter(EE), enter(Opalescence))`;
   * a full wipe on a Calming Verse resolving under EE.
2. Drop every effect with `T_k >= W`. Its term is at least `T_k >= W`, so the drop is exact in both forms.
3. Write the canonical key of each prefix: `<gauntlet parity>|<spec;spec;...>` with gauntlet injection turns,
   for example `play|exile_until:4:0;wave_loop:5`. Targets are chosen by policy inside the replay (Q3/Q8), so
   the key holds no card names.

**What stage 2 can and cannot show (S7).** The control deck plays its normal goldfish game, so it casts only what
a kill-seeking search chose. `goldfish_inert` cards (Memory Lapse, Toxic Deluge, Distorting Wake, Icy Blast) are
never cast, and Remand only ever targets our own spell. So Hinata, Unpredictable Cyclone, Niv-Mizzet Combo and
Worldfire will show `E == W`, or close to it, at stage 2. Their control value arrives with stage 3 and §5.7.
Enchanted Evening is the only one of the five decks with a non-trivial stage-2 schedule, which is why it goes
first (§7).

## 4. The pairing

* **The gauntlet** is every deck that is `goldfish: true` (`deck_registry.goldfish_enabled`) and is a suite deck
  (`test/regression_cases.sh`), at equal weight (Q2 and §7.5). The control deck itself is included when it is a
  goldfish deck, so Hinata faces Hinata (S6).
* **Fixed seeds.** For each gauntlet deck: `seed = 8,100,001 + i` and `game_index = i`, i = 0..39. The tiers use
  seeds 777,000 to 2,000,000 and the probe used 7,900,001, so these are held out. The same seed set serves every
  gauntlet deck. `on_the_play = (seed % 2 == 0)`, so each deck has 20 games on the play and 20 on the draw.
* **Opposite parity (§4.6) needs no engine change.** A control game on the play (even seed) consults the
  gauntlet's 20 odd seeds (gauntlet on the draw), and a game on the draw consults its 20 even seeds. Each control
  game therefore sees 20 games per gauntlet deck, the USER's minimum (§7.5).
* **`pool[seed % 50]` is replaced, not extended.** Our game's passive opponent stays whatever the deck already
  deals, and the score never reads it. In particular, a discard in our game never names the card that is
  discarded in the replay: the replay's own target policy picks it (Q3). See section 10, finding 2, for why the
  original pairing could not do this anyway.

## 5. The baseline table and the replay manifest

**Baseline (built once, shared by every control deck and every key; USER §7.5).** One pooled batch: every gauntlet
deck x 40 seeds, `max_turns 15`, at the deck's shipped play setting (its profile, value sidecar and keep table, as
in its tier rows). Stored for each deck in `logs/control-mode/baseline/<deck-slug>.json`. It is regenerable, but
it costs core-hours, so it lives on the host drive. The in-flight scratch goes in `build/scratch/control-mode/`.

    {"format": "ctrl-baseline-v1", "deck": "Burn", "deck_dir": "decks/Burn",
     "stamp": {"decklist_sha256": "...", "profile_sha256": "...", "value_sha256": "...|null",
               "keeptable_sha256": "...|null", "src_tree": "<git rev-parse HEAD:src>",
               "harness": "<ControlInject grammar version>", "seed_base": 8100001, "n": 40,
               "max_turns": 15, "depth": 5, "budget_ms": 20},
     "games": [{"gi": 0, "seed": 8100001, "otp": false, "k": 5, "digest": "66921a2e...",
                "dmg": [0, 3, 8, 14, 20]}, ...]}

* `k` is the kill round (null if there is no kill by 15). `digest` is the per-game digest from `.wins`.
* `dmg` is the cumulative damage to its passive opponent at the end of each round. It screens life-gain replays
  (§5.6), and it needs one engine log line **[EXT]**.
* **Invalidation:** any change in the stamp makes that deck's baseline, and every replay cell of that deck, stale.
  Other decks are untouched. A rebuilt baseline lists the seeds whose digest changed. A cell stays strictly keyed
  on `src_tree`: an unchanged baseline does not prove an unchanged disrupted game, because the disrupted game runs
  code the baseline never reaches (S8).

**The mapping cache (level 1 of §7.5: the full joint key, as a cache of the sequences the deck produces).**
`logs/control-mode/mapping/<deck-slug>.jsonl`, one line per measured cell:

    {"key": "draw|exile_until:4:0;wave_loop:5", "gi": 7, "seed": 8100008, "k_ctrl": null,
     "censor_at": 11, "applied": [1, 1], "stamp": {...the baseline stamp...}}

`censor_at` is the `max_turns` the cell ran at. `k_ctrl = null` means no kill by then.

**Which cells are needed.** For each control game (parity p, W, schedule), each prefix k, each gauntlet deck d,
and each of d's 20 seeds s of the opposite parity, the cell is needed iff:
1. `inject_turn(effect 1) <= K_s`. Otherwise the gauntlet killed before the first effect, so `D = 0` exactly and
   there is nothing to run. (V6 samples skipped cells to confirm this.)
2. It is not already cached with an adequate `censor_at`.

**Early stop (opt-in since 2026-11-29: the default is no cap, every cell at 15; S14b, section 13.6).** A cell's `max_turns` is `min(15, K_s + max over its consumers of (W - T_k))`. Past that round
every consumer's term has already reached its floor `T_k`. An unwon cell is then a lock, `delay = inf`, for those
consumers, which is exact for each of them. A later consumer that needs more re-runs the cell at a higher cap.

**The replay manifest: ONE pooled `mtg --batch`** over every needed cell of every key of every deck (the
pooled-queue rule; never one batch per deck or per key):

    {"jobs": [{"name": "Burn__3f9a1c__7", "deck": "decks/Burn/Burn.txt", "profile": "decks/Burn/Burn.profile.json",
               "seed": 8100008, "game_index": 7, "games": 1, "max_turns": 11,
               "ctrl_inject": "exile_until:4:0;wave_loop:5"}, ...]}

* One job per cell works with the prototype today (the probe used per-arm jobs).
* A `"seeds": [...]` list, or a per-game `ctrl_inject`, would cut the job count **[EXT, optional]**.
* The driver (`scripts/control_replay.py`, to build) has five steps: `plan` (count the cells, project the core-hours
  from `test/suite_cost.json`, print), `baseline`, `make`, `ingest` (`.wins` + `[ctrl-inject]` lines -> cache) and
  `assemble` (the cache plus our games -> the results document `control_score.py score` reads; its shape is in
  that script's docstring).
* The "without kind X" keys are generated by the same planner from the filtered schedules.

## 6. Prefix sharing and cost

**Sharing built in at no engine cost:**
* Every prefix of one schedule is itself a key. Keys form a trie shared by all control games, so a key measured
  once serves every game that produced it.
* Baseline screening (cell rule 1).
* The early-stop cap.
* Dropping effects at or after W.

**Sharing that needs the engine [EXT, measure before relying on it]:** in-process snapshots. For each seed, run
the baseline to the first injection turn, copy the state, and run each child key from the copy. This saves the
pre-effect rounds of every replay, typically 2-4 of about 5. It needs no cross-process resume.

**The numbers** (`test/suite_cost.json`: `cost_per_game_ms` is each deck's WORST regression shape, d5 and 2HG
included, so these are upper bounds):
* One game of every gauntlet deck costs 165.5 core-s. The five most expensive decks are 100 core-s of that:
  Beasts 33.7 s, Hinata 29.8 s, Gods 16.6 s, Worldfire 10.3 s and Five Colour 9.8 s.
* **Baseline, once:** 40 x 165.5 s = 1.84 core-hours.
* **One key** (20 opposite-parity seeds per deck): at most 20 x 165.5 s = **0.92 core-hours**. Screening scales
  this by the share of gauntlet games still alive at the key's first injection turn (§3.1):

  | first injection turn t | 3 | 4 | 5 | 6 | 7 |
  |---|---|---|---|---|---|
  | share replayed, P(no kill by end of t-1) | ~1.0 | 0.90 | 0.48 | 0.15 | 0.03 |
  | core-hours per key (upper bound) | 0.92 | 0.83 | 0.45 | 0.14 | 0.03 |

* **The control games themselves,** per game at the worst shape: Hinata 29.8 s, Unpredictable Cyclone 3.2 s,
  Niv-Mizzet Combo 1.75 s, Worldfire 10.3 s. Enchanted Evening is not in the suite; its 224-game step-8c A/B took
  about 4.5 minutes of batch wall at d3 b10.
* **Per deck:** `N_ctrl x c_own + sum over needed cells of c_d`. The number of distinct keys is unknown until the
  log exists, which is why `plan` runs first. As an illustration only: if 200 Enchanted Evening games produce
  about 300 distinct prefix keys, mostly first-injected on rounds 3-4, the bound is about 250 core-hours at worst
  shapes. That is one long big run. The levers, in order:
  1. coarse keys (kind + turn + policy, already the default);
  2. snapshots;
  3. running the gauntlet at d3 b10 for the mapping, roughly 10-30x cheaper (the probe measured 0.11 s per game on
     five cheap decks; S5);
  4. fewer report games;
  5. scoring the rarest keys with the level-4 additive fallback, with its share disclosed.

## 7. The report layout

`python3 scripts/control_score.py score <results.json> [--horizon H] [--form prefix|chain] [--json]` prints the
core, and the stage-2 driver adds the census lines. A real report contains:

    control score: Enchanted Evening  (form=prefix, horizon 12, unwon = 13), 200 control games
      gauntlet: 63 goldfish decks x 20 opposite-parity seeds, baseline stamp <src_tree> / <date>
      E 6.412 +- 0.06   beside raw W 9.880   (E - W -3.468)        [also form=chain: E 6.21]
      unwon share: 61.0% at 12, 61.0% at H=12, 48.5% at 15

      gauntlet deck                  E_d   base K   race win   no ctrl
      Breaching Dragonstorm        8.940     3.10      3.0%      0.0%
      Burn                         7.105     4.31     22.5%      0.5%
      ...

      without one effect kind (measured replays of the filtered schedule):
        -lock_piece     E 8.10 (+1.69)   race win 6.2% (all-deck mean)
        -removal        E 7.02 (+0.61)   race win 18.0%
        -life_gain      ...              (the first effect checked for over-rating, design 5.6)

      effects per game by kind and round; share dropped at or after W; cells replayed / screened / cached;
      censored cells (lock at the cap) share

Rules:
* E is always printed beside the raw W (Q1).
* The per-deck partials E_d are always printed, so the burn / combo / creature split stays visible (§4.5).
* The race-win share is printed with and without control. An effect kind that moves E but not the race-win share
  is the over-rating signal of §5.6.
* The unwon share at 12 is printed for every deck, and is the USER's evidence for raising a deck's horizon (Q5).
* The numbers in the block above are invented placeholders that show the layout. `test/control_score_test.py`
  exercises the real code path on a synthetic file.

## 8. The `deck_compare.py` guard and the mode split (Q11)

**The guard** (to build with stage 2): a `control_guard(spec)` step right after `preflight()`.
1. Classify every card whose count differs between any two arms (added, removed or changed). Use
   `control_card_class.classify_card` and the deck-context rules over the arm's own counts. That needs a
   counts-based entry point beside `classify_deck(path)`, a three-line wrapper.
2. **If any changed card is control-based** (primary, not goldfish-credited):
   * the deck's modes marker has `control_score: true` -> run ONLY the control-scored mode (1v1 too, once it
     exists). No goldfish games: their compute goes to a larger control sample (USER: "we know it will be totally
     unreliable"). The report says: `control card in the swap: <card> (<kinds>) -> control mode decides; goldfish
     not run`.
   * otherwise -> **refuse**, in the same way as `refuse_on_cards`:

         this swap adds/removes control-based card(s) <card> (<kinds>, from <source>); a goldfish-only verdict is
         not valid (USER Q11). Mark the deck "control_score": true in decks/<Name>/<Name>.modes.json and give it
         control-mode suite rows, then re-run. If the classification is wrong, correct the card's
         "control_kind" in cards.json.

     There is no spec-level override (S4).
3. **No control-based card in the swap:** the goldfish screen decides at its usual size. A deck that also has
   `control_score: true` runs a smaller control sample as a sanity check (default: 200 control games, both
   arms on the same games). A check that points the other way beyond its own noise (`|delta| > 2 se`, opposite
   sign) is reported to the USER and does not override the verdict.
4. The report always lists the classification of every changed card (kinds, role, source), so the USER can
   correct it, and states which of the three cases applied and why.

**Reach:** 36 of the 67 deck folders hold at least one control-based card (section 2). A goldfish-only deck that
screens one of those cards in or out is refused until it opts into the mode. Swaps of incidental cards (burn,
threats with triggers, life-gain riders) keep their goldfish verdict.

**Modes per deck** (Q11 answer, as the stage-2 consumers read them):

| marker | goldfish rows | control rows | screens |
|---|---|---|---|
| no marker / `goldfish: true` | yes | no | goldfish; a control-card swap is refused |
| `goldfish: true, control_score: true` | yes | yes | no control card in the swap: goldfish decides, control sanity check. Control card: control only |
| `goldfish: false, control_score: true` (Enchanted Evening) | no | yes | control only |

Enchanted Evening's marker does not carry `control_score: true` yet, and the deck has no play profile (S3).

## 9. Validation (§7 stage 2, made concrete)

| # | check | how | status |
|---|---|---|---|
| V1 | no control effect -> `E == W` exactly, per game | unit test; end to end, a deck with no control-based card (31 decks qualify, e.g. Stompy Surprise) produces empty schedules and its report prints `E - W = 0.000` | unit: PASS. **End to end: PASS** (2026-11-28): 10 real Stompy Surprise games (`games make`, small lane) -> 10 empty schedules -> assemble against all 65 gauntlet decks -> `E 3.800 beside raw W 3.800 (E - W +0.000)`, both forms; 0 cells needed |
| V2 | the schedule log changes nothing | per-game digests of Enchanted Evening's games identical with and without `ctrl_log_cards`; smoke byte-identical (the field is absent) | **PASS** (2026-11-29): smoke 255/255, play-changed 0 (`MTG_PGO=0`, 24 threads); 40 EE games identical 40/40 with and without the field, 364 `[ctrl-sched]` lines (`logs/control-mode/ee-sched-sample.txt`); harness doc section 11 |
| V3 | a known lock -> `E == L` | unit test; end to end, a hand-built `skip:L;skip:L+1;...;skip:15` schedule (a lock made of the prototype's `skip`) must leave every replay unwon, so `D = inf` and `E = L` exactly, per game | unit: PASS (`test/control_replay_test.py` too, through make / ingest / assemble). **End to end: PASS**: `skip:3..15` (on the play) / `skip:4..15` (on the draw) on Burn + Stompy, 78 real cells (`make` -> engine -> `ingest`), every one unwon at its early-stop cap, so E = 3 exactly on every unscreened pair; the 2 pairs screened by rule 1 (killed on round 3) score W, E_d = 3.150 as predicted |
| V4 | monotonicity | unit property tests (floor, `E <= W`, in W, in D, a later effect); end to end, a schedule's measured E never rises when an effect is appended, and its prefix cells are bit-identical to the shorter schedule's cells (determinism) | unit: PASS; driver: PASS (30 random trials through the cache; the shorter schedule's cells are reused, not re-run) |
| V5 | `LB <= E` for every continuation | unit property test, both forms, 24,000 continuations each | PASS |
| V6 | screening is exact | run a sample of screened-out cells anyway; each must give `k_ctrl == K_s` | **PASS** (2026-11-29): 390 / 390 screened cells give k_ctrl == K_s, digests identical too (section 14) |
| V7 | the early-stop cap is exact | re-run a sample of capped cells at 15; every consumer's term is unchanged | logic: PASS. **Engine (2026-12-02): kill round unchanged in 387 / 390 killed capped cells (99.2%) and 389 / 390 unkilled ones (99.74%), so the cap is NOT exactly inert in the engine (V9's mechanism); consumer terms: 2 of 200 control games move, by <= 0.0016, every reading and without row by <= 2e-5: PASS for the score** (section 14) |
| V8 | parity and timing | every pair has opposite `otp`; an instant logged on the opponent's turn on the draw is credited `turn_number` (= their turn - 1) and injected on their own turn | logic: PASS (unit, real line format); real lines: see section 13 |
| V9 | the horizon run at 15 equals 12 for won games | a sample of control games at `max_turns 12` and 15: every game won by round 12 has the same W and digest | **39 / 40** (2026-11-29): same W in 40 / 40; gi 1 differs in digest only, deterministically (max_turns enters the rollouts) |
| V10 | baseline determinism | building the baseline twice gives identical digests | **PASS** (2026-11-29): 1400 / 1400 shared per-game digests identical, 65 decks |
| V11 | `skip` analytic check on the baseline seeds | +1.000 for every game not won before the skipped round (the probe's check, with the "your next turn" fix of §8.3) | stage 1 |
| V12 | Enchanted Evening first | E against raw W, and how much comes from the round-3 Wave alone (E with only the terms up to the first Wave) | **Run (2026-12-02):** E 5.992 (chain) beside W 6.725; with the terms up to the first Parallax Wave effect E 6.324, so the Wave-first prefix carries 55% of E - W; the first effect alone 6.228 (68%) (section 14) |
| V13 | the classification | the USER reviews section 2 | open |

## 10. Findings about the parent design doc

1. **§4.4 arithmetic.** The "average D first, capped at 12" row prints 6.0. With its own numbers (mean D = 6) it is
   `max(4, 10 - 6) = 4.0`, the same as the uncapped row. The conclusion stands: per pair gives 7.0, and averaging
   first gives 4.0. The test asserts 7.0 and 4.0.
2. **§3.2 / §5.4: the passive opponent does NOT draw the gauntlet deck's own game.**
   * In our game, `opponentdeck::Deal` shuffles its library with `Shuffle(SaltSeed(seed, 0xDEC7))`, numbers the
     cards from 100000, and deals a flat 7 with no mulligan.
   * The gauntlet's own goldfish game shuffles with `ShuffleByKey(SaltSeed(seed, shuffle_salt_opening))` on its
     own numbering, and it mulligans.
   * So the same seed does not give the same cards in the same order, and "the same card can be removed from the
     paired gauntlet game" does not hold. Stage 2 does not depend on it: the pairing is the fixed baseline seeds,
     and hand effects choose their targets inside the replay.
3. **§4.2: the survival step is pessimistic.** "We survive to T_k" is written as `K >= T_k`. After prefix k-1 the
   gauntlet kills on `K + D_{k-1}`, so the exact condition is `K + D_{j-1} >= T_j` for every j <= k. Solving the race
   with it gives the chain form of section 1, which is never above the §4.1 form. In §4.3a it lowers row 2 from 4 to
   3: the Wave's 2-round delay keeps us alive to cast Opalescence on round 4. Both forms pass every §4.3 property,
   and the USER's lone-effect floor holds in both, because the floor concerns a lone effect and the chain form
   differs only with earlier effects. The test checks each form against a direct simulation of its race. Which one
   is "<win turn - average control impact>" is the USER's call (S1; it extends Q9).

## 11. Open questions (each with the default taken; nothing waits on them)

* **S1. Which form of the pair score? RULED (USER 11-29, verbatim): *"For the chain formula it sounds better than
  the prefix formula. We do indeed want to count earlier slowing in the value of the spell cast later. Otherwise we
  miss real value there."*** The report leads with the chain form; the prefix form is printed beside it. (The
  history follows.) The §4.1 "prefix" form, or the survival-chained form (finding 3)?
  The first default was prefix, because it is the parent doc's formula and the more conservative of the two. Every report
  prints both E values. **USER (11-29, verbatim):** *"In fact, those cases where we don't reach the control effect
  count as it being entirely ineffective, but that is where it really matters what other control effects were used.
  If I cast one control spell on Turn 6, that isn't going to do me much good. But if I cast one on Turn 6 and have been
  consistently casting them since Turn 2, the opponent may be locked out."* Checked with `control_score.pair_score`
  (W 12, effects on rounds 2 / 4 / 6 with delays 2 / 4 / lock): prefix gives E 6 (a race LOSS against a turn-4 deck
  that is locked out), chain gives E 2. **Since 2026-11-29 the report LEADS with the chain form** and prints the
  prefix form beside it as the conservative reading (`LEAD_FORM` in the driver; the S9/S12 per-matchup and per-pair
  arm choices also use the lead form). The USER then ruled for chain (above). Under an early-stop cap the
  `T_1` cap (S14) is the one the chain form needs to be exact; the default is now no cap at all (S14).
* **S2. Censored games.** A disrupted gauntlet game that does not kill by 15 is scored as a lock (`D = inf`). An
  UNDISRUPTED game that does not kill by 15 gives no credit (`D = 0`). Default: as stated. The pessimistic
  `censored="bound"` variant (`D = 16 - K`) is available. The defaults are confined to games with no kill inside
  15 rounds. Q5's raised horizon is what makes those rare.
* **S3. Enchanted Evening's set-up.** **DONE: `control_score: true` in the marker (2026-11-28) and play profile `1ff89e14e` (2026-11-29; profile only, per Q6).** Its marker had no `control_score: true`, and the folder had no play profile
  (only the `.cod` and the marker). Default: add `"control_score": true` to the marker, and generate a play
  profile with `scripts/analyze_deck.py` before stage 2. Per Q6 it gets no keep table and no value leaf.
* **S4. Classification corrections.**
  * Life gain is `primary` only on a pure life-gain instant or sorcery (Feed the Clan, Heroes' Reunion), per the
    Q11 list. This means a life-gain deck's screen of those cards is refused until the deck opts in.
  * Riders are incidental: burn that may hit a creature, the big threats' cast and attack triggers, Hinata's tax,
    life gain on lands and creatures.
  * Worldfire is goldfish-credited and does not gate.
  * Blasphemous Act and Chain Reaction are demoted in Stuffy Doll.
  * There is no spec-level override of the guard.

  Default: as listed. A correction goes into `cards.json` as `control_kind`.
* **S5. The gauntlet's settings for the mapping.** Its shipped play settings, or d3 b10? Default: shipped settings
  (§7.5's "at play settings"). `plan` prints the projection before any replay, and d3 b10 is the first lever if
  the projection is out of reach. **RULED (USER 11-29, verbatim):** *"I would keep shipped settings for now, unless we
  find that other settings are significantly cheaper at low quality cost. In that case, you can bring the trade to
  me."* Shipped settings stay; a cheaper setting is brought to the USER as a trade (cost and quality numbers), never
  adopted by an agent.
* **S6. Does a control deck face itself?** Default: yes, every `goldfish: true` deck is in the gauntlet, so Hinata
  faces Hinata.
* **S7. The stage-2 gap.** With no search change, the decks whose control cards are `goldfish_inert` or
  self-targeted (Hinata, Cyclone, Niv-Mizzet Combo, Worldfire) score `E == W` or near it. Default: report them
  anyway as the stage-2 baseline, so that the stage-3 gain can be measured. Enchanted Evening is the first deck
  whose stage-2 E means anything.
* **S8. Cache invalidation. RULED (USER 11-29, verbatim), replacing the strict default:** *""Every stored replay is
  thrown away whenever the engine source changes" I don't agree with that. I would rather pre-cache with one version
  or incrementally cache with one binary and only update occasionally. The alternative is too expensive."* **What the
  driver does now:** the cache is keyed on a FREEZE (`freeze.json` in the mapping dir: the frozen src tree, the
  binary's sha256 and frozen copies of the run-time data files), never on HEAD, so HEAD moving on the branch does not
  make it stale; an occasional deliberate update is `refresh` (a new versioned mapping dir). Section 13.6. (The first
  default was strict keying on `HEAD:src`; a baseline-digest-carry was the alternative it named.)
* **S8b. Effects at or after our kill turn W (USER 11-29, verbatim):** *""Effects after our kill aren't replayed"
  This point is arguable to me. Do we want to add this extra dimension to the data? It seems to me that this point
  is arguable. It helps in one axis in that we don't need to keep playing to turn 15, but hurts in that we need more
  playouts to cover the full set of possibilities. Since my idea was to cache this, it increases the size quite a
  lot."* The coordinator's answer: dropping the effects at or after W is exact (an effect on or after our kill round
  cannot change the race) and adds no key dimension: a key is the effect pattern only. The early-stop CAP was the
  only W-dependence of a stored cell, and the next ruling removes it.
* **S14b. No early stop. RULED (USER 11-29, verbatim):** *"I would rather avoid the early stop for now if the cost
  isn't huge to do so. The reason being that it can apply to any game following that pattern and does not need a
  recache."* and *"But, it depends on us making good use of the cache which hopefully we will."* Then, on the
  fallback (verbatim): *"The other alternative would be to keep the early stop and need to update when the turn gets
  later. I suppose that is possible if we are finding the other too costly. This might be okay if we are doing the
  incremental binary approach."* **What the driver does:** `--cap none` is the default (every cell at max_turns 15;
  a stored cell is the gauntlet's kill round or "no kill by 15", independent of any W). If the uncapped remainder
  fails the cost rule, the fallback is to keep the chain cap for the remaining passes (never a mixed state); a later
  consumer with a later W then extends a cell by re-running it at a higher cap with the SAME frozen binary (the cell
  stores its `censor_at`). New cache versions start uncapped either way. Which way this run went: section 13.4.

**Added 2026-11-28 with the driver (section 13). Each is a modelling judgement, with the default the driver takes:**
* **S9. Parallax Wave alone. RULED (USER 11-28, and the policy USER 11-29; verbatim below): *"And, to be fair, even Parallax Wave on its own can exile
  at instant speed."* and, on spending the counters, *"Right, the decision to exile or not is not completely obvious.
  The engine will need to make some value judgements or searched decisions."*** Now the engine's `wave:T[:ret=R]`
  (harness doc section 12): the Wave keeps its own 5 fade counters (one off at each later round's start = the control
  player's upkeep; sacrificed when none is left), exiles at the gauntlet's turn start AND its beginning of combat
  (a haste creature cast in main 1 is exiled before it attacks), targets (hexproof / shroud skipped), and every card
  it exiled returns as a new object when it leaves (tokens do not); `ret=R` = our real Wave's logged `leave` if that
  comes first. How to spend the counters is a POLICY, not one hard-coded rule: `greedy` (default; every creature
  that could attack, largest power first), `reserve1` / `reserve2` (never spend the last 1 / 2 counters: the Wave lives
  longer), `biggest` (one exile per application point). A Wave-alone game is replayed once per policy (an arm; plan
  counts the extra arms) and each (control game, gauntlet seed) pair is scored on the arm with the largest delay,
  clairvoyant like stage 1's target arms; the report prints the greedy-only E beside the best-of-set E and the share
  of pairs each policy wins. The USER answered the policy question (11-29, verbatim): *"Interesting. I definitely
  don't think greedy is a good idea. As a player of the deck reserve2 is probably the closest to how I play, because
  that is the only way to get Opalescence online. The only exception would be to prevent lethal. That said, the
  biggest attacker is not always the right call (creatures with nasty abilities are a real problem) and some
  creatures (1/1s with no abilities that are not pumped or buffed as an example) are typically not worth the exile at
  all until Opalescence is online. Holding back on irrelevant creatures can help save the Wave for creatures that are
  more troublesome. But yeah, there is some ways in which the decision is not necessarily accurate enough without
  search. At some point we'll have to try searched and use it with heuristic prunes. The fully heuristic idea is
  possible if we have no other alternatives, but I still lean toward the pruning idea even for this."*
  **What the driver does now (2026-11-29):** the HEADLINE arm is `reserve2` (it also wins ties). The report prints, in
  order: (a) the reserve2-only E (the headline; Force of Vigor's target per matchup, S12); (b) per MATCHUP, one
  policy (and FoV target) per gauntlet deck, the one with the lowest mean pair score over that deck's pairs (a player
  who knows the opposing deck picks a plan; chosen on the same 40 seeds, so it carries a mild selection optimism);
  (c) per PAIR, the clairvoyant lowest pair score (an upper reading, not a plan a player can follow); (d) greedy-only
  (reference); then the share of pairs each policy takes. By construction (c) <= (b) <= (a) and (b) <= (d). The
  "prevent lethal" exception and "hold back on irrelevant creatures" are not modelled by any of the four policies;
  the searched decision with heuristic prunes is the USER's stated direction (`docs/design/control-searched-decisions.md`).
  **Disclosed bias (2026-11-29):** the replay starts the Wave + Opalescence loop (S10) at the round both are ours in
  OUR game, whatever the replay's own Wave has spent. A policy that empties the Wave before Opalescence (greedy,
  biggest) therefore still gets the loop for free, which inflates the greedy reading and the best-of readings (b) and
  (c) relative to reserve2. Fixing it needs an engine change (the loop must inherit the replay Wave's counters); it
  goes in the next engine batch, not this run. The report prints this caveat beside the readings.
* **S10. The Wave + Opalescence loop. RULED (USER 11-28, verbatim): *"Technically for S10 we should be able to exile
  the haste creatures as well."*** `exile:T-15:creature:all:at=start+combat` while both are ours and at most one
  Sterling Grove is (two Groves shroud the Wave): every gauntlet creature is exiled for good at the start of each of
  its turns AND again at its beginning of combat, before attackers (`at=combat`, harness doc section 12). Under
  Opalescence the Wave is a creature whose fade ability is activated at instant speed, so a haste creature is exiled
  after it resolves: its ETB / cast triggers still happen, it never attacks. Information: the mapping's `all` does
  not target, so it also takes hexproof creatures, where the real Wave targets (`wave:T:counters=inf` is the
  targeting form of the same loop, available if the USER prefers it).
* **S11. Enchanted Evening + Opalescence. RULED (USER 11-28, verbatim): *"S11 Yes, the lands should not be able to
  tap."*** Now `zero_toughness:T-15:land` (harness doc section 12): a continuous lock; every gauntlet land already
  there dies at the start point and every land that enters later dies at once through the toughness SBA, before it
  can tap; a fetchland is never cracked; indestructible does not save it (not destroy); landfall still triggers. The
  lock is visible board state, so the gauntlet's search plans without those lands. Information for the USER (not
  in the mapping): (1) the same rule kills every mana-value-0 permanent (tokens, Ornithopter, MV-0 artifacts):
  `zero_toughness:T-15:perm:mv<=0` expresses it, and the mapping uses the land form per the ruling; (2) the lock's
  other half, Opalescence making the gauntlet's surviving creatures MV/MV, is not modelled.
* **S12. Force of Vigor / Calming Verse. RULED (USER 11-29, verbatim):** *"Unfortunately this kind of depends on what
  you are playing against. For creature decks you are probably better off hitting two creatures that do the most
  damage. (whether from their lord bonus, other ability or P/T) Lands make sense for decks that are spell-based. Blood
  Sun would be a good example, though hitting Blood Sun itself is also worth it if they don't have too much mana
  out."* and *"For S12 it is a similar problem. Ideally we want searched with heuristics there as well."*
  **What the driver does now (2026-11-29):** Force of Vigor under our Enchanted Evening is three target ARMS, chosen
  PER MATCHUP like S9's reading (b): `lands` (`destroy:t:land:0` twice, the pre-11-29 spec, so its cells are reused),
  `creatures` (`destroy:t:creature:big` twice: the two highest-power creatures) and `nonland`
  (`destroy:t:nonland:big` twice: the two highest-mana-value nonland permanents, which covers a Blood Sun). Without
  Enchanted Evening it stays the best artifact plus the best enchantment, no arm. An arm id is `<wave policy>/<FoV
  target>`; a game with both is the product (12 arms). The effect keeps its kind (`land_destruction`) in every arm,
  so "without land_destruction" removes it whichever target it took. **Known gap:** `big` ranks creatures by power
  and everything else by mana value, so a lord's bonus or an ability's value is not seen; that is what the searched
  design closes. In the 200 real games only 4 Force of Vigor resolves were under Enchanted Evening, so the arms add
  38 keys. Calming Verse under Enchanted Evening destroys every gauntlet permanent;
  without it every enchantment. "Under EE" = our Enchanted Evening on the battlefield when the spell resolves (log
  order), never the deck-level classification.
* **S13. `target=self` resolutions. RULED (USER 11-29, verbatim; default kept):** *"S13: For this case I guess it is
  kind of okay. In the real rollout we want to cast this on a different turn where there are targets to hit, but the
  fact they were useless on that turn is still part of the information that should go into their value. Hitting our
  own stuff is useless in most decks, so the default prune should be to treat it as not cast as you mentioned."* The
  section 3 rule drops every `target=self` event: the engine writes `target=self` for a resolution that changed
  nothing of the opponent's and removed something of ours. **Corrected 2026-11-29 (the earlier text named the wrong
  card):** in the 200 real games the 50 `target=self` drops are ALL Force of Vigor (its resolves: 50 self, 6 opp,
  4 none). Calming Verse resolves were 40 `none` and 4 `opp`, never `self`, and its `target=none` resolves ARE mapped
  (25 sweepers in the schedule). Example, game 21 (seed 8,200,022): Calming Verse on turn 3 hits nothing; on turn 4 a
  hard-cast Force of Vigor destroys our OWN Wild Growth, because the passive opponent had only a Forest (trace:
  `build/scratch/control-mode/fov_probe/trace/`). Default and ruling: drop (treated as not cast).
* **S14. The early-stop cap (now opt-in, `--cap chain`; the default is `--cap none`, S14b).** `min(15, K_s + max(W - T_1))` (the first effect's round), not section 5's `T_k`:
  the chain form's floor is `>= T_1`, not `T_k`, so only the `T_1` cap keeps the chain E that every report prints
  (S1) exact. It runs some cells a few rounds longer. `--cap prefix` restores section 5's cap (prefix form exact only).
* **S15. Parents first.** A cell whose parent prefix kills before the cell's last effect starts IS the parent's game
  ("implied", exact by determinism). `make --defer` runs the parents first and re-plans the rest after ingest: one
  pooled batch per prefix level, a genuine data dependency, not a per-deck loop. On the synthetic Enchanted Evening
  plan it cuts pass 1 from 155,617 cells (92.6 core-hours) to 42,917 (33.0); at most 112,700 cells are left for the
  later passes, and only those whose parent's delay carries them past the later effect are replayed. Default: one
  pooled batch (section 5's design); the plan prints both, so the choice is made when the big run is launched.

## 12. Dependencies on the harness extension (cm-engine)

Needed for stage 2 on Enchanted Evening: `exile_until` (with the return round from the fade counters, the return
as new objects, and tokens not returning), `wave_loop`, `wipe` / `wipe_type`, `nonland` with a type filter, the
per-round damage line for the baseline, the `ctrl_log_cards` job field with its `[ctrl-sched]` line, and the
counter target policies of Q3/Q8.

Needed for the other decks (stage 3 onward, since stage 2 never casts these): `counter_to_hand`,
`counter_to_top`, `bounce`, `tap`, `lifegain`, `fog`, `tax`, `blocker` (§5.6), and a mid-turn application point.

Optional: a `seeds` list per job, and in-process snapshots. The prefix-replay driver is designed to work with
one job per cell on the prototype grammar until these exist.

## 13. The driver as built: `scripts/control_replay.py` (2026-11-28)

Tests: `python3 test/control_replay_test.py` (106 checks; synthetic data plus real `[ctrl-sched]` lines as a fixture, no engine). `python3 test/control_score_test.py`
and `python3 test/control_gauntlet_test.py` still pass.

### 13.1 Steps

| step | command | what it does |
|---|---|---|
| control games | `games make <dir> --deck decks/<Name> [--games 200] [--seed-base 8200001] [--depth D --budget-ms B]` | one job, `max_turns 15`, `ctrl_log_cards` = every card with a finding (primary and incidental) and its kinds; the deck's profile when it has one; the suite row's budget when it is a suite deck. Seeds `8,200,001 + i`: held out from the tiers, the probe and the gauntlet |
| schedule | `schedule <dir>` or `schedule --log <stderr> --deck decks/<Name> [--wins f]` | `[ctrl-sched]` lines + the job's `.wins` -> `logs/control-mode/schedule/<Name>.json` (`ctrl-schedule-v1`): per game `otp`, W, the effects `{round (credited T), inject, kind, card, spec, source}` and the prefix keys; a census (events, activations, `target=self` drops, drops at or after W, unmapped findings, `ctrl:opp` permanents, game-end closes) |
| baseline | `baseline make <dir> [--games 40] [--settings play\|d3b10]`; `baseline ingest <dir> [--out logs/control-mode/baseline40] [--compare logs/control-mode/baseline]` | `control_gauntlet.py`'s own route (ONE manifest, census + `ctrl_record`, `max_turns 15`, shipped play settings) at 40 seeds; no identity twins. Ingest writes the tables to `baseline40/` (the stage-1 20-seed tables are left in place) and the V10 check `v10-determinism.txt`: the shared gis' per-game digests against the stored tables, with the changed gis listed |
| plan | `plan --schedule f [f ..] [--baseline-dir D] [--threads T]` | cells needed / screened (rule 1) / base unwon (S2) / cached / implied, for the full schedules, with the "without kind X" keys, and pass 1 of `--defer`; core-hours at the shipped settings and at d3 b10; the baseline (re)build cost; stale and short baselines flagged. A table with fewer than 20 seeds of a parity is PROJECTED to 20 |
| make | `make <dir> --schedule f [f ..] [--settings play\|d3b10] [--no-without] [--defer]` | ONE pooled manifest over every needed cell of every key of every gauntlet deck. One job per (deck, key, cap): `seed = 8100001 + lo`, `game_index = lo`, `games = hi - lo + 1`, `skip_games` = the other parity and the screened gis, `max_turns` = the cap, `budget_ms` = the baseline's, no `depth` key (the profile decides, as in the baseline). Refuses a stale baseline, and a `--settings` that differs from the baseline's |
| ingest | `ingest <dir>` | `.wins` + `[ctrl-inject]` -> appends to `logs/control-mode/mapping/<deck>.jsonl` (`ctrl-cell-v1`: key, gi, seed, `k_ctrl`, wt, digest, `censor_at`, `applied` per harness effect, the cell stamp). Refuses a run whose `HEAD:src` differs from the stamp |
| assemble | `assemble --schedule f --out results.json` | the results document `control_score.py score` reads (plus `inject` / `spec` per effect and a census). Every pair is looked up: screened -> K_s, base unwon -> D = 0, implied -> the parent's kill, cached -> `k_ctrl` (`null` = a lock). An unmeasured cell refuses unless `--partial` |
| report | `report results.json [--horizon H]` | section 7: E +- se beside raw W, the chain-form E, unwon share at 12 / H / 15, per gauntlet deck E_d, base K, race win with and without control, the "without kind X" rows, E from the first effect alone and up to the first Parallax Wave (V12), the census |

| freeze | `freeze --binary B --src-tree T [--version v1] [--mapping-dir D]` | names the cache's freeze: writes `<D>/freeze.json` and copies `cards.json` / `heuristic_defaults.env` of tree T beside the binary (section 13.6) |
| refresh | `refresh --version vN --binary B --src-tree T` | the occasional update: a NEW dir `logs/control-mode/mapping-vN/` with its own freeze, made current through `logs/control-mode/mapping.current`; the old dir is untouched |
| se-cost | `se-cost results.json [--games-subset f] [--gauntlet-seeds N ..]` | the standard-error price of a games subset / fewer gauntlet seeds, from a finished run's per-pair values (seeds-fixed and crossed-bootstrap se, per-deck E_d se, paired "without" deltas) |
| games-subset | `games-subset --schedule f --n 50 --out f` | a fixed, parity-stratified random subset of the control games, used by `--games-subset` on plan / make / assemble / cache-stats (with `--gauntlet-seeds N`: the first N gauntlet game indices) |
| cache-stats | `cache-stats --schedule f [--cap none]` | cells stored (at 15 / below), this plan's lookups (cached: measured for these control games vs reused from another consumer; implied; needed), keys shared across control games. `plan` prints the same line |

`plan --cost-from <pass dir> [..]` adds a projection on the MEASURED cpu of finished passes (per gauntlet deck,
`cpu = a * games + b * rounds played`, fitted by least squares; the pooled kill-round sample, with an unkilled cell
counted as 15, gives the projected rounds of a cell at its cap), split into new cells and re-runs of stored cells.

**The cache key.** A cell is `(stamp id, key, gi)`. The stamp is the baseline table's `decklist_sha256`,
`artifacts`, `src_tree`, `src_dirty`, `harness`, `seed_base`, `max_turns`, `depth`, `budget_ms`; `n`, `play_digest`
and the census are left out (they describe the baseline job, not the replayed game). A cached cell serves a consumer
iff it killed (kept at any cap; V7 samples whether a cap moved it) or ran unwon at least to that consumer's cap
(under `--cap none` that is 15). When a cell has several records, the one run at the HIGHER max_turns stands for it (then a kill over no kill): V9 showed max_turns changes play, so a 15 run supersedes a capped run of the same cell. `make --extra-cells f` pools validation cells (V7) into a pass at 15. The stamp's `src_tree` is checked against the cache's FREEZE, not HEAD (S8 as ruled,
section 13.6). `--allow-stale` (validation runs on the stage-1 tables) is refused unless `--mapping-dir` points away
from every shared cache dir.

**Timing (section 3).** T = our `turn_number`; the injection turn is T + 0 when our game is on the play and T + 1 on
the draw, for our-turn and opponent-turn events alike; the key's parity is the gauntlet's, the opposite of ours.

### 13.2 The mapping, event by event (the modelling choices are S9-S13)

Deck-context roles are keyed on PARAMETERS, like the classifier: `static_all_permanents_enchantments` (EE),
`static_animate_other_nonaura_enchantments_mv` (Opalescence), `fade_exile_target_creature` (the Wave),
`grants_other_enchantments_shroud` (Sterling Grove). Presence is per card number from `enter` / `leave`; a
`leave ... why:game_end` (the engine closing an open interval) is not a real leave; a permanent with `ctrl:opp` is
the passive opponent's and is ignored. An event's own findings decide (deck-sourced findings are replaced by the
battlefield-state rules below); `target=self` is dropped; `activate` is census only.

| source | harness spec (injection turn t) | kind |
|---|---|---|
| Wave + Opalescence both ours, at most one Grove, from the first round both are present until either leaves | `exile:t-15:creature:all` (to the injection turn of the last round when the loop breaks) | lock_piece |
| EE + Opalescence both ours (the [EXT] "land wipe") | `destroy:t-15:land:all` | land_destruction |
| Parallax Wave enters (no loop that round) | `exile_until:t:creature:all:ret=min(t+3, leave)` | removal |
| Oblivion Ring (any `etb_exile_..._until_leaves`) enters | `exile_until:t:nonland:big:ret=<its leave>` (99 = never) | removal |
| Calming Verse resolves | `destroy:t:perm:all` under EE, else `destroy:t:enchantment:all` | sweeper |
| Force of Vigor resolves | under EE three target arms chosen per matchup (S12): `destroy:t:land:0` x2, `destroy:t:creature:big` x2, `destroy:t:nonland:big` x2; else `destroy:t:artifact:big;destroy:t:enchantment:big` | land_destruction / removal |
| a noncreature-spell tax piece enters | `tax:t-<leave-1>:N:noncreature` | tax |
| generic (other decks; mostly stage 3) | removal `destroy:t:creature:big`; bounce `bounce:t:creature:big`; sweeper `destroy:t:creature:all`; all_permanents `destroy:t:perm:all`; counters `counter[_to_hand\|_to_top]:t:mv>=1` (stage-1 fixed policy); discard `discard:t:nonland:big`; land destruction `destroy:t:land:0`, `/all` `destroy:t:land:all`; tap-down `tap:t:creature:big`; life gain `life:t:N` (N from the detail, else the parameter) | the finding's kind |
| unmapped (no harness kind) | fog, blocker, a lock piece outside the two deck rules: counted in the census | - |

One event is one schedule effect, even when its spec has several parts (Force of Vigor's two destroys), so it is one
prefix. Effects are ordered by credited round, then log order; `T >= W` is dropped (W unwon = 16, valid for any H).

### 13.3 Measured so far

* V1 and V3 end to end (section 9): PASS, on real engine runs in the small-job lane.
* Guard (section 8) on real decks: a Hinata spec changing Remand is refused with the section 8 text; Crackle with
  Power (incidental burn) keeps the goldfish verdict; Worldfire is goldfish-credited; deck context is per arm (cutting
  Enchanted Evening makes Force of Vigor plain artifact / enchantment removal on that arm).
* **Plan, synthetic Enchanted Evening schedule** (200 games from an invented model: W 7..13 with 30% unwon; Wave on
  rounds 3-6 in 70% of games, Opalescence 4-7 in 60%, EE 5-7 in 50%, O-Ring 20%, Force of Vigor 20%, Calming Verse
  15%; 352 effects, 171 prefix keys, 235 with the "without" keys), against the stage-1 baseline projected to 20 seeds
  per parity, x2.5 disrupted-game factor:

  | | cells | shipped play settings | d3 b10 |
  |---|---|---|---|
  | full schedules | 122,218 | 72.1 core-hours (3.0 h at 24 threads) | 46.8 |
  | + "without kind X" | 155,617 | 92.6 (3.9 h) | 60.0 |
  | pass 1 of `--defer` | 42,917 | 33.0 (1.4 h) | 20.7 |

  Largest decks: Beasts 16.2 core-hours, Hinata 11.3, Gods 8.3, Snow 8.0, Maze's End 6.1. The 40-seed baseline:
  0.60 core-hours (measured per-game cpu).
* **d3 b10 is a small lever here, not section 6's 10-30x.** Section 6 compared against `suite_cost.json`'s WORST
  shapes (d5 and 2HG); against the baseline's MEASURED play-setting cpu, d3 b10 projects only ~1.5x cheaper (from the
  `job_cost.tsv` work units of the d3 b10 rows over the play rows, a scheduling weight, so approximate). A measured
  d3 b10 baseline would settle it.

### 13.4 Checkpoint

* **Done (uncommitted, for the parent to commit):** `scripts/control_replay.py`; `control_guard` /
  `classify_edited` in `scripts/deck_compare.py` (called from `gate()` after `preflight()`, and by `--preflight`);
  `classify_counts` in `scripts/control_card_class.py`; `test/control_replay_test.py`; this section, S9-S15, the
  status line and the section 9 statuses. `logs/control-mode/ee-sched-sample-cm-replay.txt` holds the real lines of
  13.5 (cm-sched's own `ee-sched-sample.txt` is still owed by its successor; the parser matches its documented
  format either way).
* **Scratch** (`build/scratch/control-mode/replay/`): `v1_stompy/`, `v3_skip/` (the end-to-end runs and their
  reports), `synth_ee/` (the synthetic schedule and `plan.txt`), `ee_real/` (a 10-game real sample, section 13.5).
* **RUNNING (cm-ee1, 2026-11-29): the first real Enchanted Evening stage-2 replay, pass 1 of `--defer`.**
  * Done: the 200 EE control games and the 40-seed baseline, pooled into ONE `mtg --batch` at 24 threads
    (`build/scratch/control-mode/baseline40/`, the ctrl job's stderr and `.wins` symlinked into
    `build/scratch/control-mode/ee_games/`; 2,800 games, 15 min wall; heartbeat 24/24). The EE games at the shipped
    profile cost 3.9 core-hours (70 s per game, W mean 6.725). `baseline ingest` -> `logs/control-mode/baseline40/`
    at src `fc188e216e2a`; **V10: 1400 / 1400 shared per-game digests identical (65 decks), PASS**. `schedule` ->
    `logs/control-mode/schedule/Enchanted_Evening.json`: 302 effects (1.51 per game), 144 prefix keys, 40 empty
    schedules, 50 `target=self` drops, 66 dropped at or after W, 0 unmapped.
  * `plan` (24 threads, x2.5 disrupted-game factor, shipped settings): full schedules 363,093 cells, 372.5
    core-hours (15.5 h); **full + "without kind X" 486,262 cells, 506.5 core-hours (21.1 h)**; pass 1 of `--defer`
    173,596 cells, **234.6 core-hours (9.8 h)**, 312,666 deferred. Above the ~250 core-hour line, so pass 1 of
    `--defer` was run (S15), not the single pooled batch. Plan text: `build/scratch/control-mode/plan_ee.txt`.
  * The run: `build/scratch/control-mode/ee_replay/pass1/` (42,998 jobs, 558 keys), binary `build/PGO/mtg` (PGO+LTO
    stamped `fc188e216e2a` = HEAD:src, byte-identical to Release), launched 02:34 UTC detached by
    `ee_replay/launch_pass.sh`, **PID 3193054** (the `bash -c` wrapper), stdout / stderr `pass1/batch.out` /
    `pass1/batch.err`, **DONE marker `pass1/DONE` (holds the exit code)**.
  * Driver changed DURING pass 1 (Python only; src untouched, so every pass-1 cell stays valid): the S9 headline is
    reserve2 with the four readings, and S12's Force of Vigor arms under EE (section 11). The regenerated schedule has
    identical effects; `plan` now counts 596 keys, 518,576 cells with "without" (540.0 core-hours), pass-1 shape
    182,692; the 38 new FoV keys (4 resolves under EE in 200 games) are picked up by pass 2's `make --defer`.
  * Measured beside it (small lane): **V6 PASS** 390 / 390 screened cells give k_ctrl == K_s (digests identical too).
    **V9: 39 / 40** won-by-12 EE games identical at max_turns 12 and 15; gi 1 has the same W (8) but a different
    digest, deterministically. `max_turns` enters the mulligan / bottoming rollouts and the lookahead, so a cell's
    early-stop cap can change play; V7 must also re-run KILLED capped cells at 15 (handoff:
    `logs/control-mode/cm-ee1-handoff.md`).
  * After it: `ingest pass1`, then `make ee_replay/pass2 --defer` (the cells still needed once their parents are in),
    one pooled batch, `ingest`, repeat until `make` reports 0 cells; then `assemble`, `report`, V6 / V7 / V9 / V12.
* **PAUSED (2026-11-29 08:20 UTC, USER: paused until Monday; the other container needs the CPU on Sunday).** Pass 1
  (PID 3193054, `build/scratch/control-mode/ee_replay/pass1/`, DONE marker `pass1/DONE` holding the exit code) is
  left running to completion: 26,453 / 42,998 jobs at 08:18 UTC, about 178 jobs/min, expected to finish about
  09:50 UTC. Nothing is to be launched after it before Monday (no pass 2, no V7). It runs WITH the chain early-stop
  cap (launched before the S14b ruling). Measured cpu so far: about 114 core-hours at 61% of the jobs.
  Driver since: `f8ec64dfa` (`--cap none` default, the freeze `logs/control-mode/mapping/freeze.json` v1,
  `cache-stats`, `plan --cost-from`, `make --extra-cells`; section 13.6). **Monday, in order:** check `pass1/DONE`
  holds 0 and `batch.out` has `BATCH done`; `ingest pass1` (the first step); `plan --cap none --cost-from pass1` and
  `plan --cap chain --cost-from pass1`; apply the step-3 cost rule (handoff `logs/control-mode/cm-ee2-handoff.md`);
  `make pass2 --defer` (with `--extra-cells` = the V7 sample), launch with `ee_replay/launch_pass.sh`; repeat; then
  assemble / report / results.
* **RESUMED (replay driver, 2026-12-01 23:42 UTC; running log `logs/control-mode/driver-status.md`).** Pass 1 DONE = 0,
  "BATCH done (42998 jobs, 173596 games)", 119.6 core-hours of cpu. `build/PGO/mtg` had been rebuilt since (no
  longer the frozen sha), so `pass1/launch.txt` names the byte-identical frozen copy (original kept as
  `launch.txt.orig`). **Ingested: 173,596 / 173,596 cells (65 decks).**
  * **Cost rule.** `plan --cost-from pass1`, MEASURED, full + "without kind X": `--cap none` 312,575 cells,
    **240.35 core-hours = 10.01 h wall** at 24 threads (new cells 163.23 + re-running 72,652 stored capped-unkilled
    cells at 15, 77.12); `--cap chain` 239,923 cells, **113.74 core-hours = 4.74 h**. Ratio **2.11x > 2x** (the wall
    limit holds), so the USER's fallback applies: **the chain cap for EVERY remaining pass** (never mixed). A narrow
    miss, reported to the USER. (`--defer` pass-2 shape: 144.09 vs 67.79 core-hours, 2.13x; the x2.5-factor
    projections were 307.33 vs 199.07.)
  * V7 sample (`logs/control-mode/cm-ee2-v7.py`, now killed AND unkilled): 390 killed + 390 unkilled capped cells, 6
    of each per gauntlet deck, pooled into pass 2 at 15 by `make --extra-cells` (`merge_extra_cells` now RAISES a
    cell the chain plan needs below 15 to 15 instead of skipping it).
* **COMPLETE (replay driver, 2026-12-02 04:10 UTC).** Passes 2-5 under the chain cap (136,955 + 74,019 + 13,570 +
  3,776 cells; 87.9 core-hours); `make` then reported 0 cells. Assembled 200 / 200, report and V7 done: **section 14**
  holds the results, the cost and the verdicts. A report defect (the "without" E averaged over a subset of games) was
  fixed in `scripts/control_score.py`.
* **Next, in order (before cm-ee1):**
  1. The Enchanted Evening play profile (S3, cm-sched's successor) and its control games:
     `games make build/scratch/control-mode/replay/ee --deck "decks/Enchanted Evening" --games 200`, small lane.
  2. `baseline make build/scratch/control-mode/baseline40` (a big run, ~0.6 core-hours), `baseline ingest` (V10).
  3. `schedule`, then `plan` on the real schedule; launch `make` (one pooled big run; `--defer` if chosen, S15).
  4. `ingest`, `assemble`, `report`; then V6, V7 (engine samples), V9 and V12.

### 13.5 A real Enchanted Evening sample (10 games)

`games make` + the small lane on cm-sched's build (`9f3fbcd96`): 10 games, seeds 8,200,001 + i, d3 b10 (the deck has
no play profile yet, S3), `max_turns 15`. 99 `[ctrl-sched]` lines, 112 core-s (**11.2 s per game**: 200 control games
at d3 b10 are about 0.6 core-hours; the shipped setting is unknown until the profile exists). W mean 6.7, none unwon.
`schedule`: 12 effects (1.2 per game), 12 prefix keys, 3 empty schedules, 2 effects dropped at or after W, 17
activations (census), 32 game-end closes, no `target=self` resolve, every line's `otp` equal to its seed's parity
(V8). What the real lines showed that synthetic ones could not, all handled and now pinned in the test fixture:
* Inside the end-step loop our Wave exiles our own Sterling Grove (to unshroud itself) and the Grove comes straight
  back; both read as continuous presence, so the at-most-one-Grove rule holds through the loop.
* Our Wave's fade exiles in our game hit the passive opponent's 2/2 spawn tokens (`target=opp`, `token:1`): census
  only, as designed.
* An Oblivion Ring cast on round 2 leaves on round 9 when our own Wave exiles it, so its replay returns at 9.
* `plan` on these 10 games: 13,102 cells with the "without" keys, 7.4 core-hours at the shipped gauntlet settings
  (7,004 cells / 4.6 core-hours in pass 1 of `--defer`), consistent with the synthetic 200-game projection of 13.3
  (keys are shared across games, so the cost grows slower than the game count).

### 13.6 The cache as a reusable store: the freeze, no cap, and how a later consumer looks cells up

USER 11-29 (S8, S14b): one frozen binary, cached incrementally and updated only occasionally, no early stop, and
*"it depends on us making good use of the cache"*.
* **The freeze.** `logs/control-mode/mapping/freeze.json` (version `v1`): src tree `fc188e216e2a`, binary
  `build/frozen/control-mode/fc188e216e2a/mtg` (sha256 `96838e06ccc1...`, byte-identical to the PGO build pass 1 ran),
  and frozen copies beside it of `cards.json` (passed as `--cards-json`) and `src/ai/data/heuristic_defaults.env` (the
  binary finds it by walking up from its own directory; without the copy it would read the PRIMARY checkout's file).
  `make` refuses a baseline whose src stamp is not the freeze's tree, or a freeze whose binary or data copies changed;
  it records the freeze in the run's `meta.json` and prints the frozen run command. `ingest` refuses a run whose
  `launch.txt` does not name a binary with the frozen sha. Decklists, profiles and the artifacts beside them are
  read from the checkout at run time, so they are still checked per deck (a changed one makes only that deck stale).
* **Updating.** `refresh --version v2 --binary <new frozen mtg> --src-tree <tree>` starts `logs/control-mode/mapping-v2/`
  and makes it current (`logs/control-mode/mapping.current`). The baseline is then rebuilt with that binary
  (`baseline make` / `ingest --out` a new baseline dir) and the cells refill incrementally as consumers need them.
  **OWED before v2 (coordinator 2026-11-29):** `wip/heuristic-defaults-path` (`ef63d6009`, not landed yet)
  changes how a binary finds `heuristic_defaults.env`: it reads the source tree baked in at configure time BEFORE
  walking up from its own directory. A v2 binary built after that lands would therefore read its build tree's LIVE
  file, not the frozen copy beside it. `refresh` and `launch_pass.sh` must then pin the copy with
  `MTG_HEURISTIC_DEFAULTS_FILE=<frozen dir>/src/ai/data/heuristic_defaults.env`; `mtg --print-heuristic-defaults-path`
  confirms `via=env:...`. The v1 binary predates the change and does not know the variable (it warns, ignores it,
  and walks to its copy as before), so v1 launches stay as they are.
* **No cap.** With `--cap none` (the default) a cell runs to max_turns 15 and stores the gauntlet's kill round or "no
  kill by 15". Neither the key nor the result depends on any control game's W, so a cell serves every consumer whose
  schedule contains that effect pattern. A cell stored by an early-stop pass (`censor_at < 15`, no kill) is needed
  again by an uncapped consumer and is re-run at 15; a capped cell that killed keeps its kill round (V7 samples it).
* **The lookup, for a later consumer** (another control deck, or a stage-3 searched line with its own W):
  1. Build its schedule (`schedule` from its `[ctrl-sched]` lines, or any `ctrl-schedule-v1` document a searched
     line writes): per game `otp`, W and the effects `{round, inject, kind, spec}`.
  2. Its keys are `<gauntlet parity>|<spec;spec;...>` over each effect prefix (plus the "without kind X" and arm
     keys). The key holds only the effect pattern (kinds, injection rounds, selectors, arm policy); W is not in it.
  3. A pair is looked up per gauntlet deck d and opposite-parity seed gi as `(stamp id of d's baseline, key, gi)`
     in `logs/control-mode/mapping/<d>.jsonl` (the current version's dir); `plan` / `cache-stats` show what is
     cached, implied by a cached parent, or still needed; `make` + the frozen launcher + `ingest` add only the needed
     cells; `assemble` then reads everything from the cache.
  Each record also carries provenance (not part of the key): `for` = the control decks it was run for, `freeze` =
  the version and binary sha that played it, which is what `cache-stats` splits own vs reused cells on.

## 14. Results: Enchanted Evening, the first real stage-2 run (2026-12-02)

Run: 200 EE control games (shipped profile, W mean 6.725) against 65 goldfish gauntlet decks x 20 opposite-parity
seeds (40-seed baseline, stamp `fc188e216e2a`), every cell played by the FROZEN v1 binary (sha `96838e06ccc1`),
**chain early-stop cap on every pass** (section 14.4), headline arm reserve2 Wave with Force of Vigor's target chosen
per matchup (S9 / S12). Outputs (gitignored, on the host drive): `logs/control-mode/ee-stage2-results.json`,
`ee-stage2-report.txt` / `.json`, `v7-terms.txt`, `driver-status.md` (the timestamped driver log).

### 14.1 Headline

| | E (chain, LEADS) | E (prefix) | raw W | E - W (chain) | race win (chain form, all-deck mean) |
|---|---|---|---|---|---|
| Enchanted Evening | **5.992 +- 0.100** | 6.126 +- 0.091 | 6.725 | **-0.733** | 29.1% (5.2% with no control) |

Unwon share: 0.0% at 12, 0.0% at 15 (every control game wins by round 12, so the horizon question Q5 does not arise
for EE). The chain form credits 0.134 rounds more than the prefix form: an earlier effect's delay that lets EE
survive to a later one (S1) is worth about a seventh of a round per game here.

### 14.2 Per gauntlet deck

E_d chain / prefix (base K = the undisrupted gauntlet kill round; race win in the prefix form; the chain-form race
column is in the report text). Sorted by E_d: control pays most against the slower creature decks (pd, sea, dragons,
hinata: E_d ~5.5 against base K ~5.5, about half the races won) and least against fast burn / combo (breaching,
th, fluctuator, onedropburn: E_d ~6.5, base K 3.1-4.2, 0-8% of races won), which is the split section 4.5 wanted
visible.

| E_d chain / prefix (base K, race win) | | |
|---|---|---|
| pd 5.48 / 5.67 (K 5.40, 52%) | extraturns 5.86 / 5.89 (K 4.70, 34%) | gods 6.06 / 6.11 (K 5.70, 43%) |
| sea 5.49 / 5.71 (K 5.70, 51%) | kithkin 5.87 / 6.07 (K 4.65, 22%) | burn 6.07 / 6.18 (K 4.38, 17%) |
| dragons 5.55 / 5.79 (K 5.62, 51%) | fivecolour 5.87 / 6.06 (K 4.70, 24%) | shadowborn 6.09 / 6.19 (K 5.00, 30%) |
| hinata 5.58 / 5.70 (K 5.53, 54%) | zombies 5.92 / 6.11 (K 4.53, 19%) | kittyv3 6.16 / 6.21 (K 4.03, 18%) |
| merfolkturns 5.65 / 5.88 (K 5.40, 44%) | elementals 5.93 / 6.10 (K 4.30, 17%) | midrangeburn 6.17 / 6.23 (K 4.28, 18%) |
| landfall 5.65 / 5.85 (K 5.72, 53%) | redelem 5.93 / 6.11 (K 4.45, 19%) | dragonstorm 6.20 / 6.28 (K 4.50, 23%) |
| giants 5.66 / 5.86 (K 5.45, 45%) | spirits 5.93 / 6.13 (K 4.60, 19%) | edf 6.24 / 6.30 (K 3.90, 11%) |
| snow 5.70 / 5.91 (K 5.72, 51%) | fungusv3 5.94 / 6.11 (K 4.58, 19%) | auras 6.24 / 6.31 (K 3.95, 9%) |
| beasts 5.70 / 5.94 (K 5.10, 33%) | creatureburn 5.95 / 6.10 (K 4.78, 25%) | antilife 6.24 / 6.31 (K 4.15, 13%) |
| alchemist 5.72 / 5.85 (K 4.58, 32%) | elves 5.97 / 6.15 (K 4.35, 16%) | mazesend 6.26 / 6.28 (K 5.50, 34%) |
| hydras 5.74 / 5.93 (K 5.35, 40%) | jumbo 5.97 / 6.11 (K 4.05, 15%) | mill 6.26 / 6.29 (K 5.05, 27%) |
| martyr 5.74 / 5.96 (K 5.12, 35%) | mirrorwing 5.98 / 6.11 (K 4.15, 17%) | colossus 6.27 / 6.35 (K 3.30, 6%) |
| niv 5.75 / 5.90 (K 4.60, 32%) | knights 5.98 / 6.17 (K 4.28, 11%) | galadriel 6.33 / 6.34 (K 4.65, 19%) |
| selesnyav2 5.79 / 5.94 (K 4.60, 27%) | vampires 5.99 / 6.17 (K 4.20, 12%) | creature_giving 6.34 / 6.39 (K 4.58, 14%) |
| boars 5.79 / 5.97 (K 4.85, 30%) | pirates 5.99 / 6.17 (K 4.55, 17%) | goblins 6.34 / 6.42 (K 3.70, 8%) |
| lhc 5.83 / 6.02 (K 4.70, 27%) | soldiers 6.01 / 6.18 (K 4.30, 13%) | modernrwburn 6.39 / 6.45 (K 3.73, 4%) |
| melira 5.83 / 6.02 (K 4.65, 28%) | slivers 6.02 / 6.18 (K 4.20, 13%) | worldfire 6.41 / 6.43 (K 4.40, 14%) |
| stuffy 5.84 / 6.00 (K 4.72, 30%) | morph 6.02 / 6.12 (K 4.00, 17%) | onedropburn 6.47 / 6.50 (K 3.62, 3%) |
| angels 5.84 / 6.02 (K 4.60, 25%) | merfolk 6.03 / 6.22 (K 4.25, 11%) | fluctuator 6.51 / 6.53 (K 3.55, 5%) |
| bruna 5.84 / 5.99 (K 4.97, 34%) | stompy 6.05 / 6.17 (K 3.95, 13%) | th 6.59 / 6.59 (K 4.17, 8%) |
| minotaur 5.85 / 6.07 (K 4.92, 28%) | whiteknights 6.05 / 6.20 (K 4.08, 10%) | breaching 6.65 / 6.66 (K 3.08, 0%) |
| cyclone 5.85 / 5.99 (K 4.75, 34%) | critter 6.06 / 6.22 (K 4.22, 12%) | |

### 14.3 Without one effect kind, V12, the census

| schedule | E chain (delta) | E prefix (delta) | race win |
|---|---|---|---|
| full | 5.992 | 6.126 | 29.1% |
| - removal (Wave alone, O-Ring, ...) | 6.433 (+0.440) | 6.440 (+0.314) | 18.1% |
| - lock_piece (the Wave + Opalescence loop) | 6.168 (+0.175) | 6.222 (+0.096) | 21.9% |
| - land_destruction (FoV / EE + Opal land lock) | 6.090 (+0.097) | 6.212 (+0.086) | 25.2% |
| - sweeper (Calming Verse) | 6.013 (+0.020) | 6.143 (+0.017) | 28.7% |

Removal carries the most value, then the loop. Every kind also moves the race-win share, so none of them shows
section 5.6's over-rating signal (an E move with no race move).
**Report defect found and fixed on this run:** `control_score.score_report` averaged a kind's "without" E over ONLY
the control games that contain that kind and printed the delta against the all-games E, a subset-vs-all comparison.
The first report read -lock_piece **-0.207** and -sweeper **+1.429**. Per game E(g) <= E_without(g) always holds
(the without schedule is a sub-schedule, and the min over k only gains terms), so a negative delta was impossible.
At the cell level the loop clearly helps (80,626 loop / parent cell pairs: 66,495 kill later or never with the loop,
14,083 the same, 48 earlier). A game without the kind now contributes its own E and race result; tested in
`test/control_score_test.py`. The table above is the corrected one.

**V12:** E from the first effect alone (terms k <= 1) **6.228**; E with the terms up to the first Parallax Wave
effect **6.324** (prefix 6.331). So the first effect is worth 68% of E - W, and the Wave-first prefix 55%. A game
with no Wave scores W in the V12 reading, which is why it sits above the first-effect reading.

Census: 1.51 effects per game (302), 66 dropped at or after W; by kind and round: removal r2-r7 (peak r3-r4),
lock_piece r4-r8 (peak r5), land_destruction r3-r9 (peak r5-r6), sweeper r2-r10 (25 in all). Cell lookups 2,849,600:
measured 1,659,515, screened 975,265 (rule 1), implied 214,820; locks among measured cells: 670,735 at an early-stop
cap, 2,605 at 15.

### 14.4 The Wave policy and Force of Vigor readings (S9 / S12), with the loop-bias caveat

| reading | E chain | E prefix | E - W |
|---|---|---|---|
| (a) reserve2, FoV target per matchup (HEADLINE) | 5.992 +- 0.100 | 6.126 | -0.733 |
| (b) per matchup: Wave policy and FoV target per gauntlet deck | 5.962 +- 0.101 | 6.099 | -0.763 |
| (c) per pair, clairvoyant best arm (upper reading) | 5.953 +- 0.102 | 6.102 | -0.772 |
| (d) greedy Wave, FoV per matchup (reference) | 5.969 +- 0.101 | 6.108 | -0.756 |

* The four readings span 0.039 rounds, well under one standard error (0.10). **The Wave policy barely matters to
  the score as measured.** Per matchup (b), decks choose greedy 25, reserve1 26, biggest 9, reserve2 5. Per pair (c),
  reserve2 is (or ties) the best arm in 92% of Wave-alone pairs. FoV per matchup: nonland 31 decks, lands 19,
  creatures 15. Per pair the clairvoyant FoV pick is lands in 80% of FoV pairs.
* **Caveat (S9, disclosed bias; the engine fix is owed in the next batch):** the Wave + Opalescence loop starts at
  the round both are ours in OUR game, whatever the replay's own Wave has spent. So greedy and biggest get the loop
  free, which inflates (d) and the best-of readings (b) and (c) against reserve2. Even with that bias in its favour,
  greedy beats reserve2 by only 0.023, so the headline is not sensitive to this caveat. **Closed for v2 (2026-12-02,
  section 14.8):** the loop is now `exile:a-b:creature:loop:...:via=wave`, which runs only while the replay's own
  Wave is alive with a counter, and the driver emits it whenever that Wave predates the loop round. The v1 numbers
  above were produced with the uncoupled loop and still carry the bias; the next full run uses the coupled form.
* (c) <= (b) holds in the lead (chain) form. In the prefix column (c) 6.102 sits 0.003 above (b) 6.099 because the
  per-pair choice is made on the chain score.

### 14.5 Validation verdicts

* **V6 PASS:** 390 / 390 screened cells give k_ctrl == K_s, digests identical too.
* **V7, engine:** of 780 capped cells re-run at 15 (390 killed + 390 unkilled, 6 of each per gauntlet deck, pooled
  into pass 2), the kill round is unchanged in 387 / 390 killed (99.2%; digest in 377) and 389 / 390 unkilled
  (99.74%). The differences: lhc gi 22 (cap 9) 7 -> 8, pd gi 29 (cap 9) 7 -> 8, worldfire gi 26 (cap 10) 10 -> 5,
  and selesnyav2 gi 6 (cap 8) unkilled -> killed on 8. `max_turns` enters the mulligan / bottoming rollouts and the
  lookahead (V9's mechanism), so the cap is not exactly inert in the engine. **V7, consumer terms (what the score
  reads):** assembling with the capped records of those 780 cells instead of their 15 records changes 2 of 200
  control games, by <= 0.0016; the headline, every reading (a)-(d) and every without row move by <= 2e-5. **PASS for
  the score**, with the engine-level rate disclosed. Handoff step 6 (re-run ALL 152,688 stored killed capped cells
  at 15) was costed at ~69 core-hours, 2.77x the capped remainder, so it fails the cost rule and was not run.
* **V9:** 39 / 40 won-by-12 EE games identical at max_turns 12 and 15. The 40th (gi 1) has the same W with a
  different digest, deterministically.
* **V10 PASS:** 1400 / 1400 shared per-game digests identical (65 decks).
* **V12:** section 14.3.

### 14.6 Cost: spent vs projected, and the cache

* **Cap choice (cost rule, 2026-12-01):** `plan --cost-from pass1`, MEASURED, full + without: `--cap none` 240.35
  core-hours (10.01 h) vs `--cap chain` 113.74 (4.74 h) = **2.11x > 2x**, so the chain cap was kept for every
  remaining pass (the USER's fallback). A narrow miss.

| pass | cells | cpu (core-hours) | wall | heartbeat |
|---|---|---|---|---|
| 1 (2026-11-29, `--defer`) | 173,596 | 119.6 | ~6.0 h | 24/24 |
| 2 (+ 780 V7 cells at 15) | 136,955 | 56.3 | 2 h 37 min | 24/24 |
| 3 | 74,019 | 27.1 | 1 h 13 min | 24/24 |
| 4 | 13,570 | 4.0 | 11 min | 24/24 |
| 5 | 3,776 | 0.53 | ~2 min | (under 10 min) |
| **total** | **401,916** | **207.5** | ~10 h | |

  Projected before the run, with the x2.5 disrupted-game factor: 506.5 core-hours for full + without (pass 1 alone
  234.6), so the factor over-projected about 2.4x. The MEASURED model from pass 1 projected 113.74 for passes 2-5;
  they took 87.9 (0.77x, the V7 cells included). Pass 3 waited 14 min behind a BIGBOX hold (the fov-prune A/B).
* **Cache (v1, `logs/control-mode/mapping/`):** 401,136 cells stored (1,692 at 15, 399,444 below; 167,293 killed,
  233,843 unkilled). This plan: cached 401,136, implied 117,440, needed 0. 596 keys, 159 shared by >= 2 control
  games (1,138 key uses). All cells are EE's own; none is reused from another consumer yet.
  A later consumer with a later W extends a capped unkilled cell at a higher cap with the same frozen binary (S14b
  fallback). A new cache version stays `--cap none` by default.

### 14.7 Is E an under-estimate? The line-availability audit (2026-12-02)

Full audit, examples and per-deck table: `logs/control-mode/ee-underestimate-audit.md` (gitignored, host drive).
Asked because the USER expects a T3 Wave, T4/T5 Opalescence hand to stop creature decks almost outright. The 200
control games were replayed with full traces (200 / 200 identical W and digest) and the missing cells measured with the
frozen binary.

* **The cause is the schedule EE's goldfish search produces, not the replay's lock.** The goldfish minimises EE's own
  kill turn W, so it prefers Opalescence (often a second copy) and Enchanted Evening to the Wave. The Wave is
  castable by T3 in 41 games and cast by T3 in 27. It is castable before W in 115 games and never cast in 28 of them.
  On the 80 turns where it was castable and not cast, the goldfish cast Opalescence 43 times and Enchanted Evening 16.
  Idyllic Tutor fetched Opalescence 33 times and Enchanted Evening 20, and the Wave 8 times. Example, game 70: Tutor
  fetches the Wave on T2; T3 casts Enchantress's Presence with the Wave castable; then Opalescence, a second
  Opalescence and Enchanted Evening; the Wave is never cast. Mulligans are not the driver (E 6.017 / 5.786 / 6.130
  at 0 / 1 / 2+ mulligans).
* **Re-score bound (Q2):** if every game takes the Wave at its earliest castable round and the loop at the earliest
  Opalescence round after it, E goes **5.992 -> 5.783** (59 games change; per pair min(actual, synthetic),
  reserve2 cells, W kept). That is what a control-valuing search (stage 3) could buy with today's draws. Stage 3 is
  where this gets fixed; the replay is not.
* **The lock itself:** in the 80 games with the loop, 71.4% of pairs are killed BEFORE it arrives, 24.3% are locked
  and 5.2% kill through it. Every traced kill-through is noncombat or an alternate win: burn, Crackle, Replenish +
  Purphoros, Treasure Hunt + Land's Edge, Worldfire, Dragonstorm, mill, Maze's End. Locking every one of them would move
  E by only -0.022.
* **Harness defects found (both small):** (1) TIMING, under-crediting EE. The loop / Wave act only before untap and at
  beginning of combat, so creature engines resolved in upkeep or main 1 act untouched: creature_giving's Defense of
  the Heart -> Massacre Wurm drain, edf's Emiel + Drake + Essence Depleter, Niv-Mizzet, Heliod + Ballista. That costs
  E 0.0024. It needs an any-time (ETB / activation) point; the after-declare-attackers point on the engine list does
  not fix it. (2) TARGETING, over-crediting EE. The loop's `exile:...:creature:all` does not target, so it exiles
  hexproof / shroud creatures a real Wave cannot target. Targeted, the loop is killed through in auras 21 / 21,
  spirits 20 / 42, beasts 18 / 54 and bruna 20 / 45 (Lightning Greaves) early-loop cells. That is worth E +0.007.
  `wave:R:counters=inf` is NOT a drop-in replacement: its candidate filter (power > 0, CanAttackFull at beginning of
  combat) misses bruna's aura-swap attacker and whiteknights' kills. The right loop spec is "every creature that is a
  legal Wave target".
* **The 48 `loop_EARLIER_kill` cells** (9 gauntlet games: antilife 24, gods 20, edf 2, two burn decks 1 each) are the
  gauntlet's goldfish re-searching after the loop changed its board and finding a faster NONCOMBAT line (e.g.
  antilife casting Reverent Silence for its alternative cost into Tainted Remedy). The search is not monotone under
  disruption. Not a harness defect.
* **Breaching:** on the play the T3 attack (8-11 attackers, 49-67 power) is holdable. Exile Maelstrom Wanderer (the
  only haste granter), then Boarding Parties: under lethal in 15 / 18 attacking games with 3 counters and 18 / 18 with
  5. The harness ranks by power once, before any exile, and spends counters on Annoyed Altisaurs that cannot attack
  once Wanderer is gone, so reserve2 holds 13 / 20 (greedy 20 / 20). Once T3 is held the R4 loop always locks. This is
  the threat-ranking item already on the engine list; worth a few pairs. On the draw breaching is REAL (it kills before
  our T3). USER: *"It is a genuine bad matchup for almost all of the decks in the suite right now."*
* **Emrakul:** protection is never consulted by the Wave's target filter (only shroud and hexproof), so Emrakul is a
  legal target, correctly. In 40 / 40 cyclone and extraturns Wave cells an Eldrazi was a candidate and was exiled at
  beginning of combat (53 Emrakul and 24 Ulamog exiles), before attackers, so no annihilator. With the loop neither deck
  is ever killed through.
* **Not modelled, helping EE:** blocking (5.6). Opalescence is out before W in 198 / 200 games (from round 4.74 on
  average, about 2 animated bodies of total toughness 6). It is the largest unmeasured item for the creature
  matchups. Also: Opalescence animating the gauntlet's enchantments, and with Enchanted Evening all its permanents
  (Land's Edge, Tainted Remedy, Defense of the Heart, Dragon Tempest, Mana Cannons become loop targets; inside the
  -0.022 bound); instant-speed timing; and the goldfish-fast gauntlet (6.1). **Over-crediting EE:** hexproof
  (+0.007), protection from white / ward ignored, our own game spending the Wave's counters (S9), and the gauntlet
  never destroying our enchantments.

### 14.8 Wave re-ranking, the USER holding rules and the targeted, coupled loop (2026-12-02)

Engine change (harness only; `ctrl_inject` is the only route in, so smoke is 255 / 255 PASS with 0 play-changed and
the unit suite 4361 / 4361): `ApplyWave` exiles ONE creature at a time and re-ranks against the current board by damage
prevented this combat (`CombatPowerOf`, double strike, `CanAttackFull` at combat so granted haste counts). The holding
policies (reserve1 / reserve2 / biggest) skip a vanilla 1/1 token and break their hold only while the board is lethal
(USER S9 ruling); greedy still spends on every candidate. The loop is `exile:a-b:creature:loop` (every legal Wave
target: shroud, opponent hexproof and protection from everything excluded) and, with `:via=wave`, runs only while the
replay's own Wave is alive with a counter (harness doc sections 4, 5 and 12). Measured with the new binary against the
audit's frozen-binary cells (790 jobs). **Equivalence controls:** breaching base 20 / 20 and the untargeted-loop cells
271 / 271 have identical digests, so the measurement is paired.

**Breaching, EE on the play, Wave on round 3** (20 games; base mean K 3.10; held = gauntlet kill later than base;
lock = unkilled by 15; delay = mean k - K with unkilled = 16):

| policy | wave:3 OLD | wave:3 NEW | + R4 loop OLD (uncoupled) | + R4 loop NEW (via=wave) |
|---|---|---|---|---|
| greedy | held 19, delay 1.05 | held 19, delay 0.95 | held 20, lock 20, delay 12.90 | held 20, lock 3, delay 2.70 |
| reserve1 | held 15, delay 0.75 | held 19, delay 0.95 | held 16, lock 16, delay 10.30 | held 20, lock 3, delay 2.70 |
| reserve2 | held 11, delay 0.55 | held 19, delay 0.95 | held 13, lock 13, delay 8.35 | held 20, lock 17, delay 11.10 |
| biggest | held 5, delay 0.25 | held 19, delay 0.95 | held 7, lock 7, delay 4.45 | held 20, lock 17, delay 11.10 |

* **Re-ranking fixes the T3 hold.** Every policy now holds the T3 attack in 19 / 20 games (OLD: reserve2 11 / 20 on Wave alone;
  13 / 20 with the loop, which is the audit's 14.7 figure; biggest 5). The ranking takes the haste granter (Maelstrom Wanderer) first and
  then re-ranks, so counters no longer go to Annoyed Altisaurs that cannot attack once Wanderer is gone. All four
  policies agree on Wave alone because the breaching board is lethal, and every holding policy then spends like greedy
  until it is not. This matches the by-hand audit (Wanderer, then Boarding Parties: 15 / 18 held with 3 counters).
* **With the loop, the policy now decides the outcome, as the USER said it does.** reserve2 and biggest keep a counter
  for the R4 loop and lock 17 / 20. greedy spends its last counters, the Wave fades and is sacrificed, so the loop never
  starts and the gauntlet kills on round 4 (3 locks). reserve1 does the same: its one held counter goes to fading at
  our upkeep, before Opalescence can be cast. The OLD greedy 20 / 20 lock was the S9 bias of section 14.4 (the
  uncoupled loop came free). In the 3 reserve2 games that are not locked, the lethal exception spent the Wave down to 0
  on T3.
* So the USER's line (*"T3 Parallax Wave and stop the haste granters, T4 Opalescence and clear the board"*) is now
  what the harness plays under reserve2, and it holds 17 / 20 on the play.

**Early-loop cells (cellsD, 271): gauntlet still kills by 15.** OLD untargeted `all` / OLD `wave:R:counters=inf` /
NEW targeted loop:

| deck | cells | all | wave:inf | NEW loop |
|---|---|---|---|---|
| auras | 21 | 0 | 21 | 21 |
| beasts | 54 | 1 | 23 | 23 |
| bruna | 45 | 0 | 45 | 27 |
| martyr | 54 | 0 | 0 | 0 |
| soldiers | 30 | 0 | 0 | 0 |
| spirits | 42 | 0 | 20 | 20 |
| whiteknights | 25 | 0 | 18 | 0 |
| total | 271 | 1 | 127 | 91 |

* Auras, beasts and spirits: hexproof creatures the old untargeted loop wrongly exiled now stay and kill through,
  the same as with `wave:inf`. The audit's hand counts (beasts 18, bruna 20) were estimates; the measured numbers are 23 and 27.
* Bruna: 27, not wave:inf's 45. Lightning Greaves (shroud) keeps its creature, but `wave:inf`'s power/attack filter
  also left the aura-swap attacker, which the loop takes. Whiteknights: 0 (wave:inf's filter missed its attackers;
  every one is a legal Wave target).
* This is the audit's "worth E +0.007" over-credit, now removed from the harness. The re-scored E comes with the next
  full run.

**Kill-through cells (cellsA, 68): 60 unchanged, 5 earlier, 3 later.**
* Earlier, from the coupling (goblins gi 0 and gi 7: 7 -> 5; lhc gi 28: 7 -> 6; burn gi 22, biggest: 8 -> 5). The
  replay's Wave spent its last counter and was sacrificed, so the loop no longer runs. The old cells credited a loop the
  game could not have.
* Earlier, from targeting (fivecolour gi 30: 9 -> 8). Lightning Greaves and Progenitus stay on the board.
* Later (dragons gi 1: 10 -> 12; gi 36: 10 -> 11; gi 12: 9 -> 12). All are noncombat kills (Inferno of the Star Mounts
  and others). The coupled loop re-exiles the Wave's earlier exiles, and the gauntlet's goldfish re-searches a
  different board. This is the same non-monotone search as the 48 `loop_EARLIER_kill` cells in 14.7, not a defect.

**Still not modelled (documented in harness doc section 12):** Spirit Mantle's protection from creatures (it would stop
the loop, where the Wave is a creature); adding a card param would change the canonical card-data hash. Ward is taken
as paid. Mother of Runes' response is not modelled. Our own game's Wave counters (56 games) are not carried in. Non-token
1/1s are never vanilla, because the `vanilla_creature` template also covers cards with unmodelled abilities.

### 14.9 v2 preparation (2026-12-02; the replay is NOT launched)

The v2 run (blocking + Wave re-ranking + the coupled loop) is prepared and waits on the open USER question about
evasion card data. Full detail, plan numbers and the launch commands: `logs/control-mode/v2-prep.md`. The facts for the
question are in `logs/control-mode/v2-evasion-hash-facts.md`. Both are committed with `-f`, since `logs/` is ignored.

* **Freeze v2:** src `0324651d384b`, PGO+LTO binary `build/frozen/control-mode/0324651d384b/mtg` (sha `6f82ac116e4e`).
  `logs/control-mode/mapping-v2/freeze.json` exists but is NOT made current. cards.json and `heuristic_defaults.env`
  are byte-identical to v1's copies. `6529abb4a` (heuristic-defaults path) is not on this branch: the binary walks up
  to its frozen copy as v1's does.
* **Re-recorded 200 EE control games** (same seeds and settings, frozen v2 binary, pooled with the v2 40-seed baseline:
  2,800 games, 9.6 min wall):
  * W mean 6.610 (v1 6.725): 21 games earlier, 0 later, 99 / 200 digests identical. The movers are the EE
    own-target prunes.
  * **V10: 2600 / 2600 gauntlet digests identical to v1** (re-ranking and blocking leave goldfish unchanged).
* **Schedule with bodies:**
  * 935 effects (4.67 per game), 695 keys. 642 bodies (3.21 per game), and 208 of them are Presence / Exploration, which
    v1 never logged.
  * About 2.5 bodies out per game from round 6 on, total toughness about 8.4.
  * Bodies are Opalescence (beside a second one), Wave, Enchanted Evening, Presence, O-Ring, Grove and Exploration.
    Utopia Sprawl and Wild Growth are Auras and do not count. Calming Verse is a sorcery.
* **Cost (MEASURED model from v1's passes; upper bound on cells, under-estimate per cell for the blocking arms):**

  | arm | cells | cap none | cap chain |
  |---|---|---|---|
  | each bodies arm (blocking rule + hold / attack-all / no-block control), full + without | 2.84 M | 2,091 core-hours | 1,419 |
  | the no-bodies v1-comparable arm | 0.54 M | 402 | 287 |

  The cause is one prefix per body. Merging bodies that enter in the same round (simultaneous under Opalescence)
  brings arm (a) to 1,248 core-hours, and merging them into the animating event brings it to 736. Neither is built:
  the scope is a USER question (see `v2-prep.md`).
* **Body merges BUILT (2026-12-02, `v2-prep.md` section 5).** `schedule --bodies --body-merge animating` (default):
  the bodies of one round and that round's Opalescence deck-rule effects (loop, land lock) are ONE prefix level; a
  merged effect keeps per-part kinds, so every "without kind X" row removes exactly what it removed before. The merged
  keys are a subset of the unmerged ones (no new cells); E is unchanged whenever the cells are monotone inside a
  round, and otherwise loses only credit for partial-round states no game had (re-scoring v1 that way moves every
  number by < 0.0001). Arm (a) full + without, cap none: **1,046.7 core-hours (43.6 h)** at 40 gauntlet seeds, 525.4
  (21.9 h) at 20. The 736 of the probe needed a -blocker row that left merged bodies in, so it is not reachable with a
  correct row; the brief's "-lock_piece also removes the bodies" reading would be 755.6 (open question, 5.3).
* **Subsamples BUILT:** `--games-subset` (fixed list, `logs/control-mode/subsets/ee50.json`: 50 games, parity-
  stratified) and `--gauntlet-seeds N` on plan / make / assemble / cache-stats, and `se-cost` (the se price from a
  finished run's per-pair values). On v1: 20 seeds cost +6% se on E (+10% on a deck's E_d), 10 seeds +7% / +13%; the
  50-game subset doubles the se. Recommended package (a) 200 x 20 full + without, (b) and (c) ee50 x 20 full, (d)
  200 x 20 full: **807.5 core-hours, 33.6 h wall** (section 5.5 there).
* `control_replay.py`: `measured_cell_ms` memoised per (deck, cap). A plan with bodies had run for 45+ minutes;
  output is byte-identical.
* **Body screens (2026-12-02, `logs/control-mode/v2-screen.md`).** `--body-copy` (default `evasion`): for a gauntlet
  deck that can never attack (th, mazesend) or whose every creature flies (dragonstorm), a body key's cell IS its
  body-free key's cell. Validated on the frozen v2 binary: 876 / 876 body cells with the body-free kill round (831
  digests), 0 / 180 pair E changed. Package 784.8 core-hours (was 807.5). The fold (no body-only prefix levels) moves
  the chain headline by +0.085 and stays off; copying "observed" decks (gods, galadriel, cyclone) failed on held-out
  games. A body arriving after its parent's kill is the existing `implied` rule (`--defer`), exact. Bodies alone delay
  the gauntlet in 37% of first-level cells, which is why the levels cost what they do. **Launch blockers found:** a
  segfault with blocking on (`ApplyFirebreathing`, angels gi 6) and a creature_giving block-enumeration blow-up.

### 14.10 v2 arm (d), the clean v1 bridge: results on the v3 freeze (2026-12-02/03)

Arm (d) = 200 EE control games x 20 gauntlet seeds, the NO-BODIES schedule, full only (`--no-without`), no
`--ctrl-block`, `--cap none`: Wave re-ranking + the coupled loop + v2's own games against v1, no blocking. USER, on the
v2 package: *"For now 1 is fine. This is the work the computer is primarily dedicated to and I would like to get some
real data out of it. i.e. How expensive is this, how well does it work etc."* Outputs (on the host drive):
`logs/control-mode/ee-v2-d-results.json` (not committed, 29 MB), `ee-v2-d-report.txt` / `.json`, `ee-v2-d-vs-v1.txt` /
`.json` (paired comparison, script `ee-v2-d-compare.py`), `ee-v2-d-se-cost.txt`, `ee-v2-d-v6.txt`, the run log
`ee-v2-d-status.md`; v1 cut to 20 seeds: `ee-v1-20seeds-report.txt` / `.json`.

**Freeze v3.** feature/control-mode `20f38eec3` (v2 + ctrl-block-fix), src tree `a732552e3641`, PGO+LTO binary
`build/frozen/control-mode/a732552e3641/mtg` (sha256 `d797606ce9b3`), cards.json `001f68b765ca` (the evasion card data
of `3997c6fb2`; v1 / v2 had `c395111e420f`), heuristic_defaults.env unchanged. `logs/control-mode/mapping-v3` is now
current (`mapping.current`). Launcher `launch_pass_v3.sh` (v2's plus `MTG_RSS_CAP_GB=36`).

**Re-record + baseline (one pooled batch, 2,800 games, 10.3 min, 2.74 core-hours).** The 200 EE control games are
**200 / 200 digest- and W-identical to v2's** (W mean 6.610); the 40-seed baseline is **2600 / 2600 per-game digests
identical to baseline40-v2** (V10 PASS). So neither the ctrl-block-fix commits nor the evasion card data move goldfish
play; nothing to explain. Both schedules rebuilt (`logs/control-mode/schedule/v3/`): effects identical to v2's.

**Cost.**

| | cells | cpu (core-hours) | wall |
|---|---|---|---|
| plan (MEASURED model from v1's passes; cap none) | 196,990 needed | 145.74 | 6.07 h |
| plan, cap chain (for the cost rule) | | 102.88 (none / chain 1.42x < 2x: **cap none**) | 4.29 h |
| expected range (ctrl-block-fix arm-(c) calibration 0.83x .. 1.71x, defer ~0.985) | | ~119 .. ~245 | |
| pass 1 (`--defer`) | 74,127 | 90.15 | 4 h 20 min (24/24 throughout) |
| pass 2 | 48,035 | 56.76 | 2 h 24 min |
| pass 3 | 29,888 | 19.13 | 49 min (+19 min queued on BOX.lock behind another holder) |
| pass 4 | 7,927 | 4.46 | 12 min |
| pass 5 | 1,975 | 2.12 | 5.5 min |
| pass 6 | 1,811 | 1.97 | 5 min |
| **total** | **163,763 (0.83 of planned)** | **174.6 (1.20x the plan)** | **7 h 56 min of batches** (8 h 20 min launch to finish) |

* The v1 model projected 84.5 core-hours for pass 1's own cells: actual 1.07x. After pass 1, `plan --cost-from
  d_pass1` put the remainder at 90.3 (none) vs 70.1 (chain), 1.29x, so cap none stayed; passes 2-6 took 84.4.
* The plan counts every needed cell; `--defer` ran 0.83 of them (as in v1), so the 1.20x is a per-cell excess over
  v1's model of roughly 1.4x, partly offset by the skipped cells. The total sits in the lower half of the range.
* Slow games: 3,115 over 30 s; the longest ~16.4 min (hinata gi 13); the most by deck hinata 833, snow 509, beasts 349,
  extraturns 313.
* **Memory:** pass 2 peaked at 27.4 GB RSS, past 3/4 of the 36 GB cap (25 `[rss-cap]` warnings), with all 24
  workers on extraturns cells at once (~1.1 GB per game). Pass 3 reached 24.4 GB; the others stayed under 10 GB. No
  abort, but a pass that pools more extraturns cells, or a bodies arm, could reach the cap.

**Quality (chain form, the headline reading: reserve2 Wave, FoV per matchup; paired by control game against v1
re-assembled at the same 20 seeds).**

| | E | E prefix | W | E - W | race win (chain, all-deck) |
|---|---|---|---|---|---|
| v1 at 20 seeds | 5.997 +- 0.099 | 6.130 | 6.725 | -0.728 | 29.2% |
| **arm (d), v3** | **5.822 +- 0.096** | 5.946 | 6.610 | -0.788 | 31.4% |
| paired delta | **-0.175 +- 0.041** | -0.184 +- 0.035 | -0.115 | **-0.060 +- 0.032** | |

* About two thirds of the E drop is W: the re-recorded control games end 0.115 rounds sooner (the EE own-target prunes,
  already in v2; 21 games earlier, none later). The control credit itself, E - W, improves by 0.060 +- 0.032 (1.9 se);
  on the 179 games whose W did not move, E falls 0.059 +- 0.025. That is what re-ranking + the coupled loop buy on the
  same games.
* **Every one of the 65 gauntlet decks' E_d falls** (median about -0.17; paired se 0.03-0.06 per deck). Largest: snow
  -0.375, extraturns -0.327, shadowborn -0.301, landfall -0.265, cyclone -0.255, hinata -0.248, pd -0.244. Smallest:
  edf -0.059, mazesend -0.071, jumbo -0.074, auras -0.090, sea -0.090, creature_giving -0.096. All 65 deltas are
  negative; 61 are past 2 se.
* Readings: (a) 5.822, (b) per matchup 5.816, (c) clairvoyant 5.807, (d) greedy 5.851. **The Wave policy order
  reversed:** in v1 greedy beat reserve2 by 0.023 (with the uncoupled loop handing greedy a free loop, 14.4); with the
  coupled loop reserve2 beats greedy by 0.029, and per matchup 39 of 65 decks now choose reserve2 (v1 at 20 seeds: 7;
  at 40: 5). This is the direction the S9 caveat predicted.
* se: 0.0955 (seeds fixed), 0.094 crossed; median per-deck E_d se 0.117 (`se-cost`).
* The arms differ in cap: v1 ran the chain cap, (d) cap none. v1's V7 put the consumer-term effect of the cap at
  <= 2e-5 on every reading, so the comparison is not confounded by it.

**Validation.**
* **V6 PASS:** 390 / 390 screened cells (6 per gauntlet deck, random, from (d)'s own keys and the first 20 seeds) run
  anyway give k_ctrl == K_s, digests identical in 390 / 390.
* V7: not applicable (cap none, every cell at 15).
* **V10 PASS** (above).
* **V12:** E from the first effect alone 6.029 (74% of E - W; v1 at 20 seeds 6.232, 68%); up to the first Parallax
  Wave effect 6.141 (60%; v1 6.327, 55%). The early Wave carries a larger share of the control value than in v1.
* Census: 1.47 effects per game (v1 1.51), 62 dropped at or after W; lookups 603,850: measured 380,553, screened
  180,037, implied 43,260; 109,758 locks at 15. The v3 cache holds 163,763 cells, every one reusable by a later 40-seed
  extension (gi 20-39 only) or by any consumer sharing a key.
