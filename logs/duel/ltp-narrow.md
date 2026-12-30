# ltp-narrow: Cyclone's Long-Term Plans land widening narrowed to two lands, and Seething Song added

Agent: ltp-narrow, 2026-12-30. Branch `wip/ltp-narrow` off `origin/wip/ctl-int13` 6509ff0033. Inference only: no build,
no unit-test run, no games. Both changed TUs (`src/ai/DecisionProviders.cpp`, `test/unit/test_cyclone_phase5.cpp`)
pass `g++ -fsyntax-only` with the ctl-int11 compile flags (my worktree's `src`).

USER ruling 2026-12-30 (verbatim): *"MTG_CYCLONE_LTP_LAND I would prune further. We don't need to try every land and
should limit this to 1 or 2 lands. Seething Song also might be an option that would go off as fast?"*

## What changed

`CycloneLtpTargets`' land clause (`MTG_CYCLONE_LTP_LAND`, s8fix-cycee item 1, 9f9acdd5c) still fires in the same state:
a Cyclone held, none on the battlefield, and lands + playable hand lands by next turn + a held Song's net 2 < 5. Inside
it:

| flag | default | what |
|---|---|---|
| `MTG_CYCLONE_LTP_LAND` | ON (unchanged) | the widening itself; `=0` = the USER's LTP rule with no land and no Song |
| `MTG_CYCLONE_LTP_LAND_NARROW` | **ON** (the USER's ruling) | at most two land names (`CycloneLtpLandPicks`); `=0` = every non-fetch land, as 9f9acdd5c |
| `MTG_CYCLONE_LTP_LAND_SONG` | **ON** (a widening; see the question below) | Seething Song admitted too, under the conditions below; `=0` = no Song |

Both new flags are `EnvOn(..., true)` and have per-job heurarm slots (`CYCLONE_LTP_LAND_NARROW`, `CYCLONE_LTP_LAND_SONG`,
appended at the tail of the enum and `kNames`), so one pooled batch can run the A/B. `NARROW=0 SONG=0` is the 9f9acdd5c
admitted set exactly. Both are read only inside `MTG_CYCLONE_LTP_LAND`'s state. Each is a provider restriction or order on
the tutor names. The search still branches over every admitted name, the USER rule's names (Emrakul, a missing Cyclone,
Street Wraith, the duel Deluge) are untouched, and rank 0 is unchanged.

## Which lands (at most two)

Inputs counted at our next turn: `projected` = lands on the battlefield + the hand lands the open drops can play (the
reach test's own count without the Song); `red` = red sources the same way. A hand fetch that can find a Mountain counts
as red. Cascade Bluffs (a filter) counts two beside a land that makes blue or red to feed it, and none alone. Fetch lands
are never names (as before).

**Pick 1** is the best land by this rank:
1. it casts the Cyclone on its draw turn: it enters untapped, `projected + 1 >= 5`, and `red + its red >= 2`;
2. while short on red (`red < 2`), it adds red;
3. the USER's fetch rank `CycloneFetchTier` (the blue-red untapped land first, enters-tapped last; red first when short);
4. a filter after a plain land of its tier (Bluffs needs a feeder; the USER's Tarn rank names Steam Vents);
5. the name, so a shuffle cannot change the pick (`land` is in library order).

**Pick 2** exists only when pick 1 is a shock land (it pays 2 life to enter untapped). It is the best-ranked land that
does the same job (casts the Cyclone if pick 1 does; adds red if pick 1 does, while short) and enters untapped for free.
The 2 life is the one trade-off between two lands that both do the job that can change a duel: Burn's reach, Stompy's
clock. A second land of another colour cannot change the cast turn, since pick 1 already supplies what is missing. An
enters-tapped land is never better, because Steam Vents can itself enter tapped.

What it admits on this deck's lands:
- 4 lands, one red: Steam Vents + Cascade Bluffs (Mountain when Bluffs is gone); before, all 8 names.
- 4 Islands, no red: Cascade Bluffs alone (the only single land that makes {R}{R}). With Bluffs gone, Steam Vents +
  Mountain: neither casts it, both add the red.
- 4 lands, two red: Steam Vents + Island.
- No Steam Vents left, short: Blood Crypt + Mountain. A free land on top (e.g. Mountain): that land alone.

## Seething Song: as fast, and sometimes faster

Long-Term Plans puts the card **third from the top** (cards.json `tutor_library_position 3`; "search your library for
a card, then shuffle and put that card third from the top"). A fetched land and a fetched Song are therefore drawn on
the same draw, and the same Brainstorm (draw 3), Brainsurge (draw 4) or Ponder (reorder 3, then draw) reaches either
one. What differs is the draw turn:
- **a land:** one land drop, +1 mana. The Cyclone ({3}{R}{R}) needs FIVE lands with TWO red.
- **Seething Song** ({2}{R}: add {R}{R}{R}{R}{R}): no land drop, and its five red pay the whole Cyclone. It needs only
  THREE lands with ONE red. On 4 lands one land is left over (Curator's {U}).

So the Song casts the Cyclone on its draw turn whenever the fetched land would. It also does so on 3 lands, and with
one red source, where the land cannot. The land's edge is that it lasts: mana on every later turn for Curator {U}, a
second Cyclone's {2} cycling, Remand. The Song also loses more to a counter, since the Song is spent if the Cyclone is
countered and a land is not. The search weighs both.

**Admitted when:** no Song in hand, `red >= 1` (for the Song's {R}) and `projected >= 3`. **Order:** first when no
land would cast the Cyclone on its draw turn (3 lands, or a red short), because the Song is then strictly faster.
Otherwise it goes after the land(s), because on a tie the land lasts.

**A held Song changes this:** the reach test already counts a held Song as +2. With one held, the state fires only when
lands + playable hand lands <= 2. No Song can be cast below three lands, so a second Song never helps there and is
never admitted. With no red source the Song cannot be cast either, so it is not admitted (4 Islands: Bluffs alone).

The older `MTG_CYCLONE_LTP_SONG` (OFF, the 2026-10-27 "pull it off the top" amendment) is unchanged; names are deduped.

## Expected game changes

These apply only in that state: a held Cyclone short of five mana by next turn. Both kinds of game change are possible.
- LTP offers at most 2 land variants (before, up to 8: Island, Mountain, Steam Vents, Watery Grave, Cascade Bluffs,
  Myriad Landscape, Xander's Lounge, Blood Crypt), so the search is cheaper there and play can move.
- Seething Song is a new variant. When fewer than 4 lands are projected it is ordered before the lands, so a search may
  now fetch Song where it fetched a land or Emrakul before. That is the point.
- Goldfish Cyclone moves too: the provider is shared, and the state test is not duel-only. Its GT moves only in games
  that reach this state.

## Unit test

`test/unit/test_cyclone_phase5.cpp` (already registered):
- the s8fix-cycee case is updated: 4 Islands now admits Emrakul, Steam Vents, Mountain; `NARROW=0` still gives the old
  list with Island.
- the new case "Cyclone ltp-narrow: at most two lands, and Seething Song when it casts the Cyclone as fast" covers:
  - eight land names in the library: only Steam Vents + Bluffs (all eight with `NARROW=0`);
  - Song after the lands on 4 lands, and Song first on 3 lands;
  - no Song with no red (Bluffs alone), and no second Song when one is held;
  - the not-short rank (Vents + Island) and the Crypt + Mountain case;
  - a free land that is admitted alone;
  - both levers off giving the 9f9acdd5c set;
  - the state not met (5 lands, or a Cyclone out) staying the rule's set unchanged.

## Repro

These are the set8 cases from `logs/duel/s8fix-cycee.md` item 1:
- S8__Cyclone__EE__02 (A seed 10310023, gi 9722), r5, EE's end step. The LTP `[duel-resp] resolution choice` should list
  Emrakul, then at most two land names, plus Seething Song if a red source is out and no Song is held.
- S8__EE__Cyclone__02 (B = Cyclone, seed 10310023, gi 9722), r5 main 1: the root list's LTP tutor variants, the same way.

The R13 set's Cyclone games reach the same clause wherever a Cyclone is held on 3-4 lands.

## For the USER

- **Song default.** `MTG_CYCLONE_LTP_LAND_SONG` ships ON. It is a widening (nothing removed), and the analysis above
  says it is never slower than the land on the cast turn. It is your rule's target list, though, and `MTG_CYCLONE_LTP_SONG`
  (the earlier "maybe") was kept OFF after measurement. `=0` or the heurarm slot turns it off; an A/B is one pooled batch.
- **The two-land choice.** The pair is "the best land for the cast + its free twin when that land is a shock land".
  The alternative is "+ a second colour", e.g. Steam Vents + Mountain + Island when not short. I chose the life
  trade-off because colour cannot change the cast turn once pick 1 supplies the missing red.
