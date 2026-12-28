# Duel fetch target: a tapped most-colours land no longer stands alone (duel-fetchfix, 2026-12-28)

Branch `wip/duel-fetchfix`, off `wip/ctl-int11` (fba917540). Inference-only: NOT built or run. `g++ -fsyntax-only` is
clean on `src/ai/duel/DuelProviders.cpp` and `test/unit/test_duel_landchoice.cpp`.

## The game

`CEN__EE__Cyclone__00` gi7020 (int10 sanity, trace `build/scratch/int10/sanity/trace/CEN__EE__Cyclone__00_gi7020_duel.json`),
round 6, side B = Unpredictable Cyclone, seq 76 PLAY_LAND. Cyclone had Island x3, Steam Vents, Cascade Bluffs and
Mountain, all untapped, and no black source. Its hand was Toxic Deluge, Scalding Tarn and two Myriad Landscape. Enchanted
Evening had Opalescence animating Exploration (1/1), Sterling Grove (2/2) and Parallax Wave (4/4). The NC-K root menu was
`{land=Scalding Tarn>Xander's Lounge}`, `{land=Myriad Landscape}` and `<pass>`. Cyclone cracked into a tapped Lounge,
EE hit for 7 (Cyclone went from 15 to 14 off the Tarn, then to 7), and Cyclone died the next round. Watery Grave and Blood Crypt were both
still in the library: the decklist has one each and neither was on the battlefield, in the graveyard or in hand.

Card facts (`src/cards/data/cards.json`):

| card | produces | subtypes | entry |
|---|---|---|---|
| Xander's Lounge | U B R | Island Swamp Mountain | `enters_tapped` |
| Watery Grave | U B | Island Swamp | `etb_pay_life_to_untap: 2` |
| Blood Crypt | B R | Swamp Mountain | `etb_pay_life_to_untap: 2` |
| Steam Vents | U R | Island Mountain | `etb_pay_life_to_untap: 2` |
| Scalding Tarn | finds Island or Mountain | | {T}, 1 life, sacrifice |
| Toxic Deluge | {2}{B} sorcery, pay X life, all creatures -X/-X | | duel-cast (CycloneDuel::CastsModelledInertCard) |

A Tarn crack into an untapped Watery Grave or Blood Crypt (1 + 2 life) leaves 7 mana with B, so Deluge with X = 4 kills
all three EE creatures.

## Mechanism (same code in int10 and int11)

1. In a duel the Tarn is a battlefield-model fetch (`LegacyImmediateOutsideMill` returns false under
   `MTG_DUEL_FETCH_HOLD_ALL`). Its on-play target list is the unnarrowed `LandSearchPicksMemo` list. Cyclone's
   `LandSearchFetchPickWidth` and `FetchLandSearchPickWidth` cut nothing here, and `CycloneDuel::FetchSearchCandidates`
   (the Deluge black-target admission) is NOT on this path, because it is read only for a non-battlefield-model fetch.
2. `NarrowOnPlayFetch` (`src/ai/DecisionProviders.cpp` ~27677) with `t_fetch_mode == 3` (the "ruled" manifest
   default) calls `DuelBase::DuelFetchTargets` (`src/ai/duel/DuelBase.h` ~134). COLOUR NEED is off by default, so this
   calls `duelprov::RuledFetchPrune` (`src/ai/duel/DuelProviders.cpp` ~447; int10 ~420).
3. `RuledFetchPrune` runs as follows. `missing = {B}` (Deluge). `most` = Xander's Lounge (3 colours, the most). It is
   our turn, so (a) passes. (b) passes: Lounge, Watery Grave and Blood Crypt cover B and no basic target does. EE's
   profile has `pressures_life = false` (fewer than 12 life-pressure cards), so (c) applies:
   `if (!pressured) { keep(most); return; }`. That cuts the list to the one TAPPED land. Rule (c) rests on the premise
   "paid: the line that cracks now uses it". A tapped triome breaks that premise, and nothing in the rule checks entry
   tapped-ness.

int10 vs int11: the (a)/(b)/(c) logic is byte-identical. The only difference is the basics rule, which is
`KeepBestBasic` one-target in int10 and `BestBasicFirst` order-only in int11. **b870662de does NOT fix this case.** It
changed only the basics rule (live only vs a nonbasic punisher, which EE is not) and deleted the land-drop prune.

## Fix (provider-side, in `RuledFetchPrune`)

This adds an **untapped axis** to WP21's one-target outcomes, on our turn only:

- `FetchedCanEnterUntapped(state, ctrl, d)`: a shock can enter untapped while paying its life leaves us alive.
  Otherwise the land can enter untapped if it has no plain `enters_tapped`. Conditional lands count as capable, and
  Blood Sun and Amulet of Vigor are not read. Both errors only WIDEN, because this axis only ever adds targets.
- `FetchTargetCovers(u, t, life_matters)` says u is at least as good as t on every open axis:
  - untapped-capable;
  - colours: a superset;
  - land types: a superset, which matters for later fetches and type readers;
  - life to enter untapped, but only while `pressured`. WP21's own premise is "We only need to worry about life if ...
    [we] are against a deck that threatens our life total".

  Basic-ness is not an axis. Vs a punisher the basics rule already fronts and keeps its basic.
- `keep_with_rivals(i)` applies when the kept land CANNOT enter untapped. It keeps that land first, then every
  untapped-capable target that no other target covers. Ties keep the earlier target. The order is the list's order.
  When the kept land CAN enter untapped it dominates on these axes, so the outcome is exactly the old one.
- It is used at (c) and at (b)'s "no basic target, take the most-colours land" fallback.
- It is not used at (a), the end-of-opponent's-turn crack. There every target enters tapped (a shock is not paid) and
  untaps with ours, so the most-colours land dominates.

On the trace state the menu becomes `Xander's Lounge, Steam Vents, Watery Grave, Blood Crypt`. Island and Mountain are
dropped because Steam Vents covers both. The search decides. The paid-vs-tapped answer of a fetched shock is still
searched (`MTG_DUEL_FETCHED_SHOCK`), and `DuelLandTimingFold` still drops a paid shock whose mana the line does not use.
So the 2 life is spent only on a line that casts with it, which is the USER's "the damage should be taken exactly when
we need to take it to play our spells".

Why not a full dominance fold that replaces WP21? WP21 (a)-(c) is a USER-ruled prune ("Fetch-land should be possible to
prune in most cases"). A full fold that also counts life and basic-ness as axes would fan all six targets here and
widen every unpressured crack in every duel deck. This fix restores only the axis whose omission made the prune
unsound. It is a strict superset of the old output: it never removes a target the old code kept. See the open question
below.

## Test

`test/unit/test_duel_landchoice.cpp`, "UNTAPPED AXIS: a tapped most-colours fetch target keeps the untapped-capable
targets it does not dominate". The board is Island, Steam Vents and Mountain; the hand is Toxic Deluge; the targets are
Island, Mountain, Steam Vents, Watery Grave, Blood Crypt and Xander's Lounge.

| case | expected |
|---|---|
| (c) unpressured, our turn | `{Lounge, Steam Vents, Watery Grave, Blood Crypt}` (Watery Grave findable) |
| (a) end-step crack | `{Lounge}` (unchanged) |
| pressured | the full fan (unchanged) |
| no Lounge in the list | `{Watery Grave}` (unchanged: the kept land untaps) |
| life 2, shocks cannot be paid | `{Lounge, Island, Mountain}` |
| basics rule on | Lounge, Watery Grave and Blood Crypt all present |

The existing WP21 tests (`test_duel_fetch.cpp`, `test_duel_fetch_defer.cpp`, the landchoice cases) use only
Forest, Plains, Temple Garden and Sunpetal Grove targets. All of them can enter untapped, so their outcomes are
unchanged by construction.

## Scope: which decks move

Duel sides only (`duelhook::t_land_life`, ruled fetch mode). The change applies only when the ruled prune's kept land
cannot enter untapped.

- **Small set:**
  - Enchanted Evening: fetch targets are Forest, Plains and Temple Garden, all untapped-capable. **Not affected.**
  - Stompy Surprise, Merfolk, Midrange Burn: no fetchlands. **Not affected.**
  - **Unpredictable Cyclone is the only small-set deck affected** (Xander's Lounge).
- **Other decks with a fetch and a tapped fetchable land:** Arcane (Zagoth / Ketria Triome), Artifact Destruction
  (Ketria), Braid of Fire (Raugrin), Confusion (Jetmir's Garden), Crucible (Indatha), Five Colour (Jetmir's Garden,
  Zagoth), Grandeur (Indatha, Zagoth), Isochron (Raugrin), Reduce Cost Instants (Raffine's Tower, Spara's HQ), Reduce
  Cost Sorceries (Indatha), Sea Creatures (Hedge Maze). Each widens on an unpressured own-turn crack whose most-colours
  pick is the tapped land.
- Goldfish is byte-identical: `RuledFetchPrune` is reached only through `DuelBase`.

## What the build must confirm

1. A unit build: the new test case plus `test_duel_fetch*`, `test_duel_landchoice` and `test_boars_fetch_rank`.
2. A single-game repro of `CEN__EE__Cyclone__00` gi7020 on the fixed binary. The seq-76 root menu must offer
   `Scalding Tarn>Watery Grave` / `>Blood Crypt`, and the expectation is Tarn to an untapped black shock plus Deluge
   X = 4. NC-K may still prefer another line on its worlds, so read the score lines, not only the pick.
3. A play change on duel sides: a held-out duel A/B on the decks that move (Cyclone first, vs the small set). It is a
   completeness restoration, not a lever, so there is no flag and no default to choose.
4. Cost: the crack's root fan grows from 1 to up to 4 targets on these states. Check the NC-K per-decision time on the
   Cyclone duel rows.

## Open question for the USER

Should WP21 (c) become a full dominance fold, with life and basic-ness as axes even when unpressured? The default
taken here is no: only the untapped axis is restored. The USER's WP21 ruling keeps (c) as a one-target prune, and this
fix leaves it one target whenever the kept land can enter untapped.
