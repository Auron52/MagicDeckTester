# Open USER questions: Shades and Green Stompy (handoff, 2026-12-22)

Both analyses are paused. Everything is landed on `phase-1-2-deck-analyzer` (Green Stompy through 00da9077d). The
USER asked for these questions to be parked here rather than answered now, so they do not hold up new work.
**Every item below runs on the stated default until the USER answers.** Answering a question only closes it.
Implementing an answer is separate work. Each item has the context needed to answer it cold. Numbering is stable, so
answer by number.

Ledgers: `docs/design/analysis-Shades.md`, `docs/design/analysis-Green Stompy.md`.

## Shades

**1. Which search setup should Shades use?** (This merges the earlier "sparse ladder adoption" and "value-leaf
candidate" questions.) Today Shades runs the standard ("bare") rollout ladder at 20 ms: play the game forward to a
turn limit, raise the limit, and repeat until the budget runs out. The **sparse ladder** first runs one cheap
look-ahead. If that proves a win inside the window it commits; otherwise everything it spent is refunded and the
normal ladder runs untouched. For details see `docs/design/sparse-heuristic-ladder.md`. Measured in one pooled
batch of 8,000 paired games on held-out seeds (E.8 7705000.. x8 + fresh 32005000.. x8), net turns vs today:

| option | net turns | earlier / later | CPU (units) vs today |
|---|---|---|---|
| (a) today, bare ladder 20 ms | 0 | -- | 1.000x |
| (b) sparse 20 ms | -4 | 7 / 3 | **0.973x** |
| (c) sparse 22 ms | -22 | 26 / 5 | 1.024x |
| (d) sparse 24 ms | -29 | 36 / 8 | 1.071x |
| (e) emulated ladder (needs the staged value model) | -22 | 56 / 33 | 1.060x |
| (f) staged value leaf (phase E) | -0.0031 t/game | -- | 1.465x |

(c) dominates (e). (f) is far too expensive. Of the 8 distinct slower games, 6 recover at d8 b0. The other two,
s32005000 gi88 and s7705000 gi122, do not, but today's setup at d8 b0 is equally slow on both, so neither is a
ladder loss. Owed regardless (agent work, not a question): root-cause why d8 b0 is worse than d5 b20 on those two
games (likely the no-win tie-break, `docs/design/shades-t1-nowin-tiebreak.md`).
**Default: (a), unchanged. Recommendation: (b): better and cheaper. Take (c) to buy about 5x the gain for +2.4% CPU.**

**2. Charge playout cost against the budget (`SOLVE_CHARGE_W`) at play settings?** The USER had noted that it seems
odd that playouts are not charged at all. Measured over 600 paired games (ledger, Stage 5f part 11):

| arm | net turns | slower / faster | CPU |
|---|---|---|---|
| W=16 | +3 | 3 / 0 | -4.4% |
| W=4 | +9 (significant, t +2.73) | 10 / 1 | -16.6% |

This is a trade: charging saves CPU and plays slightly worse. **Default and recommendation: off.**

**3. The agent's readings of the USER's cleanup discard order where the spec was silent.** These are built and live
(`MTG_SHADES_DISCARD_KEEP`, default ON). Confirm or correct each one:
- a. MANA = our lands on board + our rocks' output on board, plus in hand: lands and Baubles (1 each), rocks (their
  output), Dark Rituals (net +2 each).
- b. The mana floor applies early too (the early target can only raise it).
- c. The "unfilled mana slot" the Arena backs up = lands + Baubles kept below the land quota.
- d. The tutor tier holds one tutor.
- e. A 2nd Ghast ranks after Gauntlet and a 2nd Nirkana, so a mixed hand curves out.
- f. The overflow tier sits between the extra space and the shed-first group.
- g. An extra Liliana is overflow (legend rule).
- h. Early in the game with every slot filled, the Arena counts as extra space.

**Default: as built.**

## Green Stompy

**4. Six provisional deferrals.** Each has a bracket note in `cards.json`. **Default: deferred as described.**
- a. Silvos {G} / Thrun {1}{G} regenerate is not modelled. Regeneration replaces only destruction, and nothing in
  this deck or from the goldfish opponent destroys our creatures (Indrik hits artifacts and enchantments only).
- b. Trample is inert on Silvos, Primalcrux, Rancor and Overwhelming Stampede: the opponent never blocks.
- c. Rancor's return to hand is hooked for destroy and orphan routes only. Sacrifice is not hooked, but the deck has
  no sacrifice effect.
- d. The order of Garruk's +1 bottom cards is not searched. It matters only if the library is drawn through, which
  cannot happen within 8 turns.
- e. Garruk's emblem may fail to find only in human play. The search always finds when it uses the emblem, but the
  whole ability is a "may", so declining is still searched.
- f. Mosswort Bridge's play ability is offered in our main phase only. Instant-speed use gains nothing here: lands do
  not untap in between, and the creature can attack on the same turn either way. Face-down visibility is not
  modelled, which matters only for hidden information.

**5. Cast Overwhelming Stampede after the creatures and Rancor (cast-order rank 24)?** X is the greatest power when it
resolves, and only creatures already on the battlefield get the pump, so later is never worse. This is order only;
which cards are cast is still searched. **Default: yes.**

**6. Store Garruk's emblem as a bool?** The deck runs one Garruk and -7 uses all his loyalty, so a second emblem is
impossible and the bool is exact. **Default: yes.**

**7. When do Knights, White Knights, Critter Lifegain and Melira Pod read live P/T?** Featurizer 3 (5510bebdc, from
the USER's Primalcrux ruling) reads live combat power, so a CDA creature (Adeline, Daxos, Voice's token) no longer
reads 0. These decks' value leaves are fitted on featurizer 1. Switching now, without a refit, would feed each model
inputs it was not trained on. **Default: each switches when its value leaf is next regenerated.**

**8. Should Lightning Greaves' Indrik-target cost include the Indrik's OWN lost attack this turn?** Indrik's ETB
resolves before we can equip (equip is sorcery speed). If it destroys Greaves, Indrik cannot have haste this turn,
which loses its 4 damage when it was cast before combat. Today `GsHasteLoss` (`src/ai/DecisionProviders.cpp`) counts
only next turn's castable hand creatures. Indrik itself is NOT counted, because counting it means reading the phase.
This is order only; every target is still searched. **Default: not counted. Recommendation: include it.**

**9. Two values inside the USER's Indrik order** (`GreenStompyProvider::CastTriggerTargetOrder`, order only).
**Default: keep both.**
- a. `kGsNonCreatureImpact = 3`. When losing a land aura's mana would drop next turn's best castable card, the cost is
  (MV lost) x impact. A creature's impact is its live power; a non-creature (Garruk, Stampede, Rancor) counts 3.
- b. Ties at equal cost: an aura on a tapped host first (its mana is spent this turn anyway), then Greaves, then an
  aura on an untapped host.

**10. Two provider orders** (order only; every option is still searched). **Default: both as built.**
- a. Mosswort Bridge's play activation goes after the other activations (`ActivationOrderRankForAction` 1). It needs
  10 total power, so last gives the best chance.
- b. Garruk emblem candidates are ordered by projected power: Gigantosaurus, then Primalcrux at its live size, then
  the rest.

**11. The viewer classifies `hideaway_play_min_total_power` as INERT.** It is a threshold the game checks, not a
player choice, so the viewer offers no prompt. **Default: inert.**

## Not questions (status)

- Green Stompy's mulligan profile (keep table) waits on the USER's references (USER 2026-12-22). It is the next stage
  and the cure for the slow tail (bottoming trials).
- Green Stompy's 5c2 tie-break extension was stopped by the USER. The tie-break stays at its default ON.
