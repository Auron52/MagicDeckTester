# W1-4 handoff (write-ahead batch: permanents, statics, triggers, copy) -- 2026-12-24

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/ctl-w1-4`, branch `wip/ctl-w1-4` (pushed to origin; base
`wip/ctl-w1` 39638cb25). NOT BUILT (write-ahead rule: no build, no cmake). Briefs that bind the next agent:
`logs/control-decks/write-ahead-brief.md` -> `logs/control-decks/w1-1-agent-brief.md`; scope = the W1-4 row of
`docs/design/control-decks-integration-plan.md` section 3 + E3, E24, E12, E13, E22 (section 4).
Helper (uncommitted, under logs/): `logs/control-decks/w1-4-tools/add_cards.py <wt> <spec.json>` inserts cards.json
entries (text insertion after a named card, existing format) + scryfall_reference rows (alphabetical, from the oracle
cache). Spec shape: `logs/control-decks/w1-4-tools/field.json`.

## Done (commits on wip/ctl-w1-4)
| Commit | What |
|---|---|
| 7218f558d | **E3**: unpinned enter-as-copy cast replaced (decision space only) by same-line RANK variants `CopyRankPin(r)` (r-th distinct name, newest first; `kCopyRankBase = -0x100000`); SubsetHasMissingTrickTarget admits rank r only if the subset's other actions supply > r distinct-name entrants (liberal weights); ApplyAttachSpellDependencyOrder puts a rank copy after the plan's other entrants; a NAMED source gone at resolution declines. Moves Merfolk + Breaching Dragonstorm. |
| 036012fc9 | **E24**: `ApplyEnterAsCopySwap` (one swap for EffectHandler, apply_one creature branch, rollout Vial put, AIEngine Vial put) strips `m_ts_mask` grants (RestoreTypeStatics). Goldfish byte-identical. |
| d1747c333 | **E12**: `LandfallEntryCensus` armed at land entry (LandPlay drop after push; fetch crack-on-play with the fetch as phantom; EnterLand single put; Manabond batch), read once by FireLandfallTriggers (Scute's lands, Field's names). Armed only with a counted watcher in play. No suite deck holds Scute Swarm -> byte-identical today. Also carries `landfall_if_distinct_land_names` + `CountDistinctNamedLands` (inert until Field). |
| 7cb70d3ea | **E13**: `DropRearmUnbounded` = land-drop deck with a drop still open (was: Fastbond only). |
| b9ab63d9f | **E22**: `PutAgeCounters` through DoublerShift. Byte-identical (no suite deck has age-counter card + doubler). |
| 1edb0dfa1 | **Field of the Dead** card (cards.json + reference row + tests); land carriers excluded from the LANDFALL provider signature. |
| b8c5163d9 | **Copy plumbing (WIP)**: `CardParams::enter_as_copy_of_types`, `copy_adds_types`, `EntersAsCopy()` at every copy gate, `CopySourceEligible`, exception types in the swap, viewer chooser filter/description. |
| 74c22f322 | audit_viewer_decisions.py classification of the new params. |

Tests: `test/unit/test_ctl_w1_4_copy.cpp`, `test_ctl_w1_4_land.cpp`, `test_ctl_w1_4_perm.cpp` (in CMakeLists after
test_wizards_w1f.cpp). All TEST_CASE names start `W1-4 `.

## Remaining, in order
1. **Copy Artifact / Sculpting Steel finish.** The rollout's NON-CREATURE enter branch in TurnSolver apply_one
   (`else if (!def.card.IsInstant() && !def.card.IsSorcery())`, "Non-creature permanent (e.g. Aether Vial...") has
   NO copy swap: add `ChooseCopyEntrantIndex(state, active, enchant_target, def)` + `ApplyEnterAsCopySwap` after the
   perm is built, and read the COPIED definition (edef) for enters_tapped / loyalty / fading / the own-ETB cascade
   below it (mirror EffectHandler::EnterBattlefield, which already uses `edef` generically). Also check the legend gate
   in that branch (EnforceLegendRule when EntersAsCopy). Then add the cards.json entries (drafts
   `logs/control-decks/Artifact Destruction/copy-artifact.json`, `sculpting-steel.json`; params
   `enter_as_copy_of_types ["Artifact"]`, Copy Artifact also `copy_adds_types ["Enchantment"]`) and tests (decline =
   plain enchantment/artifact; copy of Sol Ring taps for CC in both worlds; Copy Artifact copy is Artifact+Enchantment;
   Sculpting Steel copying a Copy-Artifact copy keeps Enchantment; CollectActions fans named + decline + ranks).
   Isochron Scepter / One Ring interactions depend on those cards' own drafts (not in cards.json) -- note only.
2. **E3b (not done, disclose to the parent):** an Aether Vial PUT of Phantasmal Image still resolves the copy
   UNPINNED (`ChooseCopyEntrantIndex(..., 0, ...)` in TurnSolver apply_vial and AIEngine deploy_via_vial) -- the
   same in-window greedy shape as E5. Fix = fan named/decline/rank variants on the ActivateVial action
   (enchant_target), pass it through the 4+5 apply_vial/deploy_via_vial call sites, and key it in every Vial
   signature W1-1 E5 touched (PlanSignatureFast kSigV, the autonomous dedup ~96686, has_vial dedups ~70586/92657,
   3734, 23205, 32887, 66066, 150173). Moves Merfolk (Vial + Image).
3. Cards, each its own commit (drafts under `logs/control-decks/<Deck>/<slug>.json`; card text ONLY from
   `logs/control-decks/scryfall-oracle.json`): Nightmare + Lashwrithe (`pt_equals_lands_you_control_subtype`, Swamps;
   Lashwrithe living weapon + Phyrexian equip), Phyrexian Arena, Assemble the Legion (use `PutAgeCounters`-style
   doubler-aware counter put for muster counters), Squee (upkeep return; "may" = sound fold per plan), Shrine of
   Burning Rage (counter triggers + sac X searched), Alhammarret's Archive (`draw_doubler`), Aetherflux Reservoir,
   Tormod's Crypt, Ratchet Bomb (charge X searched), Atemsis (ZoneManaValue split/MDFC + reveal alt-win; reveal
   decline = sound fold), Thalia and The Gitrog Monster (exact name), Murmuring Bosk (`tap_painless_produces` +
   Treefolk reveal gate per Scryfall). Each new param: CardDatabase.h/.cpp + audit_viewer_decisions.py
   (MANIFEST or INERT_PARAMS) + `scripts/control_card_class.py` row if that script lists cards.
4. Final report per the common brief.

## USER rulings in force (verbatim)
* No greedy pick inside the search window; heuristics only in a provider to restrict/order (CLAUDE.md, 2026-09-30).
* "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (2026-12-22)
* Completeness: a budget may re-price work, never make a line unfindable at unlimited budget (2026-10-06). A cap on an
  enumeration is a budget PRICE, never a hard gate.
* Sound identity/dominance folds may live in the engine and default ON.
* Wizards legend rule: "Yeah, I think it's fine to just keep the card when you have a legend. I don't think there is
  any benefit to keeping the token in the deck." / "Technically that should probably be a provider prune rather than
  a forced decision, though, since it is possible some other deck could have a reason to keep the token."
* Plan section 8 settled: Squee's "may" and the Atemsis reveal decline are sound folds (ON).

## Open points for the parent / USER (defaults taken)
* E3's rank admission is a LIBERAL count bound in the subset filter (weights: 1 per other action, 2 per permanent
  spell, +2 cascade / exile-until-nonland; bonus 1 Image, 2 Protege, +2 self-cascade). An action producing more
  distinct-name entrants than its weight could hide a rank -- none in any list holding a copy card. Default: ship.
* E3 changes a NAMED copy source that left before resolution from "heuristic fallback" to "decline" in both worlds.
* E13 moves EE / Maze's End only on a main with 5+ re-arm passes while a drop is open (expected rare).

## Integrator first-compile checklist (so far)
* SpellEffects.h: `CopySourceEligible` / `kCopyRankBase` block before ChooseCopyEntrantIndex; `ApplyEnterAsCopySwap`
  (uses RestoreTypeStatics, EmitPlayEvent); `LandfallEntryCensus` block before FireLandfallTriggers (std::find on
  InternedName); `PutAgeCounters` (DoublerShift forward-declared earlier).
* TurnSolver.cpp: static helpers `CopySameLine*` before SubsetHasMissingTrickTarget (uses Player, kCopyRankMax);
  E3 post-pass before the ETB CHOICE AXIS post-pass; `DropRearmUnbounded`.
* ManaPayment.cpp: rank clause in IsDependentAttachSpell / ApplyAttachSpellDependencyOrder (Action::Kind::Unearth,
  CastFromGraveyard, PutFromHandAbility names).
* CardDatabase.h: `std::vector<CardType>` member + `EntersAsCopy()` member function in CardParams;
  CardDatabase.cpp parse uses the static CardTypeFromString.
* Validate: `mtg-test -tc='W1-4*'`; then smoke identity (expected moves: Merfolk, Breaching Dragonstorm from E3 only);
  duel probe Merfolk vs EE (E3/E24).
