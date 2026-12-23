# Duel Claude-play sweep (stage 3) — results and triage

Driver: **Claude-play sweep** (5 Opus agents, one per pilot deck, 4 cells each from
`build/scratch/duel/stage3_current/codex_play_matrix.json`), 2026-12-23 13:55–15:00 UTC.
Binary: `build/scratch/duel/claude_play/bin/mtg.3ab` = `wip/duel-call-watcher` **3ab32ec33** (Windows CI green,
local build green). Protocol: persistent `--interactive` sessions via `build/scratch/duel/claude_play/duel_session.py`,
`--depth 0` (viewer human-play settings; the opponent plays its shipped duel settings). Brief:
`build/scratch/duel/claude_play/BRIEF.md`. Full per-game reports with pick CSVs (gitignored, on the host drive):
`logs/duel/claude-play-sweep/{EE,Stompy,Merfolk,Cyclone,MBurn}.md`.

## Results (pilot's view)

| Pilot | vs EE | vs Stompy | vs Merfolk | vs Cyclone | vs MBurn |
|---|---|---|---|---|---|
| EE | — | L r3 | L r5 | W r6 | W r7 |
| Stompy | W T5 | — | W T4 | L r4 | W T4 |
| Merfolk | HANG (EE T5) | L | — | W T4 | W T4 |
| Cyclone | L r8 | L r5 | L r7 | — | L r7 |
| MBurn | W T5 | W T9 | W T5 | W T5 | — |

11 W / 8 L / 1 abandoned (engine hang). No crash. No illegal action ever RESOLVED wrongly; illegal or missing
OPTIONS are listed below. "Do nothing more" was present at every main-phase decision.

## Flags, deduplicated and grouped into work packages

### WP-S1 — engine correctness (HIGH)

1. **Hang** (Merfolk vs EE, Merfolk report G1-F1). Passing at the pilot's T5 post-main never returns (18.5 min,
   reproduced in a fresh session, 16 min). One thread at 100% in `TurnSolver` / `SimulateToEnd` / attack hold-back
   checks, 20 ms budget ignored. Board: EE's Opalescence + Parallax Wave (the Wave can exile itself and return with
   fresh counters). Repro: Merfolk cell picks
   `0,1,2,0,-1,-1,1,-1,-1,0,0,-1,-1,0,-1,-1,0,1,0,-1,-1,-1` + the matrix cell argv.
2. **Phantasmal Image copying an OPPONENT creature takes the wrong definition** (Merfolk G2-F1, cost the game).
   Copy of the opponent's Craterhoof: no ETB, no haste, name stays `"Craterhoof Behemoth (opp)"`. Suspected:
   the copy looks up the projected `"<name> (opp)"` card, which exists only for a few WP9 duel twins
   (`CardDatabase.cpp` ~245-271 / ~1076), so the lookup in `EffectHandler.cpp` ~105 misses. Likely affects every
   Image copy of an opponent creature. Same family as the open "Image copy faces" gap (Ghalta, Terastodon,
   Opalescence-animated EE enchantments).
3. **Terastodon only destroys its controller's own noncreature permanents** (MBurn F1). cards.json carries
   `etb_destroy_own_noncreature_max`; real Terastodon: "destroy up to three target noncreature permanents" (any
   controller; each controller gets a 3/3 Elephant). In a duel the opponent's planeswalker/lands must be targetable.

### WP-S2 — human-play decisions in duel response windows (MEDIUM)

4. **Spells cast from a duel window resolve with the AI's choices**: Brainstorm's put-back is never asked (Cyclone
   F1; main-phase Brainstorm does ask). Tutors prompt THREE times and the first menu is narrowed to the provider's
   ranked subset (Worldly Tutor 5 of 12 targets, Stompy F1; Long-Term Plans 2 cards, Cyclone F7) — the
   `CastOwnInstant` → `RankedTutorCandidates` path, the `OwnerPick` memo keyed by menu size, then
   `EffectHandler::Resolve`. Annihilator sacrifice is never asked (`AnnihilatorHook`, no human branch; Stompy F2).
5. **Instant-speed cycling never offered in duel windows** (Cyclone F2): Curator {U}, Street Wraith, Cyclone {2},
   Xander's Lounge {3}. The goldfish main-phase cycling shortcut is not sound in a duel.
6. **End-step window offers Fireblast only at creatures**, never at the opponent's face (MBurn F4).
7. **Force of Vigor main-phase menu offers creatures and lands as targets** with no Enchanted Evening in play
   (EE F1). Resolution correctly drops the illegal target; the menu is wrong.

### WP-S3 — state, log and display fidelity for the viewer (LOW-MEDIUM; matters for stage-4 USER play)

8. **Stale decision state**: the dump carries the opponent board twice (`opponent` and `duel.opp`), one of them
   stale (life, dead creatures, P/T, Wave counters); `me.life` stale on the opponent's turn (19 shown, 16 real);
   blocks offered with a token the pilot's board does not show (Merfolk G2-F1/G4-F1, Cyclone F4, Stompy F3, EE F4).
9. **`duel_result.opponent_log` drops events** of any opponent half with an end-step response window (MBurn F3,
   Merfolk G4-F3); opponent combat not in the duel log (MBurn F6); Hexcatcher's counter of EE missing (EE F4);
   Emrakul second cast / annihilator unlogged (Stompy F5).
10. **Simulated events leak into the pilot's event stream**: 2-4 "Parallax Wave returned to the battlefield" after a
    "Hold" answer, Wave never left (EE F7).
11. **Labels**: the pilot's own permanents tagged "(opp)" in response options (EE F3, Merfolk G3-F2); "Respond at
    after-cast?" never names the spell (EE F2); Sterling Grove tutor variants never name the card (EE F5); World
    War Hulk free cast logged as "returned to the battlefield" (Stompy F6); spell kills logged as "lethal ability
    damage" (MBurn F11).
12. **Hidden information in plan labels**: Chandra +1 plan entries name the library's top card (MBurn F5).
13. **Phantom option**: `Phantasmal Image -> opponent's creature` offered with no opposing creature (Merfolk G3-F1).
14. **Redundant prompt**: after a draw/land re-solve in main 1, passing gives one more identical pre-main decision
    (Cyclone F3).

### WP-S4 — opponent play quality (root-cause each, per the prune rule's "the other side" caution)

15. EE opponent cracked a fetchland at 1 life and died (MBurn F2). A life payment that kills the payer should never
    be chosen when any other line exists.
16. Burn sacrificed Fiery Islet + both Mountains for a non-lethal Fireblast (8 damage), left with 0 lands (EE F6).
17. Burn at 3 life attacked its only creature into visible lethal (Stompy F4) — check whether the opponent's combat
    search reads the pilot's hidden hand.
18. Burn Searing Blaze with no land drop that turn (Merfolk G4-F2); Cyclone tapped out at 12 life vs Burn (MBurn F9,
    low); Cyclone paid 3 life to tap out for Brainsurge (Merfolk G3-F3, low).

### WP-S5 — sound identity folds (default ON once proven; collapse rule)

19. Fireblast listed once per Mountain pair (MBurn F7); identical elves (Llanowar/Mystic/Fyndhorn) as Natural Order
    sacrifices (Stompy F7); three identical Grim Lavamancer plans and duplicate scry options (MBurn F10); plans whose
    every cast is in `known_drops` duplicating "cast nothing" (Cyclone F5); Toxic Deluge X × cast order × Tarn
    target, 1,280-1,531 plans (Cyclone F6); Sterling Grove variants (~130 of 163 plans, EE F5).

### For the USER (information / decisions)

* **Ghalta's "put all creature cards from hand"** modelling: its cards.json note says to revisit once an
  interactive opponent exists (MBurn F8). How Ghalta's choice should be offered is a card-modelling question for
  the USER.
* The pilot never declares attacks in `--claude-play` (standing attack exemption); attack declarations in the
  viewer's play-vs-deck are a separate check for stage 4.

## Status

Work packages S1-S4 dispatched to agents 2026-12-23 ~15:05 UTC (each in its own worktree off 3ab32ec33, pushing
`wip/duel-sweep-*`); S5 follows. Chain Lightning copy agent continues on `wip/duel-chain-response`; the Image
copy-faces work merges with flag 2.
