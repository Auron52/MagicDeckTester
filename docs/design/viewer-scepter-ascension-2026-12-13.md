# Viewer: Scepter imprint display + always-taken Scepter / Ascension / suspend optionals; Creatureless Burn generation (2026-12-13)

Checkpoint for in-flight work (primary checkout, branch `phase-1-2-deck-analyzer`).

## User requests (verbatim)

- "Isochron Scepter should have the imprinted card attached to it like an Aura. Also, the decision whether to
  cast the spell should be disabled for the time being. The only case I can imagine wanting to do that is if the
  board changed in between the activation and the cast. None is relevant to goldfishing."
- "Pyromancer ascension should also skip the counter question. It is default yes."
- "Another thing we may want to add to the list is skipping the question of whether to cast rift bolt or other
  cards from suspend. That is a yes in essentially every situation I can think of, particularly in goldfish."
- "Yes, i finished a set of 10 references for Creatureless Burn. Please test the engine vs those and, if
  everything passes continue to run the mulligan profile and value-leaf overnight."
- "(for Creatureless Burn, Modern Auras should wait for references to be created)"
- "I don't need the viewer anymore." (after the 2026-12-13 ~10:00 UTC OOM restart)

## Changes (all human-play only; autonomous play already always took all three)

- `src/main.cpp` `JsonBattlefield`: new `imprinted_card` field on a Scepter row (from `ScepterImprintedCard`).
  Removed the `scepter_cast_copy`, `ascension_counter` and `suspend_cast` operation words (no longer emitted).
- `src/core/EffectHandler.cpp` `ResolveScepterCastCopy`: prompt removed; the copy is always cast when legal.
- `src/core/SpellEffects.h`: Pyromancer Ascension's counter prompt removed (always taken); the suspend
  "may cast" prompt removed -- human play takes the provider default `TakeFreeCast` (Generic: cast unless its
  on-cast self-damage would kill us), as autonomous play always did.
- `tools/play/index.html`: Scepter imprint drawn under the Scepter (EXILED style, Scepter tooltip); dead
  `scepter_cast_copy` / `ascension_counter` / `suspend_cast` panel branches removed.
- `tools/play/DECISIONS.md`: Creatureless Burn row and the Rift Bolt sentence updated.
- `test/viewer_protocol_check.py`: `always_taken_free_cast()` -- a recorded TAKE of any of the three prompts is a
  losslessly skippable dead frame in the deletion alignment (a recorded DECLINE stays loud). All 41 recorded
  "(suspend)" frames across 6 decks were takes (chosen 0).
- `test/unit/test_creatureless_burn.cpp`: case "Scepter's copy cast and Ascension's quest counter are always
  taken, never prompted" (compiled only by the full `mtg-test`, i.e. overnight / Windows CI).

## References

Creatureless Burn: s1-s5, s7-s10 (9 games; no s6) committed + pushed (`af095e9a7`, `3050c4c94`, next commit);
s10 also under `references/suboptimal/Creatureless_Burn/`.

## State

- 2026-12-13 ~10:00 UTC: container OOM-restarted (my `suite_gate.py --cost` -- a pooled tier -- beside a 4-job
  build). Viewer NOT restarted (user no longer needs it).
- Rebuild relaunched alone, log `build/scratch/asc_build.log`.

## Next steps

1. After the build: `viewer_protocol_check.py --strict --only Creatureless_Burn` (+ the suspend decks
   1_Drop_Burn, Creature_Burn, Midrange_Burn, Modern_RW_Burn, Worldfire), `viewer_decision_types_check.js`,
   `ref_bench.py --deck creaturelessburn` (+ `--suboptimal`), scoped smoke `--deck=creaturelessburn`
   (byte-identical expected).
2. Commit locally. Land LATER (after the generators finish): landing needs a full smoke, a big run that must not
   share the box with a generation.
3. If the reference tests pass: `MTG_BUILD_JOBS=4 flock build/.heavy.lock ./build.sh pgo`, then
   `mullgen.sh run "decks/Creatureless Burn" fast`, then `valueleaf.sh run "decks/Creatureless Burn"`
   (strictly serial, `MTG_BUILD_JOBS=4` exported), with a PID waiter and a 2-hourly session cron.
4. Modern Auras generation waits for the user's references.
