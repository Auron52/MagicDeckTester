# s12fix-manaland: the early land-drop prune counts MANA, with per-deck thresholds

Commits: 79aa2e39bd (code + tests), then this record.

Branch `wip/s12fix-manaland`, base `origin/wip/ctl-int13ke` (f524afc7ec). Nothing built (INFERENCE FIRST); syntax-checked
through the lane (below). The flag stays **DEFAULT OFF**.

USER rulings this implements (verbatim):
- 2027-01-02: *"I guess rather than lands we should probably make the thresholds mana if that isn't what you are doing
  already."* It was not: the premise counted L = our LANDS on the battlefield (DuelBase.h `duelland::Premise`, base
  lines 181-184).
- 12-31 night (set10 FIX-BRIEF): *"there should be three thresholds. Something like a number of lands you should always
  play up to, a number of lands you would ideally like to play but would search if they have something that can punish
  you and finally the point at which it is probably unnecessary to play so we can hold more freely."*; *"You should at
  least be able to land some important threats before you consider holding lands."*

## 1. The premise counts standing mana (DuelBase.h namespace duelland; DuelProviders.cpp `duelland::StandingMana`)

**Mechanism before:** `Premise` compared `L` (lands we control) with `{always, ideal}`. A Stompy board of 2 Forests + 3 elves
read "2", the same as 2 bare Forests; an EE board with a Sprawled Forest read one less than its mana.

**Now:** `M = duelland::StandingMana(s, me)`: the mana our permanents make at our NEXT main phase.
- **Reused engine reading, no second estimator.** Per source it calls the same two functions `AvailableManaPool`
  (ManaPayment.cpp:8910) credits with: `ManaDefOf` (mana grants, Living Plane's land tap-sickness, an opposing Karn's lock)
  and `PermanentManaYield` (SpellEffects.h:49391: land Auras -- Utopia Sprawl, Wild Growth -- via `LandAuraBonus`; storage
  and depletion lands; Islandized lands; SCALED dorks -- Priest of Titania, Elvish Archdruid via `ScaledDorkCount`, the
  engine's own live Elf count; Arbor Elf's Forest gate). The source set is `IsBaselineManaSource` (basic-land template,
  mana dork, mana rock), the same one `AvailableManaPool` walks.
- **What differs from `AvailableManaPool`, because the question is "next main", not "now":** a TAPPED source counts (it
  untaps); a SUMMONING-SICK mana creature counts (by our next main it has been ours since the turn began); an uncracked
  FETCH land counts 1 (its template has no mana ability; by our next main it is the land it fetches).
- **Excluded one-shots:** sacrifice-for-mana permanents (`sac_for_mana_amount > 0`: Lotus Petal, Treasure, Lotus Bloom),
  and everything `AvailableManaPool` adds on top of the per-source walk (sac-outlet fodder, on-demand cracks, floating mana).
  Rituals (Seething Song) and Simian / Elvish Spirit Guide are cards in HAND, never permanents, so they never enter the
  count. (Lotus Petal / Gaea's Cradle / the Spirit Guides are not in cards.json today; the exclusion is by parameter, so a
  future Petal is excluded automatically. A future Cradle is counted by whatever yield the engine gives it.)
- **Known gap:** a summoning-sick body that taps only through a mana GRANT (Brightcap Badger) is still skipped, because
  `ManaDefOf` asks `GrantedBodyCanTap`. No small-set deck has a grant.
- **The land in hand does NOT raise the count.** The drop under consideration is what the rule decides; M is the current
  mana WITHOUT it, compared with the thresholds ("a number you should always play UP TO": below `always`, this drop is what
  gets there). So with Stompy {3, 4}: 2 Forests + Llanowar (M = 3) is forced (between always and ideal, no punisher);
  2 Forests + 2 elves (M = 4) holds freely.
- Everything else is unchanged: flag `MTG_DUEL_EARLY_LAND` DEFAULT OFF (heurarm `DUEL_EARLY_LAND`), the punisher hook
  (`LandDropPunisher` / `OpponentPunishesLandDrop`), "play the land, do nothing more" stays offered (only the no-land cast
  plans and the no-land idle pass are pruned), which land stays searched, the landfall-hold exception (Searing Blaze), human
  play and the unpruned audit. Generic thresholds keep their env names and defaults, now in mana:
  `MTG_DUEL_LAND_ALWAYS` (2), `MTG_DUEL_LAND_IDEAL` (3).
- Also fixed: HeuristicArm.h's DUEL_EARLY_LAND comment claimed a turn limit ("first MTG_DUEL_EARLY_LAND_TURNS (3) turns")
  that the code never had (noted by s12fix-vote); it now describes the mana thresholds.

## 2. Per-deck thresholds (the existing hook `DuelBase::EarlyLandThresholds`)

s11fix-vote had already added the provider hook (`virtual duelland::Thresholds EarlyLandThresholds(const GameState&)`,
generic default `duelland::DefaultThresholds()`), with per-deck overrides in land units. I kept the hook (no second one) and
changed the overrides to the brief's **PLACEHOLDER mana values, marked in each header as awaiting the USER's numbers**:

| Deck | old (lands) | new placeholder (mana) always / ideal | notes from the list |
|---|---|---|---|
| Stompy Surprise (StompyDuel.h) | 2 / 3 | 3 / 4 | see Q1: elves reach 4 mana on T2-T3, then holding is "free" |
| Merfolk (MerfolkDuel.h) | 2 / 3 | 3 / 4 | no mana creatures, so mana = lands; curve 1-3 (Sink into Stupor 3); Aether Vial counters are not mana. Looks right. |
| Enchanted Evening (EnchantedEveningDuel.h) | 3 / 4 | 3 / 5 | Sprawl / Wild Growth now count. Presence 3; Opalescence, Parallax Wave, Calming Verse, Force of Vigor 4; Enchanted Evening 5. Looks right. |
| Unpredictable Cyclone (CycloneDuel.h) | 3 / 5 | 4 / 6 | lands only (fetch = 1, Myriad Landscape = 1). Cyclone 5 + a spare {U}/{2} to cycle = 6. See note C. |
| Midrange Burn (MidrangeBurnDuel.h) | 2 / 4 | 3 / 4 | lands only; see note B (Fireblast). |

**Note B (Midrange Burn, Fireblast):** Fireblast's alternative cost sacrifices two MOUNTAINS; that wants Mountains on the
battlefield whatever the mana, and a mana count cannot see it. With 18 Mountains + 4 Fiery Islet, `always` 3 usually means 2+
Mountains out. Burn also has little reason to hold lands at all (the one real reason, Searing Blaze landfall, is the
encoded exception) and Chandra's Incinerator ({5}{R}, reduced by noncombat damage) and a Fireblast turn both want more lands,
so a higher `ideal` (5-6) would be defensible. Placeholder kept.

**Note C (Cyclone):** `always` 4 means Cyclone always makes its drop up to 4 lands, which spends lands it might keep as
Brainstorm / Ponder put-back fodder (4 + 4 copies) -- the s11fix-vote record already lists this as "considered, not encoded".
Seething Song is a one-shot and correctly not counted, so "3 lands + Song = Cyclone" does not lower M; the thresholds
therefore describe the no-Song route. X-cost / Remand sinks do not change this. Placeholder looks reasonable.

## 3. Unit tests

- New: `test/unit/test_s12fix_manaland.cpp` (registered in CMakeLists.txt):
  - StandingMana: basics; a tapped land; Llanowar + a summoning-sick Mystic; Forest + Sprawl (+ Wild Growth); Priest of
    Titania with 3 Elves = 3 (+1 +1 +Forest = 6); Sol Ring 2; an uncracked Scalding Tarn = 1; the opponent's permanents
    count only for the opponent.
  - One-shots: Seething Song in hand adds nothing; Lotus Petal excluded (checked only when cards.json has it).
  - Premise verdicts in mana: below always forced (punisher or not); between forced / searched-with-punisher; at ideal 0;
    a Sprawled board; lands in hand never count; not-applicable cases (no land in hand, drop made, landfall hold); flag OFF.
  - Per-deck thresholds of the five small-set classes and the generic default {2, 3}.
  - The seq 32 / seq 15 premises through `StompyDuel`'s own thresholds.
- Updated: `test/unit/test_s12fix_vote.cpp`'s seq 32 case used Stompy {2, 3} as LANDS; with mana its board reads 3, so the
  case now uses the placeholder {3, 4} (same verdict: forced). `test_s11fix_vote.cpp`'s premise case uses only basic lands
  (mana = lands), so it is unchanged and still holds.

Syntax check (lane, 1 slot; ctl-int13k's Release compile commands with include dirs rewritten to this tree, PCH dropped;
`build/scratch/s12fix-manaland/syntax.py`): **clean** -- test_s12fix_manaland.cpp, test_s12fix_vote.cpp and
src/ai/duel/DuelProviders.cpp (which includes DuelBase.h and all five changed deck headers) each rc=0, 0 errors. Not built,
not run: the parent's combined build runs the unit tests.

## 4. Repro: S10r__Stompy__EE__01 seq 32 (set11 FIX-QUEUE #2; logs/duel/set11-review/EE-Stompy.md)

Manifest: `build/scratch/s12fix-manaland/r32/manifest.json` (the set11 job, `"stop_after_round": 3`). Command:

    bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 MTG_DUEL_EARLY_LAND=1 MTG_NCK_TRACE=1 \
      <binary> --batch build/scratch/s12fix-manaland/r32/manifest.json --threads 1 \
      --cards-json build/scratch/duel/set11/cards.json --game-log-dir <dir> --game-trace-dir <dir>

**Expected with MTG_DUEL_EARLY_LAND=1 (the combined build):** on Stompy's (A) T3 main 1, M = 3 (Forest, Forest, Llanowar
Elves), Stompy {3, 4}, EE's list has no land-drop punisher -> Premise 1 (forced): the `<pass>` and `land= + Archdruid` /
`land= + Mystic` candidates are not offered; Forest is played (the vote then picks among `land=Forest`, `+ Mystic`,
`+ Archdruid`, `+ Mystic + Archdruid`; on set11's values `land=Forest + Archdruid`). Without the flag nothing changes (the
s12fix-vote idle yield is the default-on search-side fix for the same position).

Replay run here on `build/scratch/int13kd/mtg-int13kd` (it does NOT contain this branch: it still counts LANDS with Stompy
{2, 3}; at seq 32 L = 2 gives the same verdict, forced, so it exercises the same host path): rc=0, 1 slot, ~50 min wall
(08:58-09:48 UTC). Traces: `build/scratch/s12fix-manaland/r32/trace/`, nc-k lines in `r32/batch.err`.
- **The set11 seq 32 position does not recur on int13k-d.** At T2 (set11 seq 15) Stompy now plays `land=Forest + Elvish
  Mystic` (nc-k pick=1 of 12; the s12fix-vote idle yield is in), where set11 played Forest alone. So Stompy's T3 board is
  Forest, Forest, Llanowar Elves, Elvish Mystic, with Forest + Worldly-Tutored Elvish Archdruid in hand.
- **T3 main 1: Forest + Elvish Archdruid played** (`T3 MAIN_1 PLAY_LAND Forest`, `CAST_SPELL Elvish Archdruid`). All 8
  worlds proposed `land=Forest + 0:Elvish Archdruid` (agree0=8, cands=1), so the vote had nothing to prune: the prune was
  not load-bearing here. EE played Temple Garden + Wild Growth, Forest + Sterling Grove (-> Parallax Wave), Forest +
  Enchantress's Presence + Wild Growth; nothing of Stompy's was removed.
- **Under THIS branch (mana):** that T3 board is M = 4 = Stompy's placeholder `ideal` -> Premise 0 (hold freely): the
  prune would not fire, and the search's own 8/8 choice (the same Forest + Archdruid) stands. On int13k-d's land count (L = 2
  < ideal 3, forced) it fired without effect. The set11 board itself (M = 3, forced -> Forest played) is covered by the unit
  test `S10r__Stompy__EE__01 seq 32` in test_s12fix_manaland.cpp; the replay cannot reach it any more.
- For the combined build: the same manifest with MTG_DUEL_EARLY_LAND=1 should show the same T2 / T3 plays (the prune stays
  inert at T3 because M = 4). A position that exercises the mana premise live needs a board with M < ideal and a held land.

## Open USER questions (defaults taken, work not blocked)

- **Q1 (the thresholds' values):** the five per-deck values are the brief's placeholders (table above); the USER's numbers
  replace them. Default: the placeholders, flag OFF.
- **Q2 (creature mana against sweepers):** M counts mana creatures at full value, as the ruling says "mana". Stompy's mana is
  mostly elves: two Forests + two dorks = 4 = its `ideal`, so from T2-T3 Stompy may hold lands "freely" (the search decides).
  Against Toxic Deluge (Cyclone) or Parallax Wave (EE exiles creatures) that creature mana can vanish in one turn, and a held
  Forest is then the missing mana. Options: (a) keep full value (default); (b) count creature mana only when the opponent's
  list has no creature sweeper / mass exile, or at a discount; (c) raise Stompy's `ideal` (e.g. 6) instead. Stompy gains
  little by holding a land (no Brainstorm, no landfall), so (c) is cheap. Default (a), no change until the USER answers.
