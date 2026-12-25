# B2 follow-up: the one slower game (Elves gi=2050, seed 9352051) is clairvoyant (2026-12-25)

Branch `wip/attack-tap-b2-gi2050-20261225`, from the B2 head `e2312a165`. It holds this report only. No code change.

## Verdict

**The base's T4 win is clear clairvoyance.** The non-clairvoyant search (`MTG_NC_SEARCH=1`) with the owning fold
off (the base arm, `MTG_PAY_REFINE_UNTAP_COVER=0`) does not find it. That holds at play settings and at the bar's
`--depth 8 --budget-ms 0`. Under the slower-game bar (USER 2026-10-20: *"the one exception that is allowed for
unrecoverable is clear clairvoyance"*) and the adoption ruling (*"we should also check whether any worse case is a
result of clairvoyant play. We can ignore those"*), this game does not count against B2. As briefed, I stopped here
and did not root-cause the clairvoyant search's non-monotonicity.

## Evidence

All runs use the B2 binary (`build/wt/attack-tap-b2/Release/mtg`, `5e20d2d7b` src), one game, `--threads 1`, and the
lever selecting the arm.

| setting | base (cover=0) | B2 (cover=1) | T2 cast (base / B2) |
|---|---|---|---|
| clairvoyant, play settings (d6 b20) | **4** | 5 | Priest / Clancaller |
| clairvoyant, d8 b0 | **4** | 5 | Priest / Clancaller |
| `MTG_NC_SEARCH=1`, play settings | 5 | 5 | Priest / Priest |
| `MTG_NC_SEARCH=1`, d8 b0 | 5 | 5 | Priest / Priest |

**Under NC the two arms play byte-for-byte the same game:**
- T2: Priest of Titania.
- T3: Clancaller + Visionary.
- T4: Visionary + Warcaller.
- T5: Crossroads, win.

**The clairvoyant base's T4 line depends on the library order:**
- T3: Visionary + Visionary. The second Visionary's cast trigger draws Joraga Warcaller.
- T4: the T4 draw is then Concordant Crossroads. It casts Clancaller, Warcaller and Crossroads, and wins.

Choosing Visionary + Visionary over Clancaller + Visionary on T3 pays off only because the search sees that the trigger
draws Warcaller and that Crossroads comes next. The NC search, without that knowledge, picks Clancaller + Visionary in
both arms, at both settings.

**The search's non-monotonicity in the board is also confined to clairvoyant search.** The B2 report shows the
clairvoyant T2-root search rating the winning line worse from the mana-dominating board (Forest up instead of {G}
floating). Under NC the T2 decision is the same in both arms (Priest), so B2's board change does not move the NC
search at all in this game.

## What remains

- No fix. The engine defect the B2 report suspected (a T2-root clairvoyant search that is not monotone in a board
  that dominates on mana) is real but not root-caused. It only changes a line that the search found by seeing the
  library. If someone pursues it later, the B2 report's localisation is the starting point: the T3 cover acceptances
  are {G}{G} casts that keep a Forest untapped while `g_line_unpaid_cost = {G}{G}{G}{G}`. The scenarios are
  `build/scratch/attack-tap-b2/g2050_t{2,3,3b,4}.json`.
- With this, all of B2's slower games are accounted for:
  - 1 clairvoyant game, this one;
  - 6 NC slower games, all of which recover at d8 b0 (B2 report).

## Repro

The runner script `build/scratch/gi2050/run1.sh <tag> <cover> [args]` puts its output in `build/scratch/gi2050/`. Game
logs are in `ncbase/`, `ncb2/`, `ncd8base/`, `ncd8b2/` and `d8base/`, and `summ.py` prints the per-turn casts.

```
MTG_NC_SEARCH=1 MTG_PAY_REFINE_UNTAP_COVER=<0|1> build/Release/mtg decks/Elves/Elves.cod \
  --profile decks/Elves/Elves.profile.json --games 1 --seed 9352051 --game-index 2050 --threads 1 \
  [--depth 8 --budget-ms 0 --ignore-play-profile]
```
