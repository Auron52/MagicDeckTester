# Analysis ledger — Flicker

Per-deck ledger for the `analyze-deck` run on `decks/Flicker/Flicker.cod` (Bant ETB/blink value:
Soulherder, Panharmonicon, Teleportation Circle, Thassa, Venser, Reflector Mage, Acidic Slime,
Aether Channeler, Thragtusk, Walls). Started 2026-12-18.

## Working state

- Worktree `.claude/worktrees/flicker`, branch `flicker-analysis` (LOCAL), based on `28951079b`.
- The decklist was dropped by the USER untracked into the primary checkout (`decks/Flicker/`); a copy
  lives in the worktree. Not yet committed anywhere.
- CPU cap (USER 2026-12-18): **8 threads** for normal work, **12** for landing.

## Stage 1 — coverage (2026-12-18)

Missing (8): Venser, the Sojourner; Aether Channeler; Reflector Mage; Panharmonicon; Teleportation
Circle; Thassa, Deep-Dwelling; Soulherder; Hinterland Harbor. Every other main-deck card is `full`.

Sideboard: no wish, `reachable: false` — not scanned (correct).

Fetch-hold review (required): Windswept Heath, Misty Rainforest — both `hold_modelled: true`.
Open: does a battlefield hold help this deck (landfall: none in list; shuffle: Wall draws)?

Goldfish notes that shape this deck:
- CORRECTED 2026-12-18: the opponent is dealt a real list from the 50-deck pool and plays a land
  each turn (`play_opponent_lands`, USER 2026-11-17), so Acidic Slime's mandatory ETB has opponent
  land targets. The Acidic Slime oracle bracket in cards.json ("the goldfish opponent controls no
  artifact, enchantment or land") predates that model and is STALE — refresh it in Stage 2.
  Venser +2 / Panharmonicon / end-step blinks on Slime strip opponent lands (free-turn lock is
  MTG_FREE_TURNS-gated).
- Opponent creatures spawn in 8/10 game slots (never block/attack): Reflector Mage's bounce is a
  legal but goldfish-inert target.

## Stage 2 — per-card implementation

| card | tier | status | viewer bucket | notes |
|---|---|---|---|---|
| Hinterland Harbor | 1 | implemented (int#1) | none | checkland Forest/Island (checkland_subtypes) |
| Reflector Mage | 2 | implemented (int#1) | A (target, once per instance) | etb_bounce_opp_creature -> ResolveEtbBounceOppCreature; provisional: identity-fold pick, cast-lock rider |
| Panharmonicon | 3 | implemented (int#1) | none (doubled choices A, per instance) | enter_trigger_doubler_types -> EnterTriggerCount; instance loop in FireOwnEtbTriggers + FireCreatureEnterWatchers; Slime/Reflector pick-all-first |
| Teleportation Circle | 3 | drafted | A (flicker, needs optional:true decline) | shared end-step blink resolver + searched pin |
| Soulherder | 3 | drafted | A (flicker) | + exile watcher |
| Thassa, Deep-Dwelling | 3 | drafted | A (flicker) | provisional: {3}{U} tap ability inert |
| Venser, the Sojourner | 3 | drafted | A (target) | delayed end-step return; -1 no-op provisional; emblem |
| Aether Channeler | 3 | drafted | A (attack_mode etb + target) | per-instance searched modal ETB incl. non-cast entries |
| Acidic Slime (existing) | - | revisited (int#1) | A (target, once per instance) | multi-instance pick (EtbDestroyTargetPicks), own-indestructible tier, oracle bracket refreshed (opponent lands exist) |

Drafts: `logs/flicker/draft-*.md` (gitignored scratch).
Pre-existing bug found: `ApplyBlink` returns a blinked TOKEN as a non-token (must cease to exist) —
play change for blink decks that blink tokens.

## Provisional deferrals (need USER sign-off)

Integrator #1 (Hinterland Harbor, Reflector Mage, Panharmonicon, Acidic Slime multi-instance), 2026-12-18:

1. **Reflector Mage target pick = identity fold** (`DecisionProvider::EtbBounceOppCreatureOrder`, largest power
   first, distinct creatures per instance first). Every opponent creature is outcome-identical for us (spawns
   never attack/block; nothing in the deck reads opponent creatures). Human play picks from the full set.
2. **Reflector Mage cast-lock rider not modelled** (`[PARTIAL]`): the goldfish opponent never casts a spell.
3. **Acidic Slime own-victim ranking is not searched** (pre-existing; now NARROWER): it only decides anything when
   no opponent permanent and no own indestructible permanent (Thassa) is legal. The tiers above it (opponent
   permanent > own indestructible no-op > own victim; distinct opponent targets per instance; at most ONE own
   permanent lost across instances) are dominance folds, sound for a deck with no own-permanent death payoff.
4. **Panharmonicon not yet doubling** (none reachable in the Flicker 60; `GoldFishRunner` prints a
   `[panharmonicon] WARNING` when a deck pairs one with a doubler): the inline watchers in `FireEtbWatchers`
   (Dragon Tempest, Scourge, Lathliss, Puresteel, soulbond, Risen Reef look-top, gy-enter team counters,
   Breaching Dragonstorm self-bounce), own-ETBs resolved outside the wrapper (etb_dig, Tourach kicked discard,
   kicked land-to-Island), and imprint triggers (Lens/Scepter/Anvil: instance 0 only).
5. **Panharmonicon: an entrant that leaves between its own instances drops the later ones** (real triggers
   resolve without their source). Unreachable in the Flicker 60.
6. **Panharmonicon: a cast-pinned ETB choice (a modal mode / tutor name pin) is read by every instance alike.**
   No such pin in my slice; Aether Channeler (integrator #4) must read `g_etb_instance` for a per-instance pin.

### Integrator #1 validation (2026-12-18)

- Build: `MTG_BUILD_JOBS=8 ./build.sh` rc=0. `audit_card_costs.py` rc=0 (844/844 match).
- `test/scenarios.sh`: 798/798 pass. Seven Flicker fixtures (`test/scenarios/flicker_panharmonicon_*`). Three
  first-draft fixtures were wrong; the engine was right in each case:
  - `slime_one_opp_land` / `slime_two_opp_lands`: the Slime did destroy the Plains (the log shows the opponent's
    battlefield empty after main 1). The opponent's end-of-turn land drop from its dealt list then put a new
    Plains down before the count was taken. Fixed by staging `opponent_library_size`.
  - `wall_draws_two`: the draws were worthless (an uncastable filler), so the search correctly saw casting
    Wall of Blossoms as a no-op and did not cast it. The fixture was redesigned so the draws matter: a library of
    Bolts with the opponent at 9 makes the turn-3 kill need both doubled draws. A `_control` without
    Panharmonicon reaches 6 damage and does not win.
- Flicker 40 games (seed 9001, d3 b20, 8 threads): avg 8.10. The logs show the doubled triggers working.
  Wall of Blossoms draws 2 (3 with two Panharmonicons). Thragtusk gains 10. One Slime under one Panharmonicon
  destroyed 2 opponent lands; under two it destroyed both opponent lands, and the third instance did nothing
  with no own loss. Reflector Mage under two Panharmonicons returned both opponent creature tokens.
  `MTG_FD_ORACLE=1` reported 0 `[fd-diverge]`.
- Byte-identity, base (`mtg.base`, the pre-slice src) vs new, 100 games each (seed 5101, d3 b20, 8 threads,
  deck profile, `--ignore-play-profile` where the profile pins a depth): Prevent Damage, Sea Creatures and
  Angels match on every per-game win turn (`MTG_DUMP_WINS`) and on the full game-log JSON. Prevent Damage never
  wished for Slime or Shriekmaw in those games, so the single-instance `ResolveEtbDestroyMandatory` path was
  also checked with PD-deck scenarios (Shriekmaw vs two opponent creatures; Slime vs own-only and vs opponent
  lands; Slime with an own indestructible permanent). All matched base byte for byte. PD's provider overrides
  the pick, so the new own-indestructible tier only moves decks on the BASE provider. Checked on the Flicker
  deck: Slime targets Nylea and no Forest is lost.

## Approved deferrals

(none)

## Stage 4/5 verdicts

(pending)
