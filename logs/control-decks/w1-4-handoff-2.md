# W1-4 handoff 2 (write-ahead batch: permanents, statics, triggers, copy) -- 2026-12-24

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/ctl-w1-4`, branch `wip/ctl-w1-4` (pushed; base `wip/ctl-w1`
39638cb25). NOT BUILT (write-ahead rule). Briefs that bind the next agent: `logs/control-decks/write-ahead-brief.md` ->
`logs/control-decks/w1-1-agent-brief.md`; first handoff `logs/control-decks/w1-4-handoff.md` (E-items, rulings, the
first-compile checklist so far -- all still valid). Helper (uncommitted): `logs/control-decks/w1-4-tools/add_cards.py
<wt> <spec.json>` (cards.json entry after a named card + scryfall_reference row from the oracle cache); example specs
beside it (`copy.json`, `upkeep.json`, `bosk.json`, ...).

## Done since handoff 1
| Commit | What |
|---|---|
| a68e32c50 | **Copy Artifact + Sculpting Steel** finished: apply_one's NONCREATURE enter branch makes the copy swap (ChooseCopyEntrantIndex on enchant_target + ApplyEnterAsCopySwap), reads the copied def (edef) for enters_tapped / loyalty / fading, routes the own-ETB kx through CopyFaceEtbKx, legend gate on EntersAsCopy(). Cards + tests (fan, executor/rollout parity, decline, copy-of-copy). Viewer copy description lowercased. |
| c667250e0 | **Nightmare**: `pt_equals_lands_you_control_subtype` (DynamicBasePower/Toughness, cast estimate, feeds-combat classifier). |
| f9aea2f24 | **Phyrexian Arena, Squee, Assemble the Legion**: `PerformUpkeepDrawLossAndSelfReturn` (after Asylum Visitor in GameEngine::UpkeepStep + SimulateEndAndStartNextTurn); muster via PutAgeCounters + `upkeep_token_keywords` in the shared upkeep-token loop of both worlds. |
| c2483359d | **Alhammarret's Archive**: `draw_doubler` in AttemptDrawIntoHand (HandEntryReason::Draw only), gated on dmg_events_armed (its lifegain_multiplier arms it). |
| dd78374f9 | **Murmuring Bosk**: `tap_painless_produces` (PainForTap) + `etb_untap_reveal_subtypes [Treefolk]`. |

## Remaining, in order
All remaining cards need NEW ACTIVATED ABILITIES (PermAbilityMode) or a searched attack-trigger axis. The template for
one new PermAbilityMode is W1-1 F commit **26d5552f3** (PayDraw / TapSubtypeDraw / TapBounceLegend): Permanent.h enum
(append LAST) + PermAbilityTaps / sacrifice exclusion lists; CardParams cost param + parse + LandAbilityClasses if on a
land; ALL THREE ModeSpec tables in TurnSolver.cpp (~7120 activation scan, ~36345 ActKey snapshot -- slots are table
INDEX, append last, ~54146 Action::AbilityMode) ; the shared resolver in SpellEffects.h (ApplyPermAbility switch,
~49289 / description ~48025); AIEngine executor dispatch; duel OpponentResponses windows when the ability is
instant-speed; audit_viewer_decisions MANIFEST `activate` row; main.cpp chooser. ~300-500 lines per mode.
1. **E3b** (own commit, moves Merfolk): an Aether Vial PUT of Phantasmal Image still resolves the copy UNPINNED
   (`ChooseCopyEntrantIndex(state, active, 0, *copt)` in TurnSolver apply_vial ~79770 and AIEngine deploy_via_vial
   ~5984) -- the in-window greedy shape of E5. Fix: fan named / decline / rank variants on the ActivateVial action
   (enchant_target), pass it through the apply_vial / deploy_via_vial call sites, key it in every Vial signature W1-1
   E5 touched (PlanSignatureFast kSigV, the autonomous dedup ~96686, the has_vial dedups ~70586 / ~92657, and the
   sites near 3734, 23205, 32887, 66066, 150173 -- re-grep, lines moved).
2. **Shrine of Burning Rage** (draft `Red Land Destruction/shrine-of-burning-rage.json`): upkeep charge counter (put it
   in PerformUpkeepDrawLossAndSelfReturn's neighbourhood or the spore-counter site, both worlds; doubler-aware), the
   red-cast watcher (+1 charge, cast-watcher loop), and `{3},{T}, sac: damage = counters to any target` (new mode,
   target searched; horizon playout may cash at lethal).
3. **Ratchet Bomb** (`Artifact Destruction/ratchet-bomb.json`): `{T}: charge` + `{T}, sac: destroy each nonland
   permanent with MV == counters` (charge count is the searched X by activation timing; two modes).
4. **Tormod's Crypt** (`Artifact Destruction/tormods-crypt.json`): `{T}, sac: exile target player's graveyard` (MV 0;
   goldfish value ~0 -- do-nothing dominates on our own graveyard; duel target = opponent; reuse the Jirina exile
   resolution named in the plan).
5. **Aetherflux Reservoir** (`Blue Lifegain/aetherflux-reservoir.json`): cast watcher "gain 1 per spell cast this
   turn" (spells_cast_this_turn, through GainLife so Archive / Faithmender double it) + `Pay 50 life: 50 damage to
   any target` (new mode; life cost, no mana, no {T}).
6. **Atemsis, All-Seeing** (`Atemsis/atemsis-all-seeing.json`): `{2}{U},{T}: draw two, discard one` (a rummage mode;
   the discard is a searched pick -- discard buckets are USER-owned) + combat-damage trigger: reveal hand, six
   distinct MVs -> that player loses (ZoneManaValue split / MDFC; the reveal decline is a USER-settled sound fold).
7. **Thalia and The Gitrog Monster** (`Crucible/thalia-and-the-gitrog-monster.json`): `static_extra_land_drops 1`
   (exists), opponents' creatures / nonbasic lands enter tapped (duel only), attack trigger "sacrifice a creature or
   land, then draw" with a SEARCHED victim (identity-class fold, provider ORDER hook only).
8. **Lashwrithe** (`Swamps/lashwrithe.json`): living weapon (Germ 0/0 + attach) + equip `{B/P}{B/P}` -- equip is
   generic-only today (25 `equip_cost_generic` readers; the draft lists them) so a full `equip_cost` ManaCost with
   Phyrexian pips must reach every equip pricing site, + `+1/+1 per Swamp` (reuse CountControlledLandsWithSubtype,
   the Nightmare helper).
9. Final report per the common brief.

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

## First-compile checklist additions (beyond handoff 1)
* TurnSolver.cpp apply_one noncreature branch (search "W1-4: Copy Artifact / Sculpting Steel"): `edef` local, the
  CopyFaceEtbKx wrap of the FireOwnEtbTriggers kx argument.
* main.cpp copy_desc: std::tolower on the type's first char (cctype reached transitively; add `<cctype>` if not).
* SpellEffects.h `PerformUpkeepDrawLossAndSelfReturn` (before PerformOpponentUpkeepHellbentDraw): EnterHand,
  AttemptDrawIntoHand, ForEachActualDraw, g_reveal_logger, std::find_if.
* GameEngine.cpp / TurnSolver.cpp upkeep-token loops: `Permanent& mp`, PutAgeCounters, CreateTokens 8th arg.
* HandEntry.h `DrawDoublersOf` / `AttemptDrawDoubledChain` (before AttemptDrawIntoHand): Permanent, CardDatabase,
  drawcap::Blocks, the DrawAttemptResult::ActualCard brace init.
* DamageEvents.h PainForTap loop over `std::vector<Color>`; CardDatabase.cpp parse uses the static ColorFromString
  (defined ~1391, before BuildParamsFromJson -- verify).
* test_ctl_w1_4_perm.cpp now includes core/DamageEvents.h + core/HandEntry.h; uses TurnSolver::
  SimulateEndAndStartNextTurnForTest, dmgev::PainForTap, ApplyLifegainReplacements, DrawIntoHandDetailed.
* Validate: `mtg-test -tc='W1-4*'`; smoke identity (expected moves: Merfolk + Breaching Dragonstorm from E3 only --
  every card commit is param-gated on cards no suite deck holds); duel probe Merfolk vs EE (E3/E24).
