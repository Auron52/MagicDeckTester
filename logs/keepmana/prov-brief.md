# Keep Mana -- provider play changes: discard buckets + main-2 Eldrazi deferral (brief)

USER (2026-12-04), verbatim:
- Discard: *"I would implement a simple bucketing anyway, because the search will find lines where it helps. I haven't
  seen your draft yet, but I think it is clear you want Mana, a threat or threat searcher, untapper(s) and at least one
  thing that that keeps mana."*
- Main 2: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when Omnath
  might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still potentially a
  solid way to handle this without any significant increase in the search cost."*
- Earlier (still binding): *"We should optimize for performance to get down the cost of Keep Mana rather than just
  accepting it."* The deck is over the 3x-Hinata suite cost gate; anything that raises cost must be reported per shape.

## Setup
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana-prov`, branch `keepmana-prov` (LOCAL, from
  `keepmana-perf` d37765765, which has the USER's land / Eye prunes in `KeepManaProvider`). Commit there; NEVER push.
  Absolute paths; no `cd` in compound commands; no `timeout`; no `rm -rf`; never `pkill -f`. Build with
  `MTG_BUILD_JOBS=N ./build.sh` inside the worktree (its `build/` goes on the volume; the first build is a full one).
- A sibling agent works on `keepmana-perf` (it will DELETE `MTG_KEEPMANA_EYE_CAST_EXCEPTION` per the USER). Do not
  touch the Eye / land prune code; the parent rebases your branch onto keepmana-perf afterwards.
- Do NOT edit `docs/design/analysis-Keep Mana.md` (parent owns it). Write up in `docs/design/keepmana-provider.md`.
- Read first: `CLAUDE.md` (NO GREEDY: heuristics live only in a DecisionProvider and only restrict/order options;
  "DO NOTHING MORE" IS ALWAYS AN OPTION at every root incl. a post-combat main; COMPLETENESS AT LARGE BUDGET; NO
  UNBUDGETED-ONLY CHANGES; the adoption bar), `.claude/skills/coding-conventions.md` (every `MTG_*` flag via `EnvOn`;
  A/B levers as HeuristicArm entries so one pooled batch can carry the arms as per-job JSON-boolean `"flags"`),
  `.claude/skills/mtg-rules.md` (mana pool emptying between steps/phases, Omnath, Kruphix), the ledger sections
  "Phase A", "Phase C", "5i discard buckets -- DRAFT", "5i discard -- evidence", "Main-1 vs main-2 measurement".
  Read large files with grep + line ranges only (never whole).
- Card data: `src/cards/data/cards.json`. Deck: `decks/Keep Mana/Keep Mana.cod`.

## CPU: USER cap 6 threads for the whole session
You have **core 0** now (`taskset -c 0`, `MTG_BUILD_JOBS=1`). When
`/workspaces/MagicDeckTester2/build/scratch/kmperf2/hz/HZ2_DONE` exists you may also use **core 4** (`taskset -c 0,4`,
2 threads). The sibling agent has the rest. Pool A/B arms into ONE `mtg --batch`. Wait with a `run_in_background`
waiter on a DONE marker (`setsid nohup ... &`; `$!` is setsid's PID, not the child's).

## Change 1 -- discard KEEP buckets (USER-approved; default ON)
Precedents: `docs/design/cyclone-discard-buckets.md`, `enchanted-evening-discard-buckets.md`, `searched-cleanup-discard.md`
and the existing `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` / `CleanupDiscardSearchWidth` overrides of other
providers. Discard policy is KEEP BUCKETS (quotas of what to keep), never a bare shed order. The USER's four:
1. **Mana** -- lands up to the next 2 turns' land drops (2 + 1 per Exploration in play) and ramp spells (Search for
   Tomorrow, Nature's Lore, Exploration) while lands in play < 7. Keep a blue source if Kruphix is in hand and no blue
   source is in play.
2. **A threat or threat searcher** -- at least 1 of {Emrakul, Kozilek, Ulamog, Eye of Ugin (if none in play)};
   Emrakul preferred.
3. **Untapper(s)** -- Awakening, Wilderness Reclamation: keep all (each copy is another full untap).
4. **At least one mana keeper** -- Kruphix, Horizon Stone, Omnath: 1 if none in play, else 0.
Counts are net of the board. Overflow sheds first: dead legend duplicates (2nd Eye / Kruphix / Omnath with one in
play), extra Emrakul (its graveyard trigger shuffles it back), lands beyond quota, ramp beyond quota, extra keepers,
Ulamog, Kozilek, untappers last. The USER: "the search will find lines where it helps" -- so the buckets restrict /
order the candidates and the search still branches over what is admitted (follow the precedents' width mechanism).
Human play unchanged. Lever `MTG_KEEPMANA_DISCARD_BUCKETS` (default ON).

## Change 2 -- defer Eldrazi casts and Eye of Ugin activations to a post-combat main (A/B both variants)
Use the deck-owned restricted second main: `RestrictedSecondMainLive` / `RestrictedSecondMainAdmits` /
`MayOpenRestrictedSecondMain` (`src/ai/DecisionProvider.h` ~3523; Angels' Giada is the first user). You also need main
1 to NOT offer those actions on a turn whose post-combat main will open (find or add the provider-level main-1
restriction; restrict only, never pick).
- Variant A (`always`): every turn on which an Eldrazi cast or an Eye activation is possible.
- Variant B (`omnath`): only when Omnath is on the battlefield and able to attack this turn (the case where spending
  green in main 1 shrinks Omnath's attack).
- Inside the post-combat main, everything that main 1 could have done after the Eldrazi cast must still be possible
  (Kozilek draws 4: a drawn land / Kruphix / ramp must be castable there), and the idle pass must be offered.
- Soundness sketch to check and state in the code comment: in goldfish nothing in this list interacts with combat
  except Omnath's power (green mana in the pool) and attackers; the Eldrazi have no haste; Emrakul's extra turn is on
  cast in either main. So the deferral should lose nothing EXCEPT through the mana that empties between phases. The
  USER's named risk: Simic Growth Chamber makes {G}{U} in one tap; tapped pre-combat to pump Omnath its {U} empties
  (Omnath keeps only green; Kruphix converts to colorless); left for main 2, Omnath misses its +1. Check how the
  existing pre-combat green bank (Phase A/C: with a main 2 coming, only all-{G} lands tap pre-combat) treats it, and
  report what each variant loses.
- Levers: `MTG_KEEPMANA_M2_DEFER` with the variant selected by a second lever or a value; default OFF until the
  USER decides (it is the USER's main-1/main-2 policy). Make both arms per-job selectable in one pooled batch.

## Validate and measure
- Unit (`./build.sh release -- --target mtg-test`, run it; add cases for both hooks), scenarios. Smoke is deferred to
  the combined branch (the parent runs it once).
- ONE pooled batch, held-out seeds (not 2002/3003/95001/96001/91001), standard d3 b10 + d5 b20 and 2HG d5 b20, arms:
  base (branch tip, all new levers off), +discard, +m2 always, +m2 omnath, +discard+m2 (better variant). Report avg win
  turn paired per arm, every slower game explained, units and thread-wall ms/game per shape (the gate metric).
- Every slower game: recover at `--depth 8 --budget-ms 0`; if not, run it under shuffle salts (`shuffle_salt`; the
  sibling found the land prune's movers were post-fetch shuffle luck, `docs/design/keepmana-perf.md` "Shuffle luck").
- Report USER decisions as decisions (stated, not adopted): which m2 variant, if any; anything lossy.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/prov-handoff.md` (commits, what
remains in order, every USER quote above VERBATIM, running jobs + DONE markers, measurements) and stop with a short
report naming it. 400K is the never-exceed limit.

## Report (short)
Commits; the bucket rules as built; the m2 design and its soundness argument; the A/B table (quality + cost per shape);
slower-game attribution; USER decisions.
