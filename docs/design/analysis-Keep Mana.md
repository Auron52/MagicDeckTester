# Analysis ledger — Keep Mana

Deck: `decks/Keep Mana/Keep Mana.cod` (mono-G / Simic-splash mana-retention ramp), 60 cards:
4 Horizon Stone, 4 Emrakul the Aeons Torn, 4 Awakening, 2 Ulamog the Ceaseless Hunger, 1 Kozilek
Butcher of Truth, 4 Wilderness Reclamation, 4 Omnath Locus of Mana, 4 Kruphix God of Horizons,
1 Exploration, 4 Search for Tomorrow, 3 Nature's Lore; lands 9 Forest, 3 Breeding Pool,
4 Misty Rainforest, 4 Myriad Landscape, 2 Simic Growth Chamber, 2 Eye of Ugin, 1 Boseiju Who Endures.
No sideboard.

The USER asked for the analysis on 2026-12-03 ("Please analyze Keep Mana, though we should keep the
CPU usage low for now (say no more than 6 threads) to allow for work in the other container").

Branch/worktree: `keepmana-analysis` @ `.claude/worktrees/keepmana` (cut from origin
`phase-1-2-deck-analyzer` 2b29d8339). The deck folder was COPIED from the primary checkout (untracked
there; original left in place).

**The plan of the deck.** Mana retention turns every untap into banked mana:
- Kruphix / Horizon Stone: unspent mana becomes colorless instead of emptying (at every step/phase
  boundary). Omnath: unspent GREEN mana does not empty at all, and Omnath gets +1/+1 per unspent
  green mana.
- Wilderness Reclamation untaps all our lands at the beginning of OUR end step; Awakening untaps all
  creatures and lands at the beginning of EACH upkeep (the opponent's included). With a retention
  source in play, every such untap is another full tap of the mana base into the pool.
- Payoffs: Emrakul {15} (extra turn), Ulamog {10}, Kozilek {10} (draw 4 on cast); Eye of Ugin makes
  each colorless Eldrazi {2} cheaper and tutors one for {7},{T}. Omnath itself becomes a huge attacker
  off banked green.
- Ramp: Search for Tomorrow (suspend), Nature's Lore, Exploration, Myriad Landscape, Simic Growth
  Chamber, Misty Rainforest.

## Standing decisions (pass to every subagent)
- **CPU: at most 6 threads for ANY run or build** (USER 2026-12-03, the other container is working).
  `MTG_BUILD_JOBS=6 ./build.sh`; `--threads 6` (or less) on every batch.
- Goldfish: the opponent never casts spells, attacks or blocks; opponent-facing clauses are inert.
  Goldfish-inert deferrals are PROVISIONAL until the user signs off.
- Extra turns count as part of the same round (USER ruling 2026-10-26, Unpredictable Cyclone).
- No greedy / heuristic substitute inside the search window (user hard rule). A choice is SEARCHED,
  provider-narrowed (restrict/order only), or collapsed by a stated SOUND dominance fold.
- Cards are generic (cards.json is deck-agnostic); fix shared cards faithfully for every deck.
- Cast order / mulligan / discard buckets are USER-OWNED: author and present, never adopt unilaterally.
- Agents: no `cd` in compound commands, no `rm -rf`, no `timeout`; build with `./build.sh` only;
  subagents do NOT push the shared branch; hand off at ~250K context.

## Stage 1 — coverage (2026-12-03)
Missing (6): Horizon Stone, Awakening, Eye of Ugin, Wilderness Reclamation, Omnath Locus of Mana,
Kozilek Butcher of Truth. Present, full coverage: Emrakul, Ulamog (both from the Cyclone analysis),
Forest, Myriad Landscape, Search for Tomorrow, Nature's Lore, Breeding Pool, Misty Rainforest (fetch
hold modelled; `fetch_hold_review` required), Simic Growth Chamber, Kruphix (`kruphix_banks_mana`,
Gods), Exploration, Boseiju (plain G land; channel targets an opponent's permanent — inert, to verify).

## Stage 2 — cards (in progress)
Research agents (read-only) mapping: (A) the mana-retention turn hooks in both worlds (end step,
opponent upkeep, cross-turn pool survival, bank-tap branching, Omnath P/T); (B) Eye of Ugin reducer +
activated tutor, Kozilek cast-trigger draw, legend rule for lands.

## Phase A — mana retention (2026-12-03, implementer A)
USER rulings on the bank fold (2026-12-03, verbatim): *"We don't need to search this. I don't think the viewer
should be obnoxious about it either. Asking me about individual lands certainly would be. It should just bank it
when it would be wasted otherwise. i.e. Just before any untaps."* and *"I think Gods was the only other deck with
Kruphix and realistically it doesn't really use this effect, so it is primarily important for this deck."* The kill
(USER): *"It can be Awakening and 10 mana or Awakening + Wilderness Reclamation and 7 mana"* (Emrakul extra-turn loop).

Built (both worlds in lockstep, executor GameEngine + rollout TurnSolver):
- **Draw-step fix.** The draw step wiped the floating pools unconditionally (GameEngine::DrawStep, the rollout twin
  in SimulateUpkeepAfterArrivals), so Kruphix's bank never reached main 1. Both now go through `CrossManaBoundary`
  (byte-identical with no retention permanent: it empties the same five fields).
- **Cards.** Horizon Stone (`kruphix_banks_mana`, Kruphix's clause). Omnath, Locus of Mana
  (`retains_unspent_green_mana`: CrossManaBoundary keeps green, beside a converter the rest goes colorless; `wild`
  is not green -- disclosed; `pump_per_unspent_green_mana`: +1/+1 per green unit in ComputeLordBonus). Wilderness
  Reclamation (`end_step_untap_lands`). Awakening (`each_upkeep_untap_all`, at our upkeep and the opponent's).
- **The bank fold** (`MTG_BANK_FOLD`, default ON, shared reader EngineFlags.h; ManaPayment.cpp `BankFoldTapAll`):
  with a retention permanent ours, every free mana source is tapped into the pool just before EACH untap event --
  each Reclamation trigger (end step), each Awakening trigger (our upkeep and the opponent's), and our untap step.
  Face {G} where offered (forced green-only with Omnath alone). Excluded: pain/life taps, storage/depletion/mining
  counters, charge-counter faces, energy, graveyard exile, tap drips/pings, sacrifice and fed routes, restricted
  mana, summoning-sick creatures, definition-less tokens. Deck-gated off where an off-turn window spends untapped
  sources (morph, Soulstoke puts, Maze's End/Heap Gate). One game-log line per bank event with the amount.
  Sound dominance: each tapped source untaps with no window in between.
- **Pre-combat Omnath bank** (`MTG_BANK_FOLD_PRECOMBAT`, default ON, separate rule -- surfaced to the USER): in a
  single-main game with an Omnath-pump creature ours, free {G} non-creature sources are banked before the
  main-1 -> combat boundary.
- **BankManaTap menu** gone everywhere under the fold (search, human play, claude-play); `MTG_BANK_FOLD=0`
  restores it. Known line the menu could still find, recorded: bank a land, then bounce it with a Karoo (Simic
  Growth Chamber) or untap it with an untapper in the same main phase.
- FbNextTurnLethal's next-turn projection keeps a retained pool (Combat.cpp).

Validation (Release, 6 jobs): unit `mtg-test` 4561/4561 pass, incl. `test/unit/test_keep_mana.cpp` (10 cases:
Horizon Stone conversion; Omnath keeps green + P/T; Kruphix bank survives the draw step into main 1 in both worlds;
2x Reclamation = 1+4+4; Awakening at both upkeeps = 6, extra turn = 3; Omnath-alone fold is green-only; pre-combat
fold single-main only; menu gone; the Emrakul extra-turn chain Kruphix + Reclamation + Awakening + N lands = 3N on an
extra turn, 4N on a regular one, executor == rollout). Smoke (`THREADS=6 MTG_PGO=0`): 267/271 byte-identical; the 4
movers are all Gods (the only other Kruphix deck): d0 8.7810 -> 8.7790 (2 games a turn faster), d3/d5/2HG-d5 same
averages with one game (gi18) each changing its line at the same win turn. Attribution: the d0 and d3 rows re-run
with `MTG_BANK_FOLD=0` reproduce the GT digests exactly, so the whole movement is the fold (more banked mana when
Kruphix is out). GT NOT accepted (parent's call). Card audits: `audit_card_costs.py` rc 0 (777/777);
`audit_card_fields.py --update` (snapshot +4 cards) then offline rc 0 (oracle-text divergence for the four new
cards is the usual bracket-note advisory). No scenario fixture: the deck has no provider until phase B.
