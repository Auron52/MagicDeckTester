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
| THREAT | Emrakul, Kozilek, Ulamog, Eye of Ugin (live: none of ours in play) | 1 | Emrakul > Kozilek > Ulamog > Eye |
| UNTAPPER | Awakening, Wilderness Reclamation | all | -- |
| KEEPER | Omnath, Kruphix, Horizon Stone | 1 if none of ours in play, else 0 | Omnath > Kruphix > Horizon Stone |
| DEAD | a 2nd non-Eldrazi legend (Eye / Kruphix / Omnath / Boseiju) with one ours or an earlier copy in hand | 0 | -- |

Shed order (first to go): DEAD > unclassified > extra Emrakul copies > lands beyond quota (worst first) > ramp beyond
quota > extra keepers > an unkept Ulamog > an unkept live Eye > an unkept Kozilek > then the quota cards: ramp > lands
beyond the first > the keeper > the threat > the first land > untappers last. Ties: the later hand copy first.

Agent readings the USER may amend: the unkept Eye between Ulamog and Kozilek; the order inside the quota cards;
Omnath as the preferred keeper; a 2nd Emrakul / Kozilek is not dead (recasting is the extra-turn loop).

Mechanism: the full ranking goes through `CleanupDiscardRankingWithOrder` (staged / required-piece protections stay
engine-enforced). The executor's cleanup and every rollout take index 0, the house mechanism for every bucket
precedent (`MTG_DISCARD_NODE`; `CleanupDiscardSearchWidth` stays 1), so the buckets decide which cards survive and the
search plays the lines they make. Re-asked after each shed (a shed Kruphix moves the blue-source rule). Human play
unchanged.

## 2. The main-2 Eldrazi deferral -- `MTG_KEEPMANA_M2_DEFER` (A) / `MTG_KEEPMANA_M2_DEFER_OMNATH` (B), DEFAULT OFF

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

The alternative bank (only pure-{G} lands before combat when the restricted main is coming, as for a real second main)
trades (1)-(2) for Omnath missing +1 per Pool / Chamber on every deferral turn, so it was not taken.

## 3. Measurement

(see below)
