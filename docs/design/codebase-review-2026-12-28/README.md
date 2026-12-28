# Codebase review, 2026-12-28

The USER asked for review recommendations on the latest codebase, to be acted on later, once other in-flight work has landed.
**Nothing here has been acted on.** Seven read-only reviewers covered snapshot `4df8cc9d7` of `phase-1-2-deck-analyzer`;
their full reports, with file and line evidence, sit beside this file. Findings come from reading the code and existing logs.
**Checked** marks those the parent session confirmed in the code. No finding has been reproduced by a run unless its report says so.

| Area | Report | Items |
|---|---|---|
| Search | [search.md](search.md) | 8 |
| Rules engine | [rules.md](rules.md) | 8 |
| Mana payment | [mana.md](mana.md) | 11 |
| Deck providers and flags | [providers.md](providers.md) | 12 |
| Speed and memory | [performance.md](performance.md) | 11 |
| Build, tests, scripts, process | [tooling.md](tooling.md) | 12 |
| Play viewer | [viewer.md](viewer.md) | 12 |

A second, wider pass over the whole tree is in [second-pass/](second-pass/README.md).

## 1. Do first: small fixes that change no play and guard work or results

| # | What | Why it matters | Effort | Source |
|---|---|---|---|---|
| 1 | Keep-table regeneration must compare with, and replace, the shipped `.gz` table | **Checked.** 84 committed tables exist only as `.gz`. The script saves the old table only when it is unzipped, so the new one is judged against the static rules, and the engine still loads the old one. Do not regenerate an existing table before this is fixed. First tables are not affected. | S | tooling 1 |
| 2 | `mullgen.sh`: take a malformed table out of play; do not report a tier that never ran as passed | "VALIDATION PASSED" can follow a run that played nothing | S | tooling 2 |
| 3 | Viewer: fix the game's deck and seed when it starts | **Checked.** They are read from the top bar at every request, so changing the Seed box before Save breaks the save | S | viewer 1 |
| 4 | Viewer: match replies to requests; keep unfinished games | Undo or New game during a step can mix board and picks; a reload loses the game | S-M | viewer 2, 3 |
| 5 | Worktree cleanup must refuse when generation journals or value-leaf rows are present | They are gitignored, so removal deletes them silently | S | tooling 3 |
| 6 | Tiers and `land` must prove the binary matches the source; a missing ground-truth key must fail | A tier can pass on an old build, and a damaged ground-truth file can read as all new | S-M | tooling 5, 6, 10 |
| 7 | One heavy-job lock | `build/heavy.lock` and `build/.heavy.lock` are both used and do not exclude each other | S | tooling 7 |
| 8 | Remove or wire up three per-job flags that do nothing | **Checked.** `MTG_P17_LEAFLESS_READ`, `MTG_P17_INWIN_ANYLEAF`, `MTG_FREE_EQUIP_MANDATORY`: an A/B on them compares a build with itself | S | providers 6 |
| 9 | Run the provider routing check in a tier; let a deck name its provider | One in-colour card can move 85 of 86 decks to another deck's logic. All route correctly today | S-M | providers 1, 2 |
| 10 | Card loader: report unknown parameters and negative static toughness | A misspelled parameter is silently ignored. None exists today | S | rules 5, 7 |

## 2. Bugs whose fix changes play (each needs an A/B and accepted ground truth)

| # | What | Decks named | Effort | Source |
|---|---|---|---|---|
| 1 | Tokens that die stay in graveyards and are used as cards. **Checked:** the code comments admit it | Zombies, Melira Pod; ground truth on other token decks | M | rules 1, 2 |
| 2 | Payability walks leave simulated permanents unnumbered, so payable lines are refused at any budget | Any deck casting two mana permanents in one line | S-M | mana 1 |
| 3 | The filter walk pays a creature's ability as a creature spell, admitting lines the apply drops | Goblins | S | mana 2 |
| 4 | Useless taps and wasted mana remain in the main prepay and after floating mana | Decks with multi-mana sources | S-M | mana 3, 4, 6 |
| 5 | A stored win turn passes from one game to the next with the same seed | Beasts, Maze's End, Merfolk Turns, Treefolk, Walls | S | search 1 |
| 6 | The tighter overrun ceiling never reached the emulated ladder | Eight decks, including Hinata | S + A/B | search 4, 6 |
| 7 | Condemnation escalation re-scores three candidates at any finite budget (against "more budget finds more") | Five Colour, Anti-Lifegain | S | search 5 |
| 8 | Memo keys omit the names Garth One-Eye has used; add a check of every field against every key | Five Colour | S-M | search 2, rules 4 |
| 9 | Cast-order ties fall back to hand order in about 60 of 87 providers (against the "no ties" ruling) | Many | M | providers 3 |

Items 2-4 share functions and are best done together, as are 5 and 6. Items 1, 5 and 8 overlap `shrines-analysis`: land that first.

## 3. Speed

1. **Smoke time.** Full smoke went from 89 to 157 min between 12-12 and 12-27; 20 rows cost 47% of it (tooling, first section).
2. **12 threads do about 2.5x the work of one.** Find the cause first: the docs give two conflicting ones (performance 10).
3. **Payment scratch boards copy both libraries**, which they mostly never read (performance 1).
4. **Cache sizes.** Two replaced pools still reserve about 73% of the cache budget (performance 2, 6). The USER asked for a test
   across decks; the result goes in section 6.
5. **Batches scheduled by CPU time**, known slow games first (performance 5).
6. **`mtg-regression-test` lacks the compile limit** `mtg-test` has: 329 s at 4 jobs against 602-685 s at 12 (tooling 4).

The search reviewer advises against pursuing discarded budget passes in general: Donate's waste figure was corrected to about
5.7%, and the early abort already tested made play worse. Shrines is different (half of the traced units in its most expensive
games), and is handled on its own branch.

## 4. Structure (larger, in this order)

1. New deck providers in their own `.cpp` files (`DecisionProviders.cpp` is 90,187 lines; providers 8).
2. Define each per-job lever once, without rebuilding 24 of 30 engine files (providers 7); then retire settled levers in batches
   (3,247 `MTG_*` names; providers 5, search 8).
3. Payment step 2: one payment step, then one cast order, shared by both walks and the apply (mana 5).
4. Share the turn-boundary and attack-trigger code between the real game and the rollout (rules 3).
5. Split `TurnSolver.cpp` along four seams, coldest first (692 s to compile, 17 s of it parsing; search 7).
6. Shorten `CLAUDE.md` (about 104,000 characters) and remove stale instructions (tooling 12).

## 5. Decisions for the USER

1. **Order of work.** Recommended: section 1, then section 2 items 1-4, then speed.
2. **Payment step 2** as the next payment project? Recommended: yes, after section 2 items 2-4.
3. **Smoke row sizes.** Halving the row floor (set by Hinata's 100 games) would save roughly 30 min per full smoke, but moves
   smoke ground truth and loses some sensitivity. Recommended: decide after the thread-scaling question.
4. **Vampires: drafted cast order**, OFF since 2026-10-18 (`docs/design/vampires-cast-order-2026-10-18.md`). Full order:
   1. Land drop
   2. Vampire Socialite
   3. Falkenrath Gorger
   4. Stromkirk Captain
   5. Legion Lieutenant
   6. Captivating Vampire
   7. Falkenrath Pit Fighter
   8. Vampire of the Dire Moon
   9. Asylum Visitor
   10. Bloodghast
   11. Stromkirk Condemned
   12. Drana, Liberator of Malakir
   13. Mavren Fein, Dusk Apostle
   14. Bloodline Keeper
   15. Markov Baron (last creature, so the others can convoke it)
   16. Aether Vial
5. **Vampires: drafted discard buckets**, OFF, same document, section 3.
6. **Colossus Hammer: drafted discard buckets**, OFF since 2026-10-17
   (`docs/design/colossus-hammer-discard-policy-proposal.md`). Measured neutral. Its open questions: a land cap of 4 or 3, and
   whether Forge Anew ranks above Magnetic Theft when an Equipment is in the graveyard.

Of the other drafts the reviewers listed: Accomplished Alchemist's order was adopted on 2026-11-19 and Donate's buckets were
superseded, so their old switches are candidates for deletion. The Cyclone proposals and the payment cast-order proposals (a)-(e)
are traced in `open-proposals-traced.md`: four Cyclone questions are open for the USER; (a)-(e) still need measuring first.

## 6. Cache test across decks

**Result: bigger caches do not make the engine faster on this box. Keep today's sizes.**

The 79 slowest smoke games over 47 decks, 12 threads, each game played once per setting:

| Setting | CPU | Against today | Peak memory |
|---|---|---|---|
| Today (plan pool 619 MB, mana overflow 310 MB) | 29,694 s | | 2.9 GB |
| Plan pool 1,800 MB | 28,909 s | -2.6% | not compared |
| Plan pool 1,800 MB and mana overflow 922 MB | 29,360 s | -1.1% | 3.3 GB |

- Every game played identically in all three (same digests and work units).
- The differences are timing noise. Single decks moved from -20% to +17% with the bigger plan pool and to +32% with both,
  and the third setting, which contains the second, was slower than it. Each setting ran once, so an effect of 2-3% cannot
  be ruled out.
- The plan pool almost never fills: 100 stores refused at today's size, against tens of millions of plans stored.
- The mana overflow does fill (2.5 of 6.9 million stores refused). Tripling it removed every refusal and raised its hits
  from 584,000 to 897,000 of 6.5 million lookups, but the CPU did not fall: a hit saves about as much as the larger
  table costs.
