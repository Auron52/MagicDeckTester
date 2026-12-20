# Green Stompy — analysis ledger

Worktree `.claude/worktrees/greenstompy`, branch `wip/greenstompy-analysis` (from
`origin/phase-1-2-deck-analyzer` d0b20905a). Decklist `decks/Green Stompy/Green Stompy.cod`
(user-added 2026-12-20; the original stays untracked in the primary checkout).

**Box constraint (USER 2026-12-20):** "we can't use the CPU or memory until other tasks are
done" — inference-only work (coverage scan, Scryfall research, drafting cards.json/C++) until
the Shades `_prgw` agent and the Shades landing finish. No builds, no engine runs before then.

## Decklist (60)

4 Arbor Elf, 1 Forgotten Ancient, 4 Gigantosaurus, 2 Indrik Stomphowler, 2 Kalonian Tusker,
4 Kitchen Finks, 2 Leatherback Baloth, 4 Primalcrux, 2 Primordial Hydra, 1 Silvos, Rogue
Elemental, 2 Thrun, the Last Troll, 1 Garruk, Caller of Beasts, 2 Rancor, 1 Exploration,
1 Overwhelming Stampede, 2 Lightning Greaves, 2 Utopia Sprawl, 3 Wild Growth, 19 Forest,
1 Mosswort Bridge. No sideboard.

## Stage 1 — coverage (2026-12-20)

`analyze_deck.py --coverage-only`: 9 full (Arbor Elf, Kitchen Finks, Primordial Hydra, Rancor,
Exploration, Lightning Greaves, Utopia Sprawl, Wild Growth, Forest), **11 missing**:
Forgotten Ancient, Gigantosaurus, Indrik Stomphowler, Kalonian Tusker, Leatherback Baloth,
Primalcrux, Silvos Rogue Elemental, Thrun the Last Troll, Garruk Caller of Beasts,
Overwhelming Stampede, Mosswort Bridge. `fetch_hold_review.required = false`; no sideboard.

Existing bracket notes re-read for this deck:
- Kitchen Finks: the +1/+1 vs -1/-1 annihilation SBA is not modelled. Forgotten Ancient CAN put
  +1/+1 counters on Finks here, but persist only returns Finks if it dies, and the passive
  opponent never kills it, so no -1/-1 counter ever appears. Still inert; re-check in Stage 5.
- Primordial Hydra: trample at 10+ counters inert (no blocks). Forgotten Ancient can move
  counters onto Hydra before its upkeep doubling — upkeep trigger ORDER becomes a real choice.

## Stage 2 — per-card research fan-out (in progress)

Research agents (no builds), drafts in `logs/greenstompy/drafts/`:
1. vanillas — Gigantosaurus, Kalonian Tusker, Leatherback Baloth
2. regenerators — Silvos, Thrun
3. Forgotten Ancient
4. Indrik Stomphowler
5. Primalcrux
6. Garruk, Caller of Beasts
7. Overwhelming Stampede
8. Mosswort Bridge

Integration (serial) follows; the build waits for the box.

### Research results (2026-12-20, drafts in `logs/greenstompy/drafts/*.md`, gitignored)

| card(s) | tier | shape |
|---|---|---|
| Gigantosaurus, Kalonian Tusker, Leatherback Baloth | 1 | `vanilla_creature` |
| Silvos, Thrun | 1 | `vanilla_creature`; Thrun `cant_be_countered`; hexproof is opponent-only in every reader |
| Primalcrux | 2 | `pt_equals_devotion_color: "G"` in DynamicBasePower/Toughness (chroma == devotion here); EvalCard; same-plan attack projection term |
| Overwhelming Stampede | 2 | `resolve_team_pump_greatest_power` (+ trample tag); X once at resolution; projection + EvalCard branches |
| Indrik Stomphowler | 2 | `etb_destroy_artifact_enchantment`: searched `DA<n>` target variants (incl. a same-plan cast artifact/enchantment), shared DestroyRemove/FireTogether path; second main ON for it |
| Rancor (existing) | 2 | NEW `to_graveyard_from_battlefield_return_to_hand` — never modelled before; may move Auras / Modern Auras GT (a play change) |
| Forgotten Ancient | 3 | any-spell cast trigger (+1 counter, always taken: sound); searched upkeep move with sound folds (all-to-one or keep; non-Hydra recipients only when Stampede can resolve this turn; exact Hydra counts while Bridge holds a card; move before Hydra doubling) |
| Garruk, Caller of Beasts | 3 | +1 / −3 (green creature name per variant) / −7 emblem (Karametra-style pin); post-put continuation key so Stampede can follow a −3 |
| Mosswort Bridge | 3 | hideaway 4 (searched exile pick, Scepter linked-card field), activation offered only when playable; free Aura host variants; re-solve after activation |

Cross-card items the integrator must handle:
- `DuplicateCastHasUpside` must see Forgotten Ancient and the Garruk emblem (a 2nd Thrun cast).
- Mosswort Bridge's free play and Garruk's emblem must call `FireOnCastTriggers` where the
  play is a cast; Stampede reads X after cast triggers (Forgotten Ancient's counter counts).
- Greaves host score ranks by printed power: a fresh Primalcrux is never offered Greaves
  (DEFECT; the fix also moves Adeline, Dungrove, Treefolk — play change).
- Garruk −3 putting Indrik needs the same `DA` target variants.
- Pay with a doomed land-aura host first (mana solver, not a search branch).
- Upkeep trigger order comment in the Hydra doubling helper becomes false.

Pre-existing defects found (not Green Stompy's): Acidic Slime / Shriekmaw choose an own-side
target without searching it (`ResolveEtbDestroyMandatory`, a no-greedy violation); Slime's
resolver skips the leave hook.

### PROVISIONAL deferrals (USER sign-off pending)
1. Silvos {G} / Thrun {1}{G} regenerate not modelled (no destruction event exists; Krosan
   Warchief precedent 2026-11-22).
2. Trample inert: Silvos, Primalcrux, Overwhelming Stampede (no blocks).
3. Rancor's return not hooked for sacrifice / library / stack routes (unreachable today).
4. Garruk +1 bottom order not searched (unreachable within 8 turns; Dig Through Time precedent).
5. Garruk emblem fail-to-find offered to the human only (Chord of Calling precedent).
6. Mosswort Bridge activation offered in our main phase only; face-down visibility unmodelled.

### USER rulings (2026-12-20)
- Primalcrux in value-leaf / keep-model features, verbatim: "Yes, Primalcrux should not be read
  as 0 power. It should always be at least a 6/6 and typically bigger because we have other
  permanents out." -> features must read the live (chroma) P/T. TODO after Mosswort integration.
- Indrik target ORDER, verbatim: "For indrik your idea seems reasonable exvept that I would always
  drop Exploration first since we already have 5 mana and the curve tops out at 6 and ideally we
  would also calculate the cost of hitting the greaves. It is quite likely that the land aura
  should go first if we are near winning or have significant excess mana."
  -> order: Exploration always first; a land aura next when near winning or with significant
  excess mana; otherwise Rancor; Greaves ranked by a computed cost (lost haste), not a fixed slot.
  Ordering only -- every target stays searched. TODO after Mosswort integration.

### Open USER questions
- Cast order: Overwhelming Stampede after creatures and Rancor (default: yes, rank 24).

## Checkpoint

- 2026-12-20 ~06:00 UTC: Stage 1 done; Stage 2 research fan-out launched.
- 2026-12-20 ~07:00 UTC: all 8 research drafts in; serial integration starting (edits only, no build).
- 2026-12-20 ~07:05 UTC: integrator A done (edits + unit tests, NOT BUILT -- the box was busy):
  ee0ade84a vanillas/regenerators, 86ecb190a Primalcrux (+ CDA-aware Greaves host score),
  03ca4f377 Overwhelming Stampede + GreenStompyProvider, bb96ac0ff Indrik + Rancor return.
  The deck routes to GreenStompyProvider (it would otherwise have routed to HydrasProvider via
  Primordial Hydra, not StompyProvider as the drafts assumed). Next: integrator B (Forgotten
  Ancient, Garruk, Mosswort Bridge), then the first build + mtg-test.
