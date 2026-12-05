# Keep Mana provider play changes: discard KEEP buckets + the main-2 Eldrazi deferral (2026-12-04)

Branch `keepmana-prov` (local, from `keepmana-perf` d37765765). Code: `KeepManaProvider` in
`src/ai/DecisionProviders.{h,cpp}` (sections "discard KEEP buckets" and "the main-2 Eldrazi deferral", each with its
rule and argument at the definition), heurarm slots in `src/ai/HeuristicArm.h`, unit tests
`test/unit/test_keep_mana_provider.cpp`.

USER rulings (2026-12-04, verbatim):
- *"I would implement a simple bucketing anyway, because the search will find lines where it helps. I haven't seen
  your draft yet, but I think it is clear you want Mana, a threat or threat searcher, untapper(s) and at least one
  thing that that keeps mana."*
- *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when Omnath might
  need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still potentially a
  solid way to handle this without any significant increase in the search cost."*
- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."*

## 1. Discard KEEP buckets -- `MTG_KEEPMANA_DISCARD_BUCKETS` (heurarm, DEFAULT ON)

Quotas of what to KEEP, counted net of our battlefield; only the overflow is shed first.

| bucket | members (by params) | quota | kept first |
|---|---|---|---|
| MANA: lands | every land except Eye of Ugin | next two turns' drops = 2 + 1 per Exploration in play | a blue source (Breeding Pool, a fetch that finds an Island) while a live Kruphix is in hand and no blue source is ours; then Forest / Boseiju > Breeding Pool > Misty Rainforest > Simic Growth Chamber > Myriad Landscape |
| MANA: ramp | Search for Tomorrow, Nature's Lore (land_search_on_resolve), Exploration | all while lands in play < 7, else 0 | -- |
| THREAT | Emrakul, Kozilek, Ulamog, Eye of Ugin (live: none of ours in play) | 1 | Emrakul > Eye > Kozilek > Ulamog (1a) |
| UNTAPPER | Awakening, Wilderness Reclamation | 2 net of ours in play (1a) | Awakening > Reclamation (1a) |
| KEEPER | Omnath, Kruphix, Horizon Stone | 1 if none of ours in play, else 0 | Omnath > Kruphix > Horizon Stone |
| DEAD | a 2nd non-Eldrazi legend (Eye / Kruphix / Omnath / Boseiju) with one ours or an earlier copy in hand | 0 | -- |

Shed order: see 1a (the amended order is the only one since 2026-12-05). Ties: the later hand copy first.

Agent readings the USER may amend: the order inside the quota cards;
Omnath as the preferred keeper; a 2nd Emrakul / Kozilek is not dead (recasting is the extra-turn loop).

Mechanism: the full ranking goes through `CleanupDiscardRankingWithOrder` (staged / required-piece protections stay
engine-enforced). The executor's cleanup and every rollout take index 0, the house mechanism for every bucket
precedent (`MTG_DISCARD_NODE`; `CleanupDiscardSearchWidth` stays 1), so the buckets decide which cards survive and the
search plays the lines they make. Re-asked after each shed (a shed Kruphix moves the blue-source rule). Human play
unchanged.

### 1a. The USER's amendment (2026-12-05) -- the only path (the lever `MTG_KEEPMANA_BUCKETS_AMEND` is DELETED)

The USER gave these rules, so they are the ruled policy, not a lever: the parent made them the only path on 2026-12-05
("delete, don't lever"; the old order and its heurarm slot are gone). The A/B below is the evidence it costs nothing.

USER, verbatim: *"I would keep a singletone Eye over quite a few things. It can even help with mana, so it should fill
that bucket when we are doing okay on mana, but it probably should not be prioritized over a singleton Emrakul. We only
need 2 untappers generally."* / *"Also, I wouldn't deprioritize Myriad landscape unless we have a fair amount of mana
out. When it is earlier the card is pretty strong."* / *"For Eye of Ugin I would still try to have at least 5 non-eye
lands, but I guess that means that our 6th could be eye."* / *"Awakening should actuallly be top priority and kept
over Wilderness Reclamation, since it gives 2 additional taps. The Myriad Landscape adjustment seems okay unless we
are lacking in untappers. In that case I would keep it as-is to fetch more mana."*

Encoded (the rule text is at the definition in `DecisionProviders.cpp`):
- threat Emrakul > live Eye > Kozilek > Ulamog;
- the live Eye takes a land-quota slot only as our 6th land or later (non-Eye lands in play + non-Eye lands kept ahead
  of it >= 5; never ahead of the Kruphix blue source), otherwise it is a threat candidate only;
- untapper quota 2 net of the untappers we control, Awakening kept before Wilderness Reclamation;
- Myriad Landscape first among lands (after the blue rule) below 5 lands OR while untappers are short (in play + in
  hand < 2); last only at 5+ lands with the untapper quota filled;
- shed: dead > unclassified > extra Emrakul > lands / ramp / untappers / keepers beyond their quotas > an unkept
  Ulamog > Kozilek > Eye > the quota cards (ramp > lands past the first > keeper > threat > first land > untappers).
Unit cases: four `Keep Mana bucket amendment:` test cases in `test_keep_mana_provider.cpp`, one per rule.

Held-out A/B (`build/scratch/kmm2/bk/`, binary 6643fe5ca, one pooled batch, 200 g/shape, d3 b10 s87001 / d5 b20
s88001 / 2HG d5 b20 s89001, m2 levers off), new vs old buckets:

| shape | avg win turn | faster / slower | play-moved | units |
|---|---|---|---|---|
| d3 | 6.0200 -> 6.0150 (-0.0050) | 1 / 0 | 7 / 200 | 1.002x |
| d5 | 6.0200 -> 6.0150 (-0.0050) | 1 / 0 | 7 / 200 | 1.006x |
| 2HG | 6.2700 -> 6.2700 (0.0000) | 0 / 0 | 13 / 200 | 1.014x |

No slower game, so no d8 b0 replay is owed. The bucket binary with the lever off is base-identical (an isolated
replay of the one pooled-batch digest mismatch matched; that mismatch was the cross-job cache leak in
`keepmana-m2-defer.md` section 5). The units rise (+0.2% / +0.6% / +1.4%) is not separated from that leak's noise (a leak hit
moved one game's units by 0.1%); read it as "small, not shown to be zero".

## 2. The main-2 Eldrazi deferral -- `MTG_KEEPMANA_M2_DEFER` (A) / `MTG_KEEPMANA_M2_DEFER_OMNATH` (B), DEFAULT OFF

**Superseded in shape by `docs/design/keepmana-m2-defer.md`** (one plan, deferred actions timed after combat; the
untapper lever; the split-tap bank rule; the five-arm A/B and its d8 b0 attribution). **Since 2026-12-05 (m2 #4) B+U
is the DEFAULT**: one lever `MTG_KEEPMANA_M2_DEFER_OMNATH`, DEFAULT ON (Omnath turns; Eldrazi, Eye tutor and
untappers after combat); variant A and the separate untapper lever are deleted (keepmana-m2-defer.md section 6). The
text below is the 2026-12-04 design.

- **Main 1** (`CollectedActionAllowed`): on a deferral turn no Eldrazi hand cast and no Eye of Ugin {7},{T} tutor.
  A = every turn; B = only while an Omnath of ours can attack this turn (summoning sickness only, so the answer is the
  same before and after combat).
- **The post-combat main** (the deck-owned restricted main, `RestrictedSecondMainLive`): opens on a deferral turn
  whenever a deferred action is payable there (untapped sources + the floating / retained pool against the effective
  cost, the Eye's {2} included; or an untapped Eye with {7}). A pure function of the post-combat state, so the
  executor and the rollout agree by construction.
- **Its menu** (`RestrictedSecondMainAdmits`): the deferred actions (plus the host's idle pass); once a Kozilek of ours
  entered this turn, everything (its four cards, and any old card the new mana makes castable). Mid-phase, once no
  deferred action is payable any more, the engine's filter stands down (it is gated on the same predicate) and the
  full menu is offered -- cost only, never a loss.

### Soundness (goldfish), line by line against single-main play

- Nothing in the list reads combat except Omnath's power (green in our pool) and the attackers. The Eldrazi have no
  haste; their cast triggers are timing-neutral within the turn (Emrakul's extra turn follows this turn from either
  main; Ulamog's exile hits goldfish permanents; Kozilek's cards are castable post-combat because the menu opens
  behind it; the Eye's find is itself a deferred action).
- A main-1 line [prefix, deferred, suffix] maps to main 1 = [prefix + the independent suffix], main 2 = [deferred +
  the dependent suffix]. Only Kozilek's draw creates dependent options, and the menu opens fully behind it.
- Mana: the Eldrazi and the Eye are all-generic, so any retained mana pays them. The pre-combat Omnath bank is
  unchanged (the restricted phase does not set `uses_second_main`, so `PerformPreCombatGreenBank` still banks every free
  {G} source, Breeding Pool and Simic Growth Chamber included): Omnath attacks with the green a main-1 cast would have
  spent, and the retained green pays the cast afterwards.

### What can still be lost (the mana that empties between phases)

1. **Simic Growth Chamber** (the USER's named risk): banked before combat it makes {G}{U}; Omnath keeps the {G}, the
   {U} empties unless Kruphix / Horizon Stone converts it -- one mana the main-1 cast could have used.
2. **Breeding Pool** banked as {G}: a Kruphix that a main-2 Kozilek draws can lack its {U}.
3. **Main-1 leftovers**: a two-mana tap paying a one-mana main-1 spell floats one that empties at the end of main 1.
4. Variant A on a turn with no attacking Omnath gains nothing (nothing reads combat) and pays the costs above.
5. **Kozilek's draw no longer feeds the attack** (added in review; NOT a mana-emptying loss, and the "line by line"
   argument above misses it): in single-main play a main-1 Kozilek's four cards can add {G} before combat -- a drawn
   land played with the drop still open, or a Search for Tomorrow / Nature's Lore putting an untapped Forest in --
   and the pre-combat bank turns that {G} into Omnath power. Deferred, those cards arrive after combat. So on a
   variant-A/B turn with an attacking Omnath, a Kozilek line loses up to the {G} its draws would have made. The same
   holds for an Eye -> Kozilek line. (Kozilek is a 1-of, so the exposure is small; the measurement below is the test.)

The alternative bank (only pure-{G} lands before combat when the restricted main is coming, as for a real second main)
trades (1)-(2) for Omnath missing +1 per Pool / Chamber on every deferral turn, so it was not taken.

## 3. Measurement

**Run.** One pooled `mtg --batch` (`build/scratch/kmprov/ab/ab.json`, built by `kmprov/mkab.py`; binary = commit
`16786c497`, Release, cores 0,4, 2 threads), 720 games: 6 arms x {standard d3 b10, 60 games, seed 81001,
`ignore_play_profile`; standard d5 b20, 40 games, seed 82001; 2HG d5 b20 (30 life, 2 heads), 20 games, seed 83001}.
Held-out seeds (none of 2002/3003/95001/96001/91001). All three levers are set explicitly per job. base = branch tip
with every new lever off. Horizon `max_turns` 8; a game not won by T8 scores 9, as in the batch's own avg.

### Quality (avg win turn, paired per game against base)

| arm | d3 b10 (60) | d5 b20 (40) | 2HG d5 b20 (20) | games moved, turn (faster / slower) |
|---|---|---|---|---|
| base | 6.2000 | 6.1750 | 6.4500 | -- |
| +disc buckets | 6.2000 | 6.1750 | 6.4500 | 0 / 0 (play moved in 1 game per shape, same win turn) |
| +m2 A (always) | **6.1833** | **6.1500** | **6.4000** | 4 / 1 |
| +m2 B (Omnath) | 6.2000 | 6.1750 | 6.4500 | 0 / 0 (play moved 9/60, 10/40, 8/20) |
| +disc +m2 A | 6.1833 | 6.1500 | 6.4000 | 4 / 1 (the same games as m2 A) |
| +disc +m2 B | 6.2000 | 6.1750 | 6.4500 | 0 / 0 |

The games that moved (A, and A with disc, identical): d3 gi24 7->6, d3 gi42 9 (no win by T8)->8, **d3 gi43 7->8
(slower)**, d5 gi15 7->6, 2HG gi3 8->7. Net per shape: -1 game-turn in each (d3 -0.0167, d5 -0.025, 2HG -0.05).
Non-wins common to every arm (pre-existing): d3 gi17, gi35; d5 gi19; 2HG gi14.

### Cost (the gate metric is units; thread-wall ms is shown but is NOT usable here)

| arm | d3 units/g | d5 units/g | 2HG units/g |
|---|---|---|---|
| base | 135,554 | 282,851 | 234,526 |
| +disc | 133,345 (0.984x) | 250,858 (**0.887x**) | 226,563 (0.966x) |
| +m2 A | 135,406 (0.999x) | 295,231 (1.044x) | 274,840 (**1.172x**) |
| +m2 B | 141,806 (1.046x) | 296,802 (1.049x) | 262,968 (1.121x) |
| +disc +m2 A | 133,797 (0.987x) | 264,720 (0.936x) | 266,826 (1.138x) |
| +disc +m2 B | 139,903 (1.032x) | 265,849 (0.940x) | 254,526 (1.085x) |

Thread-wall ms/game (d3 / d5 / 2HG): base 11,585 / 24,149 / 22,903; disc 11,352 / 13,002 / 21,856; m2a 7,291 / 15,126 /
25,126; m2b 7,653 / 20,742 / 25,154; discm2a 10,672 / 21,377 / 25,418; discm2b 12,479 / 21,139 / 24,790. These swing up
to 1.9x between arms whose play is identical (base vs disc at d5: 1 game moved, 0.887x units, 0.54x wall). The host's
load average was ~38 throughout (other sessions), so the wall column measures contention, not the change. Units are
the comparison.

### Slower and faster games at `--depth 8 --budget-ms 0`

| game | base A/B | m2 A A/B | base d8 b0 | m2 A d8 b0 | m2 B d8 b0 |
|---|---|---|---|---|---|
| d3 gi43 (the one slower game) | 7 | 8 | 7 | **7 (recovers)** | -- |
| d3 gi24 (faster) | 7 | 6 | 6 | 6 | 6 |
| d5 gi15 (faster) | 7 | 6 | 6 | 6 | 6 |
| 2HG gi3 (faster) | 8 | 7 | 7 | 7 | 7 |
| d3 gi42 (faster) | 9 | 8 | unfinished (>30 min, killed) | -- | -- |

Single-game repros through `mtg --batch` with `seed = base + gi`, `game_index = gi` (`build/scratch/kmprov/rep/`).
The pairing was checked by replaying d3 gi43 at d3 b10: base 7, m2 A 8, as in the A/B. **The one slower game
recovers**, so no shuffle salts were needed. **Every faster game ties base at d8 b0.** So m2 A's gain at the
shipped budgets is a finite-budget effect, not a line base cannot find. d3 gi42 at d5 b20: base 9, m2 A 8, m2 B 9.
Its logged d3 b10 games (`rep/g42_*`) diverge at T3, before any Eldrazi is in hand (base plays a land only; m2 A
casts Wilderness Reclamation), so the difference comes from the deferral inside the rollouts changing the values,
not from a deferred cast.

### Reading

- **Discard buckets (DEFAULT ON, USER-approved):** play-neutral on win turns in all three shapes (one game per shape
  discards differently, same win turn), and **cheaper**: 0.984x / 0.887x / 0.966x units. The units fall beyond the one
  moved game because the rollouts and bottom trials discard too.
- **m2 B (Omnath only):** no game moved its win turn in any shape. It costs 1.046x / 1.049x / 1.121x units. Nothing is
  gained.
- **m2 A (always):** -1 game-turn per shape (4 faster, 1 slower, and the slower one recovers at d8 b0). It costs
  0.999x / 1.044x / 1.172x units, 0.987x / 0.936x / 1.138x with the buckets. The faster games all tie at d8 b0, so this
  is the deferral spending a finite budget better (or luckily), not a new line. The samples are small (120 games per
  arm), so the -1 per shape is not a result yet.
- **Lossy?** Both m2 variants restrict main 1. The section 2 losses (Chamber's {U}, Pool's {U}, main-1 leftovers,
  Kozilek's draws not feeding Omnath) are real at unlimited budget. None of them cost a game at d8 b0 in this sample.
  By the completeness invariant the m2 levers are therefore LOSSY narrowings, not sound folds. They stay default OFF,
  and adopting one is the USER's main-1/main-2 call.


### Validation

- Unit: `mtg-test` (Release, this branch) **4583 / 4583 test cases pass**, including the 7 new
  `test_keep_mana_provider.cpp` cases. Commit `16786c497`'s test file did not compile; the fixes are in the test only
  (`m_required_pieces` is already a pointer, `Library` has no initializer-list insert or `clear`, and
  `EffectiveSpellCost` has no default argument through `SpellEffects.h`). One assertion was wrong, not the code: behind a
  main-2 Kozilek, ApplyPlan's draw continuation already casts the old-hand Search for Tomorrow and plays a drawn Forest,
  so the test now accepts "cast or offered" and checks that the drop was used.
- Scenarios: `test/scenarios.sh` on the A/B binary, **698 passed, 0 failed**.
- Smoke: not run here (the parent runs it once on the combined branch).
- The A/B binary was built from `16786c497`. The later commit changes only the test file, this doc, and a comment in
  `DecisionProviders.cpp` (loss (5)), so the measured binary is the current play.
