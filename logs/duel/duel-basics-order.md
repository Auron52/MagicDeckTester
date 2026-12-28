# duel-basics-order: the basics rule becomes ORDER-ONLY (2026-12-28)

Branch `wip/duel-basics-order` off `origin/wip/ctl-int11` (bc4a6ba88). Inference only: no build, no games, no unit-test
run. One `g++ -fsyntax-only` on `src/ai/duel/DuelProviders.cpp` (it includes every `<Deck>Duel.h`, so it instantiates
`DuelBase`). The parent builds and runs the tests on the combined branch.

## USER rulings (verbatim)

- 2026-12-26: "Yes, against burn we should be using basics whenever possible. (as long as it doesn't mess up our mana)"
- 2026-12-28: "When I say basics against burn I mean for fetch lands and even then it is not a hard prune as we need to
  fill in our colours. [...] For regular non-basics you play them whenever it is convenient, taking advantage of cases
  where we don't need the mana in particular. (this is also a case where we may fetch nonbasics vs burn) In a deck with
  shock lands we may choose to be a bit cautious, but it would be rare to hold back on casting things to avoid the 2
  damage. Either way the search can make the decision as to whether we should hold back to save the life as the damage
  should be taken exactly when we need to take it to play our spells."

## What changed

`MTG_DUEL_BASICS_VS_PUNISHER` (heurarm `DUEL_BASICS_VS_PUNISHER`) keeps its name and stays DEFAULT ON. It now means
"order basics first for fetches vs a punisher". It no longer restricts anything.

1. **The land-drop prune is gone.** `DuelBase::LandPlayOffered` and `DuelBase::GreedyLandHonoursOffer` overrides are
   deleted, and so is `duelprov::BasicDominatesLandDrop`. In their place is a comment quoting the ruling
   (`src/ai/duel/DuelBase.h:155`). Each deck's own `LandPlayOffered` and greedy drop apply unchanged. A nonbasic
   non-fetch land is offered against a punisher, and the search decides.
2. **Fetch targets are ordered, not restricted.** `KeepBestBasic` is renamed to `BestBasicFirst`
   (`src/ai/duel/DuelProviders.cpp:828`). It uses the same choice (a basic whose coarse `LandNeedScore` equals the best
   target's, preferring the short colour). It now ROTATES that basic to the front and keeps every other target in its
   order. It used to cut the list to that one basic. The rename is deliberate: any other branch still calling
   `KeepBestBasic` will fail to compile instead of silently getting the new meaning.
   - `RuledFetchPrune` (`DuelProviders.cpp:458`, `:494`): the basic is moved to the front first, and then the WP21
     prune (a)-(c) and DUEL-FETCH run as before. When one of them would end with a single target, `keep()` keeps
     `{fronted basic, its pick}` with the basic first. The WP21 single picks only count the shock's life, not Price of
     Progress, so they must not remove the basic the rule ranks first. The rule in turn never removes their pick. The
     old code returned the basic alone, so after this change the target set is the old basic plus whatever WP21 keeps.
   - The COLOUR NEED path in `DuelBase::DuelFetchTargets` (`DuelBase.h:145-149`; `MTG_DUEL_COLOUR_NEED` is default
     OFF): the best basic is chosen on the full list, then NEED runs, then `duelprov::PutFirst` (new,
     `DuelProviders.cpp:858`) moves the basic back to the front, re-adding it if NEED cut it. The old code returned the
     basic alone.
3. **Land-search picks: the width is no longer narrowed to the basic.** `FrontBasicLeads` is deleted, along with its two
   `return 1` sites (`LandSearchFetchPickWidth`'s COLOUR NEED branch and `NeedWidth`). Both forced the width to 1, so
   the basic pick was the only option. That was an in-window restriction to one pick.
   - `NeedReorder` (`DuelBase.h:924`) now returns early when nothing moved (`picks == doc`). The old `&& !basics` only
     existed to route an unmoved list into the deleted `FrontBasicLeads`. With that gone, the early return gives the
     same widths as the reordered path, because `LandSearch.h` applies the same two base widths to the same list.
   - In the COLOUR NEED width branch (`DuelBase.h:~250`), a basic pick fronted by the rule that NEED's restriction
     would cut is kept as well (`keep + 1`, new helper `AllBasicPick`). Without this, truncation would drop the pick the
     rule had just placed first.
   - The order itself (`DuelLandPickOrder` with `basics_first`) is unchanged. It was already an order only.
4. Comments were updated: the header block `DuelProviders.h:47-53` and `:57-78` (both rulings verbatim), the
   `HeuristicArm.h` enum line, `OpponentProfile::punishes_nonbasics`, and `DecisionProvider::DuelFetchTargets`
   ("RESTRICT / ORDER").

`FetchSearchCandidates` still adds back the basics that a goldfish doctrine's width cut (it only widens). The memo
decline in `LandSearchPickOrderKey` stays, because the order reads the whole hand.

## What I checked

- **Other restrictions on fetch targets, independent of the basics rule, left as they are:**
  - WP21 `RuledFetchPrune` (a)-(c), from USER ruling 2026-12-06, "Fetch-land should be possible to prune in most
    cases...":
    - (a) off-turn crack: the most-colours land only.
    - (b) no needed colour that a basic would not give, and the basic pays every pip the best target pays: that basic
      only. This does block a nonbasic, but only when the nonbasic adds no needed colour and no pips. It is the
      USER-agreed WP21 prune refined by LAND NEED.
    - (c) not pressured: the most-colours land only.

    Against a punisher, (a)/(c)/DEFER now also keep the fronted basic. (b) keeps a basic anyway.
  - LAND NEED (`DuelLandNeedOn`, default ON): an order. Its only effect on the prune is to refine which basic (b) keeps,
    and to apply (b) only when that basic's need is best. It is not a separate restriction.
  - COLOUR NEED (`ColourNeedLive`, default OFF): its restriction (`ColourNeedFetch` / `NeedOnPicks` keep) is a separate
    lever awaiting adoption. Against a punisher it can no longer drop the basics-rule basic.
- **Greedy / depth-0:** `GreedyLandRefused` (`LandPlay.cpp:519`) only honours `LandPlayOffered` beyond the horizon. With
  the override gone, the duel side's greedy drop is the deck's again, so there is no beyond-horizon basics preference
  either (the clarification says there is no land-drop rule). The deleted `FrontBasicLeads` `return 1` was the only
  in-window path where the basic was chosen without branching. No greedy pick inside the search window remains in this
  rule.
- **Off-turn crack callers** (`DuelRunner.cpp:5708` `SearchFetchCrack`, `OpponentResponses.cpp:4199` the fetch-response
  menu) iterate or search every candidate, so the extra kept target is searched, not picked.
- **Shock lands (report only, nothing changed):** on duel sides the hand shock's pay-2 / enter-tapped choice is searched.
  `LandShockPayPinned` (`SpellEffects.h:~77157`) enumerates both pins whenever `own_death_live` and `t_land_life` hold.
  A fetched shock offers both answers too (`FetchedShockTapChoiceLive`, `MTG_DUEL_FETCHED_SHOCK` default ON). Then
  `DuelLandTimingFold` (`TurnSolver.cpp:120599`, the USER's 2026-12-05 timing model) keeps PAY only for a line whose
  actions the tapped entry cannot make. That is a fold of identical-action twins, not a greedy pick, and it matches
  "the damage should be taken exactly when we need to take it to play our spells". Known limit, noted in the fold's
  comment: a fetched shock still pays when the crack is needed for a non-mana reason.

## Test changes (`test/unit/test_duel_landchoice.cpp`; not compiled here)

- The test case "a fetch takes the basic..." became "a fetch ORDERS first the basic ...; the nonbasic stays a target":
  - `BestBasicFirst` checks the full resulting list. Example: `{Forest, Plains, Temple Garden}` becomes
    `{Plains, Forest, Temple Garden}`. Every negative case checks that the list is unchanged.
  - `RuledFetchPrune` off-turn with the rule on gives `{Plains, Temple Garden}`, so the nonbasic is offered with the
    basic first. With the rule off it gives `{Temple Garden}`, as before.
  - On our turn, WP21 (b) gives `{Plains}` with the rule on or off. This shows the remaining cut is WP21's, not the
    basics rule's.
  - Unit checks for `PutFirst`.
- The test case "the land drop holds a nonbasic back" is deleted, together with the function it tested.
- The wiring test now checks:
  - `d_burn->LandPlayOffered(Steam Vents)` is TRUE against a punisher with Mountain + Bolt in hand. This is the
    assertion that a nonbasic land drop is offered.
  - `GreedyLandHonoursOffer` equals the goldfish deck's.
  - `d_burn->DuelFetchTargets` off-turn gives `{Plains, Temple Garden}`.
  - `d_calm` and the lever-off arm give `{Temple Garden}`.

## Expected effect

A duel-only play change, only for sides whose opponent list holds a nonbasic punisher (Price of Progress: Midrange Burn
today). Cyclone, EE and others vs Midrange Burn are affected. Goldfish is byte-identical, because `DuelBase` providers are never used in goldfish.
Every changed fetch and land-search path is gated on `duelhook::t_land_life` (`BasicsRuleLive`).

One nuance: the deleted `GreedyLandHonoursOffer` override was gated on the profile alone, not on `t_land_life`. So in a
duel side's mulligan playouts against a punisher, the beyond-horizon greedy drop used to honour the deck's own
`LandPlayOffered` restriction. That matters only for a deck that restricts there (Maze's End's Gateway Plaza). Those
playouts now use the deck's own greedy setting, as they do against every other opponent.
