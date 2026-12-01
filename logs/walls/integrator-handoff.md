# Walls Stage-2 integrator handoff (2026-12-01)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/walls`, branch `wip/walls` (NOT pushed; never push the shared
branch -- the parent lands it).

## Done
* `0f97a332b` -- all 11 cards implemented (cards.json + engine), WallsProvider routed, viewer rows
  (DECISIONS.md, audit_viewer_decisions.py), unit tests `test/unit/test_walls_cards.cpp` (6 cases, 91 asserts PASS).
  See `docs/design/analysis-walls.md` Stage 2 table for the per-card design and site list.
* Coverage (`analyze_deck.py --coverage-only`): missing [] , every card "full".
* `audit_card_costs.py`: rc 0 (765/765 compared).
* `audit_viewer_decisions.py decks/Walls/Walls.cod --no-sweep`: rc 0 (advisory oracle cross-check only).
* `provider_audit.py --check`: rc 1 from PRE-EXISTING Landfall / Selesnya red flags; Walls "NOT AUDITED" (no profile yet).

## IMPORTANT finding mid-validation
The first full unit run (10 failures + a SIGSEGV) and a Walls game segfault in `TopResolveActive` were a BUILD RACE:
GameState.h was edited while build1 compiled, so some .o files had a stale GameState layout (m_provider offset).
Headers were touched and a full rebuild launched (build4/5/6 logs in `build/scratch/walls/`; repeated 9p
"Cannot allocate memory" -> just re-run `./build.sh`). After a clean build: re-run units
(`scripts/unit_par.sh`) and compare failures; if any remain, check them against a baseline build of `3b90de64b`.

## Validation done after the clean rebuild (build6 EXIT 0)
* `scripts/unit_par.sh`: 4413 / 4413 PASS -- the earlier 10 failures + SIGSEGV were the build race, now gone.
* Sanity (seed 777001, 20 games, b20): d0 5.80, d3 4.65, d5 4.65; `MTG_FLAG_NONCONV=1` x50: 0 `[nonconv]`;
  `MTG_FULL_DEPTH=1 MTG_FD_ORACLE=1` x50: 0 `fd-diverge`. Game log read (d3 gi1): Battlement taps for the live
  defender count (3 with Captain+Battlement+Denial), Arcades cast T4, walls attack, win T5. Logs:
  `build/scratch/walls/sanity/`. STILL TO READ: a Formation-grant game and a Tree exchange game (grep the per-game
  JSON for "Assault Formation" / "exchange").

## Remaining, in order
1. (done)
2. `audit_card_fields.py --update` RAN but hit 232x HTTP 429: the offline audit is rc 1 (fails closed) on 5 UNFETCHED
   cards (Arcades, Overgrown Battlement, Tree of Redemption, Jaddi Offshoot, Spara's Headquarters); every HARD field
   that was compared matches. The partially-refreshed `scryfall_reference.json` is left UNCOMMITTED. Re-run
   `--update` once the rate limit clears, then the offline audit, then commit the snapshot.
3. Sanity: `build/scratch/walls/tools/sanity.sh` (d0/d3/d5 x20, nonconv x50, fd-oracle x50; DONE marker
   `build/scratch/walls/sanity/DONE`). Read >= 2 per-game logs: walls cast, grants/Arcades attack for toughness,
   Battlement scaling, Tree exchanges, Shield Sphere ({0}) cast. Report `[nonconv]` / `[fd-diverge]` counts.
4. Smoke tier byte-identity: `bash test/regression.sh --smoke` (read `.claude/skills/regression-testing.md`);
   every existing deck must be play-changed=0. Do NOT accept.
5. Update the ledger's validation section; commit.

## Parent's design decisions (verbatim)
See the brief: 1-13 (shared helpers at every combat site gated on deck_has_toughness_damage; Arcades static +
Formation temp flag with temp_vigilance lockstep; GrantAttackDespiteDefender with K searched and top-K fold ordered
by a WallsProvider hook; +0/+1 via ApplyFirebreathing R1; Keyword::Shroud; Arcades draw with defender filter;
mana_per_creature_keyword with ScaledDorkCountsCard everywhere; ExchangeLifeToughness fully searched with
DefHasMutableBasePT; Jaddi/Blossoms/Omens/Spara's per drafts, Shield Sphere / Perimeter Captain block clauses
PROVISIONAL; EvalCard via WallsProvider::ComboCardValue; WallsProvider routed above stompy/anti on
defender_attack_grant_cost || defenders_can_attack || mana_per_creature_keyword; viewer bucket A rows;
DeckUsesSecondMain unchanged).
