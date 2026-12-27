# Duel fetch hold: "play the fetch, keep it uncracked" (duel-fetchhold, 2026-12-27)

Branch `wip/duel-fetchhold`, based on `origin/wip/duel-landchoice` (23f1094d0).

## The defect

MBurn vs Cyclone census game 1, round 2 (`docs/design/duel-winprob.md` section 6 on `wip/duel-winprob`): Cyclone at 13
life against Burn holds Scalding Tarn. Every Tarn line cracked it at once (1 life for a basic, 3 for a shock), the
cracked life got Cyclone killed a turn sooner in 3 of 8 sampled worlds, so the search passed with NO land drop. The
missing option was "play the Tarn and keep it uncracked": no life now, the crack kept for when the mana is needed.

## Root cause

Not the duel timing model: on a duel side (`duelhook::t_land_life`, default on) `FetchResolvesOnPlay` already returns
false for every activated fetch, the land drop offers the HELD fetch beside its crack-on-play variants
(`FetchCrackOnPlayOffered`), `DuelLandTimingFold` keeps a crack only where the fetched land is needed, and a held fetch
cracks later through the crack-first roots (`EnumeratePlansCrackFirst`), the end-of-opponent's-turn crack
(`EndOfTurnFetchCracks`) and the in-response windows (`opresp::FetchResponseMenu`). Wooded Foothills / Windswept Heath
are held this way in every duel game already.

Scalding Tarn never reached it. `LegacyImmediateOutsideMill` (`src/ai/DecisionProviders.cpp`) is a goldfish shim:
Tarn and Polluted Delta were immediate fetches before Mill needed battlefield timing, and every deck but Mill keeps the
old play surface (likewise a `fetch_hold_human_only` land, Misty Rainforest, in autonomous play). It is consulted FIRST
in `FetchResolvesOnPlay` (-> true: resolve on play), `FetchCrackOnPlayOffered` (-> false), `OnPlayFetchCandidates` and
`NarrowOnPlayFetch`, so on a duel side too the Tarn took the immediate route: the land drop's candidate generator
(`TurnSolver.cpp`, the `FetchResolvesOnPlay` branch) emits one variant per crack target and no hold. "Play the Tarn,
keep it uncracked" was unfindable at every budget. Cyclone's four Tarns are the only such fetch in the small set
(Five Colour, Creature Giving, Sea Creatures, Worldfire also play Tarn / Delta / Misty).
