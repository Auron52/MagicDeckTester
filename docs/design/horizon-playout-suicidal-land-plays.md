# Horizon playout: suicidal land / fetch plays at low life (deferred)

Status: DEFERRED (found 2026-12-25 during the Grozoth analysis, integrator G4; repro pinned by G5). Not fixed: the fix
touches the playout every deck runs beyond the search window, so it moves every deck's play and ground truth and needs
its own held-out A/B across the suite.

## The defect

Beyond the search window (remaining depth <= 0) a rollout plays its turns with the permitted greedy policy (the horizon
leaf, `GreedyPermit::HorizonLeaf`; see CLAUDE.md "NO GREEDY PICK INSIDE THE SEARCH WINDOW", which allows greedy only
there). On a board where our life is 1, that policy can pick a main-1 line that kills us. The line pays life we cannot
afford to lose, through one of:

- cracking a fetch land on the battlefield or in hand (Windswept Heath: "{T}, Pay 1 life, Sacrifice"). At life 1 this
  is a legal payment (CR 119.4: a player can pay life equal to or less than their life total), and it leaves us at 0;
- the shock-land "pay 2 life or enters tapped" choice (Breeding Pool, Temple Garden). Paying 2 at life 1 is illegal,
  so this should be refused, not lethal. The fix should confirm the engine refuses it;
- a land played after the first one into Fastbond (1 damage per extra land). The greedy drop already refuses that one:
  `SimulateLandPlayOne` calls `LandPlayWouldKill` (`src/core/SpellEffects.h`). That guard covers land-play damage only,
  not fetch or shock life.

The rollout then ends in own death (`kOwnDeath`, published as `INT64_MAX - 1`) where the idle main 1 (play nothing, crack
nothing) survives and publishes a real life-based grade. Losing is the worst outcome, so the idle line dominates the
suicidal one. The playout is choosing a strictly dominated line.

Which of the three mechanisms fires in the repro below is NOT yet confirmed. The fetch crack is the leading suspect: an
untapped Windswept Heath is on the battlefield, and the hand holds a second one. Start by tracing the reference replay.

## How it was found

The Grozoth deck's state-aware horizon vouch (`MTG_GROZOTH_POSTCOMBAT_INERT`, commit `fa2c43b4f`, heurarm slot
`GROZOTH_POSTCOMBAT_INERT`) idles the horizon main 1 when the provider proves no main-1 action can add the turn's damage.
Its diagnostic `MTG_HORIZON_INERT_VERIFY=1` replays each folded horizon turn twice from the same state: once with the
vouch withdrawn (the reference, i.e. the normal horizon playout) and once as folded, both unbudgeted. It then compares
the rollout's return and published grade. Over Grozoth d5 seeds 2002-2009 and d3 seeds 3001-3008 it checked 72,099
folds. 18 differed, and in every one the reference died where the fold survived.

## Repro (exact, single game, ~10 s single-thread)

From the repo root, on a binary built from `grozoth-analysis` at or after `fa2c43b4f` (the verify diagnostic and the
Grozoth deck exist only there until that branch lands):

```
MTG_RSS_CAP_GB=4 MTG_HORIZON_INERT_VERIFY=1 build/Release/mtg decks/Grozoth/Grozoth.cod \
    --seed 3004 --game-index 3 --games 1 --depth 3 --budget-ms 10 --ignore-play-profile --threads 1
```

stderr prints `[horizon-inert-verify] checked=1815 MISMATCHES=18` and the first ten cases. Every case is the same
turn-8 horizon state, varying only in permanent order and the opponent's life (16 or 17):

```
[horizon-inert-verify] MISMATCH T8 full=(9,9223372036854775806) folded=(9,15000000) life=1 opp=16 lib=45 own_death_live=1 lands_played=0
[horizon-inert-verify]   hand=Nullstone Gargoyle|Gemstone Mine|Breeding Pool|Windswept Heath| board=Sol Ring|Amulet of Vigor|Fastbond|Azusa, Lost but Seeking|Selesnya Sanctuary|Simic Growth Chamber|Temple Garden|Breeding Pool|Windswept Heath|Amulet of Vigor|
```

`full` is the reference (normal horizon playout): it returns 9 (no win within 8 turns) with grade `INT64_MAX - 1` (own
death). `folded` returns the same 9 with a life grade. No permanent is tapped (the print marks tapped ones `(t)`), our
life is 1, no land has been played this turn, Azusa gives two extra drops and Fastbond is out.

The other 15 games of that sample show no mismatch: d5 seeds 2003-2009 and d3 seeds 3001-3003 were checked one game at
a time, and d5 seed 2002 and d3 seeds 3005-3008 only inside the pooled run. Only Grozoth has the verify diagnostic. Any
deck that pairs fetches or shocks with self-inflicted life loss (Fastbond, pain lands, Price of Progress-style
sweepers) is exposed to the same playout choice, but the defect is invisible unless something compares the horizon
line with the idle one.

## Why it matters

- It is a **quality** defect in the leaf, and every deck's search reads the leaf. A rollout that dies at the horizon
  grades that line as the worst possible outcome. The search can then steer away from a line that is fine, or rank two
  lines by which one's playout happens to commit suicide.
- It is not a rules defect in the moves themselves: paying 1 life at 1 is legal. What is wrong is that the greedy
  policy picks the move at all.
- Grozoth's vouch hides the symptom on that deck. Its folded line is the dominant idle one, so Grozoth's A/B for the vouch
  already counts this as a play change (see `docs/design/analysis-Grozoth.md`, G4 and G5).

## Suggested fix (for whoever takes it)

1. Trace the reference replay of the repro state (the vouch withdrawn: `heurarm` `GROZOTH_POSTCOMBAT_INERT` = 0). Name
   the action that takes life from 1 to 0 and the function that chose it.
2. Make the horizon playout refuse a life payment or self-damage that kills us while own death is live. This is a sound
   dominance: a loss is the worst outcome, the same argument as `LandPlayWouldKill`'s Fastbond guard. It should cover
   fetch cracks (`land_search_activation_life_cost`), shock untap payments (`etb_pay_life_to_untap`), MDFC-back life
   (`mdfc_back_pay_life`), and any other life cost the greedy policy pays. The refusal belongs where the greedy policy
   chooses, not in the rules layer: the rules must keep allowing a human or the search to pay life to 0.
3. Check that the same choice inside the search window is already priced honestly (the search scores own death as a
   loss, so it should never prefer the line). If it is, leave the search alone: no new prune inside the window.
4. Measure: byte identity is not expected. Run a held-out paired A/B on the decks whose playout pays life: fetch decks,
   shock decks, Fastbond / pain-land decks. Root-cause every slower game at `--depth 8 --budget-ms 0`, then accept the
   ground truth through the normal flow. Re-run the repro: with the fix, `MTG_HORIZON_INERT_VERIFY` on Grozoth should
   report 0 mismatches.
