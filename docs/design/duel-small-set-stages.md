# 1v1 small set: readiness stages and the plan to stage 3 (USER 2026-12-22)

The small set is **Enchanted Evening (EE), Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn**
(USER 2026-12-22: *"Let's actually replace Burn with Midrange Burn in our set."* ... *"Because Burn is actually not a real deck we are using,
just a one constructed by an agent."*). Burn's finished duel work still lands,
but Burn is no longer a set deck. This doc is shared project state for Claude and Codex.

## USER rulings, verbatim

* *"I would like to have all of them able to play against each other before adding any other decks to that set."*
* *"So essentially all implemented decks will be divided into 1. Implemented, for Goldfish but not 1v1 2. Implemented for
  1v1, but not sufficiently tested 3. Validated for 1v1 by inference and tests and ready for user testing  4. User tested
  and accepted with sensible steps in between. 1 -> 2 is just you going through an implementing everything that is 1v1
  specific 2 -> 3 is additional inference to check for any missing possibilities and playing many test 1v1 games and
  perhaps even a agent play mode. (like the claude play) 3->4 requires the user review a number of games played by the
  program, play a number of games with and against the deck while creating references for future use. Any issues
  reported by the user needs to be fixed to reach stage 4. So what I would like for now is that you work toward stage 3
  for the small set and then set things up for stage 4 so that I can evaluate and play the necessary games."*
* *"Another step we will need for many decks in the process is a heuristic creating one to make performance more
  acceptable and address quality concerns. Ideally you would suggest some up front before I even begin to review and
  test 1v1 deck play (based on performance or quality issues) and then we can add more later after I begin testing."*

## Stage definitions (as applied here)

| Stage | Meaning | Exit test |
|---|---|---|
| 1 | Implemented for goldfish only | - |
| 2 | Every 1v1-specific card behaviour and decision is implemented, against EVERY other deck in the set | No `unsupported:` duel lines, no aborts, every card's cross-side effect modelled (targets, answers, instant-speed windows) |
| 3 | Validated: inference audit for missing options, many test duels of every pairing (both seats), an agent-play sweep (claude-play style), heuristics proposed up front for perf/quality | Audits clean, sweeps' flags resolved, cost per game acceptable, USER-owned levers decided |
| 4 | USER reviewed program games, played with and against each deck (saving references), every USER-reported issue fixed | USER accepts |

Stage 3 also prepares stage 4: integrated tip on `feature/control-mode`, the viewer restarted from the primary
checkout, curated review games per pairing, and play-vs-deck available in the viewer for all 5 decks.

The current viewer is EE-only for the human side: `tools/play/duel.js` names EE as its human deck,
`tools/play/server.js::resolveDuelEe` rejects every other human deck, and `tools/play/index.html::duelCfg` always
sends EE. The engine's `RunClaudeDuel` selects providers from the supplied side-A deck and accepts any of the five.
Before stage-4 handoff, expose all five as human-side choices and each of the other four as opponents, while keeping
the existing EE gauntlet and saved EE references intact. Generalize the reference path/provenance and the existence
check to the selected human deck; verify both seat orders through the viewer's API and an actual replay on the
integrated binary. Restart the viewer from the primary checkout only after those checks and integration.

## Status at 2026-12-22

Of the 10 current small-set pairings, only three have prior duel runs: EE-Merfolk (11.9K jobs), EE-Stompy (10.3K)
and EE-Cyclone (7.2K) across the earlier manifests. The 9.0K EE-Burn jobs used the retired Burn deck, **not**
Midrange Burn. **EE-Midrange Burn, Stompy-Merfolk, Stompy-Cyclone, Stompy-Midrange Burn, Merfolk-Cyclone,
Merfolk-Midrange Burn and Cyclone-Midrange Burn had never run** as of this pre-census status. Thus no current
small-set deck has reached stage 3 across the set.

| Deck | Prior duel evidence at this checkpoint | Unplayed current-set pairings |
|---|---|---|
| EE | Played against Stompy, Merfolk and Cyclone as side A; lock, Wave loop, Force pitch, lock-mana, cast order (USER Q), fetch/life pricing done or measuring. | Midrange Burn; reverse seats against the three previously played opponents. |
| Stompy | Played against EE; Terastodon opposing targets in progress, Apex fight is a no-op (gap), MDFC life fixed (WP-B). | Merfolk, Cyclone, Midrange Burn. |
| Merfolk | Played against EE; Seas/Tide Shaper targets fixed (WP-B), Vial instant puts and Hexcatcher flash in WP-C2, Cosi's Trickster shuffle unmodelled. | Stompy, Cyclone, Midrange Burn. |
| Cyclone | Played against EE; Deluge castable (WP-C1), instant cycling (WP-C2), Remand hold-up NOT built (large item). | Stompy, Merfolk, Midrange Burn. |
| Midrange Burn | **Stage 1** at this pre-census checkpoint: no duel run yet; `MidrangeBurnDuel.cpp` was a 4-line stub. 1v1-specific: Chandra, Torch of Defiance; Chandra's Incinerator; Grim Lavamancer; Price of Progress; Searing Blaze; Magma Jet; Skewer spectacle; Fiery Islet. Burn-family fixes (Blaze target dedup 5c05854bf, B2, B3, WP-L life) apply. | EE, Stompy, Merfolk, Cyclone. |

The retired Burn deck reached stage 2 against EE; those runs do not count as Midrange Burn coverage.

17 duel branches sit unlanded on top of `feature/control-mode` c40293560 (see the parent checkpoint
`docs/design/duel-claude-handoff.md`).

## Plan to stage 3

1. **Integrate** every ready branch onto one tip (`wip/duel-int`), unify the side-B lever key to `duel.b_flags`, build,
   units, smoke, then land via the push queue.
2. **Census all 10 pairings, both seats**, on the integrated tip: N deals each, traced; collect aborts, `unsupported:`
   lines, slow games (`SLOW-GAME`), CPU per pairing. Check the run with
   `python3 scripts/verify_duel_small_set_census.py <manifest.json> <run-dir>`; this gate requires every named job,
   20 ordered pairs, balanced play/draw, parity, no isolated abort, and no `unsupported:` trace or log lines. A passing
   census is one input to stage 3; the inference audit, agent-play sweep, performance review and user-owned levers
   still need their own evidence.
3. **Audit the 7 unplayed current-set pairings** the way review set 1 audited EE's three existing pairs (a fixed-pick trace read per pairing) ->
   work packages for 1v1 gaps (stage 1->2 work for those pairings). Start with the concrete interaction checks in
   `docs/design/duel-small-set-cross-audit.md`, then record which were exercised and what each trace proved.
4. **Heuristics up front** (below): measure, then USER decides each default.
5. **Agent-play sweep** per deck in duels (claude-play protocol, duel mode) -> resolve flags.
6. **Stage-4 setup:** land, restart the viewer from the primary checkout, curated game links per pairing, confirm
   play-vs-deck for all five decks.

## Heuristic proposals (up front; each needs data, and its default is the USER's)

Shape rules: an ORDER or a budget-staged wave is preferred (complete at large budget); a lossy prune defaults OFF until
its A/B and the USER's yes. "Do nothing more" is never removed.

| ID | Where | Why (perf or quality) | Data so far |
|---|---|---|---|
| H1 = P1 | EE land-drop prune (no-land plans dropped at a premise root) | quality (held lands) + perf | -1.2pp [-5.3,+2.9], CPU 0.82x; USER Q |
| H2 = E1 | EE threat-tier removal order (+ answer-kind amendment) | quality | +1.0pp [-1.0,+3.0] EE side only; USER Q |
| H3 = MER4 | Merfolk: Sprawl'd land first for land hate | quality (stronger Merfolk) | EE -5.0pp [-10.8,+0.8]; USER Q |
| H4 | Futile-attack frames vs a visible Wave loop: order "no attack / attack-trigger only" frames first in the attacker's own-turn search (budget wave, not a gate) | perf: WP-A exposed 5-16x CPU in Merfolk/Stompy no-win searches | to measure after WP-A A/B |
| H5 | Cyclone duel cost: profile first (EE-Cyclone averages ~1,500 CPU-s/game, slowest >1.6 h) | perf | profile owed |
| H6 = Stompy P2 | removal never targets its own permanent while an opposing target exists (declared own-use cases excepted) | quality + perf | proposal |
| H7 = Stompy P3 | pay life for an untapped land only when the mana is used this turn | quality (life vs Burn) | overlaps WP-L; proposal |
| H8 | Burn vs creature decks: burn-target threat order (lords, mana dorks, biggest attacker) parallel to E1 | quality, new pairings | proposal |
| H9 | Cyclone: sacrifice an Aura before its host; never spend a Wave's last counter on one's own turn; counter-target worth floor for Remand | quality | Cyclone audit; proposal |
| H10 | NC-K exact-tie to `Plan::value` (`MTG_NCK_VALUE_TIE`) | quality (T1 passes) | cast-order agent measuring |
| H11 | K samples 8/12/16 | quality vs cost | census done; K A/B is a USER go |
| H12 | Terastodon "worth more than an Elephant" prune | perf + quality | after the Terastodon A/B |
