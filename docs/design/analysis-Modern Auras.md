# Modern Auras analysis ledger

Deck: `decks/Modern Auras/Modern Auras.cod` (60 main, 15 unreachable sideboard cards). Started 2026-12-12.

## Status

Complete and landed on `phase-1-2-deck-analyzer` (`c983de5b1`, 2026-12-13 06:59 UTC) after a rebase over 120 upstream commits, a staged Release build, full smoke (303/303 pass, per-game audit zero changes, 117 min on this 12-thread box) and `check_gt_logs.py` (1,762 consistent). No exhaustive mulligan profile or value leaf has been generated; those are separate later stages. Stage 1 coverage found three missing cards: Silhana Ledgewalker, Keen Sense, Dryad Arbor. All three Oracle records were fetched directly from Scryfall and implemented. The cost/field audit, provider audit, baseline profile, play-viewer audit, Codex-play sweep, fetch-policy A/B, discard A/B, same-run suite cost gate, and all three regression tiers are complete. The eight-block horizon tie-break follow-up finished (NO SIGN: 3 changed games of 8,000 paired); the unlimited-budget recovery check of its two slower games is recorded under Verification. This is distinct from `decks/Auras`. The initial parallel compiler OOM was avoided by a serial build, then by a tested staged `-O3` build that permits four jobs after the two largest objects compile serially.

## Card model and viewer

| Card | Tier | Model | Viewer |
| --- | --- | --- | --- |
| Silhana Ledgewalker | 1 | 1/1 Elf Rogue for {1}{G}, Hexproof. Blocking restriction inert with passive opponent. | Creature cast; no card choice. |
| Keen Sense | 2 | Aura host searched; existing `aura_damage_trigger_draw` fires on host damage events. | Aura target surfaced. Optional draw uses the existing Curiosity automatic fold. |
| Dryad Arbor | 3 | Land Creature Forest Dryad, green 1/1, no cost, produces {G}; mana_dork template enforces creature {T} restriction. | Land play and Forest fetch target are existing choices. |

## Modeling disclosures and decisions

- Silhana Ledgewalker's blocking restriction is outcome-inert only because the goldfish opponent never blocks. Its Hexproof is inert because that opponent never targets it.
- Keen Sense's optional draw follows the existing Curiosity rule: take the draw while the library is nonempty. The user approved this automatic goldfish choice fold on 2026-12-12; the viewer does not offer a decline choice.
- Keen Sense says "Enchant creature". Its legal opposing-creature target is now surfaced in human play and accepted by the Aura resolver; autonomous goldfish search omits that branch because the passive opponent never attacks or blocks. The focused opponent-menu and attach scenarios passed on the rebuilt binary.
- Dryad Arbor's turn-1 summoning sickness and turn-2 mana use passed a targeted d0 runtime probe and subsequent searched play checks.

## Verification

- Stage 1 coverage: missing 3, no partial existing cards; sideboard unreachable.
- Stage 3 coverage after entries: no missing or partial cards.
- Fetch hold review: Wooded Foothills and Windswept Heath both model a battlefield hold and a same-turn crack. The original autonomous default resolved a fetch on play and narrowed its target to the first ranked land. Exact oracle replay at seed 910019/index 18 exposed a turn lost to that policy: the default played Razorverge Thicket on turn one and won T5, while the expanded fetch search played Windswept Heath, cracked for Temple Garden, cast Slippery Bogle, and won T4. A Modern Auras fetch order now prioritizes Temple Garden and demotes summoning-sick Dryad Arbor; order alone still won T5. `ModernAurasProvider::ConsiderFetchHold` now offers the held and same-turn crack paths only on turn one when Bogle or Scout is in hand, recovering the T4 line on the final binary. Human play continues to surface every legal fetch target and hold. The final 20-game paired oracle check matched exactly; the 100-game old/new policy A/B had ten one-turn gains and no slower wins. The final same-run cost gate passed at 1.49x Hinata.
- Provider: `ModernAurasProvider` routes this deck before NivMizzetCombo and supplies the validated KeepFloor, Aura discard, Horizon Canopy dig, and fetch policies. The corrected route probe and deck-specific verifier policy gate passed. A final global `provider_audit.py --check` listed Modern Auras under `ModernAuras` with no flag, but returned failure for existing Landfall and Selesnya Lifegain policy gaps unrelated to this deck.
- Build: `MTG_BUILD_JOBS=1 ./build.sh` passed. Baseline fixed-recipe profile generated with 21 card scores; corrected `mulligan.min_playable` to 1 per the multicolor workflow requirement. No hand-score gate or exhaustive mulligan table was added.
- Final narrowed-binary viewer decision audit: 20 games at seed 820001, expected `land_entry`, `target`, `tutor_etb`; all surfaced, and `discard` also appeared. There was no hard miss, self-guard failure, or driver failure. The Oracle-text cross-check reported no choice phrase left unmodeled by params. 5h PASS.
- Final-binary `mtg-regression-test`: 123/123 test cases and 2,703,337/2,703,337 assertions passed.
- Final strict viewer reference check: 1,073 references, zero play drift, enum gaps, mulligan drift, or contract failures; 461 exact, 611 repaired stale indices, and one suboptimal reference beaten. No stateless fallback in 21,600 interactive steps.
- Final scenario side stage: 714 passed, zero failures or errors, including the new opposing-host Aura fixtures.
- Final runtime `verify_deck.py` sweep: coverage, offline card fields, viewer surface and wiring, mismatch, play invariants, Codex-play, suite presence, and provider-policy gates passed. The mismatch arms completed at seeds 7001 and 8001 with 20 games each and zero `[nonconv]`/`[fd-diverge]`; eight play-invariant games checked 156 decisions with no determinism, integrity, or progress failure. The only blocking gate was the expected absent overnight GT. The no-network cost audit was skipped here; the separate live Scryfall audit passed.
- After accepting overnight GT, the final no-network/no-sweep `verify_deck.py` static pass had every blocking gate green, including all three suite tiers with GT. The full `test/check_gt_logs.py` reported 1,696 consistent logs, zero stale, and zero missing. The runtime sweep above supplies the separately completed mismatch and invariant evidence.
- Final smoke and regression tiers: all nine Modern Auras jobs were NEW and passed, then their fingerprints and per-game logs were accepted. Smoke: d0/1000 5.6550, d3/10 4.9000, d5/40 4.7250, 2HG d5/20 5.7500. Regression: d0/1000 5.6640, d3/15 5.0667, d5/60 4.7333 and 4.7833, 2HG d5/30 5.4667. The shared 10 smoke and 15 regression seeds had no d3-to-d5 slower wins. The 2HG regression seed 2012/index 10 took 1,234,551 ms and won T8; it was search time, with ~0.3 GiB process RSS and flat swap. The strict viewer and 714-scenario side stages passed in this same run.
- Final overnight tier: all nine new Modern Auras jobs passed and their fingerprints and per-game logs were accepted with the same deck filter. Four d0/2000 blocks averaged 5.6475, 5.6040, 5.6795, and 5.6720 turns; d3/25 averaged 4.6000; four d5/300 blocks averaged 4.7567, 4.8433, 4.7867, and 4.6733. The 25 shared d3/d5 games had identical win turns. The 714-scenario side stage passed again. The per-game audit found no searched-depth slowdowns or play changes, with all nine keys new. Slow/unwon d5 games were replayed and attributed to late mana or attacker draws in their observed lines; no illegal or missing play was found.
- Multi-depth outlier inspection from the accepted tiers: among 40 shared smoke d0/d5 games, d5 was faster in 21 and tied in 19; among 60 regression games it was faster in 29, tied in 30, and slower in one. That regression outlier is seed 2039/index 37: d0 T4, d3/b10 T5, d5/b20 T5. Action logs show d5 fetching on T1, shuffling away the early Ethereal Armor draw that made d0's Razorverge Thicket line lethal on T4. The exact d5/b100 replay chose the Thicket line and won T4. This is a budget-sensitive one-turn result, not evidence of a rules failure; the aggregate searched result still improves on d0.
- Generic Aura spillover check: a one-thread batch replayed the first 20 pinned Auras smoke games and first three pinned Bruna smoke games at both d3 and d5, using the same seed, budget, and profile as the suite. All 46 win turns matched their accepted per-game logs. This is a targeted smoke sample for the shared Aura toughness and life-gain edits, not a full-tier comparison.
- Overnight d5 seed-4004 partial outlier inspection (before the full tier verdict): the three T8 games checkpointed through index 176 were replayed with action logs. Seed 4102/index 98 had only one land until turn 8 and did not draw its one-mana Bogle until turn 5; seed 4144/index 140 had only a Forest until a turn-7 fetch unlocked its white Auras; seed 4180/index 176 did not draw a second land for its two-mana Silhana until turn 6. Each won T8 after the missing mana or attacker arrived. These are draw constraints in the observed lines, not a demonstrated illegal or missing play.
- Overnight d5 seed-5005 partial outlier inspection: the two games unwon by the eight-turn cutoff were replayed. Seed 5038/index 33 opened on Plains with green Auras and Silhana, then drew its first green source on turn 6; it reduced the opponent to one life on turn 8. Seed 5123/index 118 opened on Plains with Bogle and green Auras, drew no green source until turn 7, and reduced the opponent to 11 life on turn 8. Neither trace showed a missing legal play. The opening hands were kept by the baseline profile; a refined mulligan profile is a later, separate optimization.
- The same seed-5005 block's two T8 wins were also replayed: seed 5077/index 72 drew green on T5, then won after three Bogle attacks; seed 5079/index 74 kept a one-land hand with two-mana Silhana, drew Scout on T4 and its second land on T7, then won T8. Neither was a rules or search-execution failure.
- Overnight d5 seed-6006 partial outlier inspection: seed 6052/index 46 was unwon by T8. It kept Horizon Canopy as its only land with a two-mana Silhana as its attacker; Gladecover Scout arrived T6 and the second land arrived T8, leaving the opponent at eight life. Its slow clock was an opening-hand/draw constraint in the observed line; no illegal action or missing play was seen.
- Seed 6292/index 286 was the other unwon game in seed-6006: a Plains-only opener had Scout/Bogle and Auras but no green source until Razorverge Thicket on T7. Bogle's first attack was T8 and left the opponent at 11. The observed line again had no missing legal cast.
- Overnight d5 seed-7007 partial outlier inspection: seed 7010/index 3 kept Plains as its only land with Silhana as its attacker. It drew no second land or green source until Temple Garden on T8, then cast Bogle and Hyena Umbra but could not attack that turn. This is another land-starved opening hand; no card or search execution failure was observed.
- In the same seed-7007 block, seed 7101/index 94 also kept a Plains-only opener with Bogle and Auras. Razorverge Thicket was the first green source on T7, and the opponent had gained two life from its baseline board by then; the first attack on T8 left it at 15. The replay again shows delayed mana access rather than a missing legal cast.
- Later seed-7007 outliers have the same shape. Seed 7219/index 212 drew its first green source (Razorverge Thicket) on T6, cast Scout that turn, and won T8 after two attacks. Seed 7298/index 291 drew Temple Garden on T6, made its first Bogle attack on T7, and left the opponent at 12 on T8. Both opened on Plains with a green attacker in hand, and their traces showed no illegal or missing play.
- Overnight depth sanity: the d3/b10 seed-4004 block finished 25 games at 4.6000 average turns. All 25 per-game win turns exactly matched the corresponding d5/b20 seed-4004 games (13 T5, 11 T4, one T6), with zero deeper-search slowdowns.
- Same-seed 30-game multi-depth check (seed 900101): d0 5.500, d3/b10 4.967, d5/b20 4.933 average win turn on the pre-fetch binary. No individual game slowed from d0→d3 or d3→d5. Repeating d5 on the narrowed final fetch policy with `MTG_FLAG_NONCONV=1` and `MTG_FD_ORACLE=1` averaged 4.800: four games became one turn faster than pre-fetch, none slower, and all 30 matched the later withdrawn broad fetch policy. The final run emitted zero `[nonconv]` and zero `[fd-diverge]` lines.
- Final fetch policy oracle check: 20 paired games at seed 910001, d5/b20, default and `MTG_SEARCH_ORDER=1 MTG_UNPRUNED=1` both averaged 4.500 turns and matched all 20 win turns. The earlier binary lost one turn at index 18; the final binary's Windswept Heath → Temple Garden line wins T4 in both arms. In a separate 100-game old/new paired policy check at seed 940001, the pre-fetch binary averaged 4.900 turns and the final binary 4.800: ten one-turn gains, 90 ties, zero slower wins. The binary SHA-256 prefixes were `e832dee7` and `dcd38131`; profile was identical.
- Fetch-policy cost revision: a later smoke d5/b20 block on the `08ae5468` binary spent 2,083,984 core-ms over 40 games (52,100 per game), versus the then-recorded Hinata reference 8,279.953. Its ~6.29x ratio exceeds the user's 3x admission cap despite the quality gain. The broad `ConsiderFetchHold=true` policy was therefore withdrawn. The narrowed opening-turn rule enables hold only with Slippery Bogle or Gladecover Scout in hand. Its staged `-O3` build (`dcd38131`) passed with stable swap. The exact same 40-game block spent 320,338 core-ms (8,008 per game, ~0.97x that earlier Hinata measurement) and averaged 4.725 turns versus the broad rule's 4.700. Its 20-game default/full-search oracle check matched all win turns and also matched the broad rule's 20-game default result (4.500 average); seed 910019 still won T4. The 100-game paired quality A/B at seed 940001 averaged 4.800 for the narrow rule versus 4.900 before any fetch change: ten one-turn gains, 90 ties, zero slower wins. Against the broad rule it had one one-turn gain and one one-turn loss, the same average. The final same-run `suite_gate.py --cost` passed: candidate worst searched shape `modernauras2hg_regression_d5_b20` 45,822.333 core-ms/game versus Hinata 30,788.560 in the same 12-job, 2,624-game pooled batch, ratio 1.49x below the 3x limit. The candidate number includes a 0.28-hour game at 2HG seed 2012/index 10. The first regression run and quick leaf check were stopped because they measured the withdrawn policy.
- Earliest-win miner cost probe: the standard `mine_heuristics.sh` path at d5/b3000 on one game (seed 960001) spent over ten minutes of CPU on its first decision and emitted no `ewins` label. The probe was stopped without adopting a mined rule. A 300-game-per-seed run at this rate is not practical on this machine; the deck-specific fetch rule instead has an exact 20-game full-search oracle comparison and a paired outcome A/B.
- Horizon tie-break eight-block follow-up (`leaf_tiebreak_check.py --blocks 8 --games 1000 --threads 8 --tag modern_auras_narrow_eight_blocks_20261212`, binary built from `7f0b0a052`'s tree, 2026-12-12 18:23 to 2026-12-13 04:34 UTC): 16,000 games (8,000 paired) at PLAY settings (d5/b20, provider ModernAuras). Half A net +2 (2 worse, 0 better), half B net -1 (0 worse, 1 better), all net +1 turn. Binding: 3 changed games (0.037%). Verdict `NO SIGN AT THIS SAMPLE`; the script would need ~27 blocks to call a direction. Changed games: seed block 1100000 index 398 base T6 -> tie-break T7, index 344 base T7 -> T8; block 1700000 index 976 base T8 -> T7. Per the script's own reading, a lever that does not bind at a large sample costs the deck nothing, and the default (ON) stays. Gate 2 (game by game, on the same pre-rebase binary): both slower games reproduce singly (index 398 base T6 / tie-break T7; index 344 base T7 / T8; a single-game chunk needs `seed = 1100000 + gi` with `game_index = gi`, because a chunk's shuffle seed is `seed + i`). With the tie-break ON at d5 and unlimited budget they win T6 and T7, recovering the base win turns, so neither line is made unfindable. Gate 1 cannot call a direction at 0.037% binding; the default (ON) stays. A ~27-block rerun would cost about 30 h on this box for at most a few more changed games, so it was not started; it is available if wanted. The `test/suite_cost.json` Hinata row kept the upstream measurement at the 2026-12-13 rebase; the Modern Auras row was measured in the run where Hinata cost 30,788.560 ms/game (ratio 1.49x).
- Horizon tie-break quick check: 800 total games (400 paired) at PLAY settings, with zero changed games and zero net turns in each half. Verdict `NO SIGN AT THIS SAMPLE`; follow-up at eight seed blocks is required before concluding. Discard evidence and all three regression tiers are complete; the leaf follow-up remains pending.
- Suite entries drafted in all three tiers under unique key `modernauras`, plus a searched 2HG canary in smoke/regression. `suite_gate.py --require` and the final same-run Hinata cost gate passed.
- Earlier same-run `suite_gate.py --cost` PASS on the pre-fetch policy: candidate 15,301.6 core-ms/game (worst `modernauras2hg_regression_d5_b20`), Hinata 8,279.953 core-ms/game, ratio 1.85x below the 3x rule. The pooled regression batch ran 12 jobs/2,624 games with `THREADS=2` and `MTG_RSS_CAP_GB=5`; Modern Auras d5 non-2HG blocks averaged turn 4.75 and 4.80. Scenario side stage passed (711 fixtures); strict viewer reference stage passed 1,073 refs with zero play drift/enum gaps/contract failures. The final narrowed fetch policy's later cost gate is recorded above.
- Provider route signature tightened after the first cost run: requires Silhana Ledgewalker and either Keen Sense or Dryad Arbor, so a generic Dryad Arbor deck cannot inherit this provider. The final build and provider route recheck passed.
- Convergence loop 2: the new provider inherited Generic's hard-false dig gate, so its four Horizon Canopies could not be sacrificed for a searched draw. Added the same dig hooks as the separate Auras provider, including searched dig/no-dig variants. The rebuilt binary passed subsequent viewer, multi-depth, and oracle checks.
- Convergence loop 3: Codex-play seed 870001 found an Aura-wearing Bogle displayed as 6/1 with Daybreak Coronet, despite its +3/+3. `LethalToughness` also feeds state-based lethal checks and omitted Aura toughness; `CombatToughnessOf` separately added Aura toughness. Fixed the shared helper, removed the combat double count, and added a focused Bogle/Aura unit check. The final staged build, focused unit, and viewer replay passed. Both Codex players won turn 5 on the old binary, matching its searched turn 5.
- Convergence loop 4: Codex-play seed 870015 found that a 9-damage Bogle wearing Daybreak Coronet and Spirit Link gained only 9 life on a nonlethal turn. Spirit Link and Armadillo Cloak have separate damage-triggered gains, not lifelink grants. Added `aura_damage_life_gain` and one triggered gain per attached Aura for that Aura's controller; combat resolves them after the damage step's lifelink. A rebuilt-binary replay of 870015 now gains 18 life on the nonlethal turn (23→41). Its lethal 12-damage turn gains 12 from lifelink (41→53), while the Spirit Link trigger does not resolve after game end. Spirit Link and Armadillo Cloak also now offer legal opposing-creature targets in human play. Their noncombat-damage trigger is still unimplemented: the shared noncombat dispatcher lacks a damage-source identity, and no Modern Auras creature can deal noncombat damage. Focused doctest harness: 28 cases, 527 assertions passed, including multiple Aura copies, lifelink stacking, opposing Aura controller, and lethal resolution. Keen Sense and Spirit Link opponent-menu scenarios and Keen Sense opposing-host attach scenario passed.
- Convergence loop 5: Exact index-0 comparison exposed a mulligan boundary that a 16-game indexed batch hid. Search kept a seven-card hand with no hexproof attacker at seed 870010, fetched a summoning-sick Dryad Arbor, and won T5; Codex mulliganed to a seven with Scout/Ledgewalker and won T4. A profile `required_pieces` trial fixed 870010 but over-mulliganed a functional five-card no-attacker hand at seed 870012, turning a Codex T5 into search T6. `ModernAurasProvider::KeepFloor` now rejects seven- and six-card hands without Bogle/Scout/Ledgewalker, then uses the normal profile keep test at five or fewer. The final `-O3` serial build passed; exact index-0 replays won T4 at 870010 and T5 at 870012. The complete 16-seed replay was `[5,5,5,5,5,5,4,7,5,4,5,5,4,4,5,5]` (mean 4.875), with no search win slower than the Codex-play line. The profile again has no required-piece cleanup protection; the approved provider cleanup quotas control excess attackers. In the paired 400-game KeepFloor comparison, OFF averaged 4.8825 and ON 4.8325 (24 faster, 14 slower, 362 tied); the favorable 0.0500-turn trend is modest (paired SE 0.0264). The slower indices were 8, 112, 134, 143, 175, 189, 207, 215, 216, 230, 305, 310, 356, and 369; two OFF losses at indices 247 and 375 became ON wins. Because the only A/B change was the forced mulligan of a seven- or six-card hand without a dedicated hexproof attacker, these regressions are the opportunity cost of rejecting a hand that would have developed quickly enough in that seed. Per-turn OFF traces for all 14 were not retained, so no more specific line-level explanation is claimed.
- Reference safety: `scripts/check_references_safe.py` PASS (25 checkouts/worktrees scanned; every untracked/modified reference protected).

## Discard evidence and approved bucket policy

The prescribed 400-game d3 searched labeller found five real cleanup discards, all from 8-card hands. Every decision had multiple equally good sheds; the status quo picked a searched-optimal card all five times (zero mean regret). Duplicate-band also had zero regret. There was no derived flat order or paired outcome A/B, so this evidence supports non-inferiority only within a very small sample.

The user approved the policy with corrections: one attacker total, at most three lands total,
and at least three Auras if present. All permanent quotas count battlefield copies first.
Implemented in `ModernAurasProvider::CleanupDiscardCandidates`, default on with
`MTG_MODERN_AURAS_BUCKET_DISCARD=0` restoring the inherited ranking:

1. Keep one dedicated hexproof attacker across battlefield and hand, preferring Slippery Bogle, Gladecover Scout, then Silhana Ledgewalker. Dryad Arbor counts as a land and backup host, not the preferred attacker.
2. Keep up to three lands total across battlefield and hand. Choose missing green/white coverage first; prefer untapped duals and Horizon Canopy over Dryad Arbor, whose mana tap is delayed by summoning sickness.
3. Keep at least three Auras total across battlefield and hand if available, prioritizing Ethereal Armor, Rancor, Daybreak Coronet, then the remaining Auras by damage value. This is a floor, not a cap: useful surplus Auras outlast spare creatures and excess lands.
4. Shed Path to Exile first in the passive-opponent goldfish. Then shed other overflow, spare creatures, excess lands, and finally surplus Auras. Within each surplus role, the card farther from castable sheds first.
5. Route the full order through `CleanupDiscardRankingWithOrder` for staged-card and required-piece protections, then return one index. Recompute after each shed because quotas and castability change with the hand. `MTG_MODERN_AURAS_DISCARD_FAN=1` exposes the full ranked order for searched-label evidence only; the default remains one candidate.

The five initial natural-play searched labels tied, so measured benefit there was unproven. The withdrawn wide-fetch binary's first 20 matched OFF/ON games had identical win turns and play digests; 13 search-unit counts differed, but neither arm emitted a real cleanup trace. Those partials could not be resumed against a new binary. On the narrowed-fetch binary, five focused main-2 eight-card cleanup scenarios tested Path, surplus attacker, surplus land, third-Aura floor, and extra Aura. The rule's chosen discard was searched-win-optimal in all five. In the Path scenario, shedding Path won T7 while shedding Rancor won T8. Raising opponent life to 15 made three more states discriminating: surplus-land sheds won T6 versus Aura sheds T7/T8 (generic shed Spirit Mantle, rule shed Forest); third-Aura-floor sheds of Armor/Rancor won T8 versus Scout/excess-land sheds T7 (rule shed Scout); extra-Aura sheds won T7 versus surplus attacker/land sheds T6 (rule shed Silhana). Thus two focused states improve the generic heuristic and all three ON choices match searched optimum. These are constructed states, not a natural-play outcome claim.

The final narrowed-binary paired OFF/ON natural-play A/B completed 100 games per arm at d3/b10 with the same profile (`da847f45`) and binary (`dcd38131`). Both averaged 4.8400 turns, and every paired win turn and per-game play digest matched (zero divergences). The win-turn histogram was T3:1, T4:26, T5:62, T6:10, T7:1. Total search units were 6,168,974 OFF versus 6,112,947 ON (~0.91% less), but there is no observed natural-play outcome benefit. One real T2 cleanup occurred, seed 930022/index 22. Both ON and OFF chose Silhana Ledgewalker, won T6, and had the same play digest (`c72c7ff4aefe04ba`). Full trial labels on the OFF state marked Silhana T6 optimal (tied with Hyena Umbra, Spirit Link, Spirit Mantle, and another Silhana); shedding Ethereal Armor, Windswept Heath, or Slippery Bogle instead led to T7. An exact ON replay with `MTG_TRACE=discard` confirmed the chosen card. After the final staged build (`e7a31fec`), both default and full-ranking evidence flag replays of seed 930022 chose Silhana and won T6. The cleanup trace's `cands=8` reports legal hand choices in both arms, so it does not measure the provider's narrowed candidate count. All three regression tiers passed.

## Encoded assumptions and heuristics (Stage 6a)

This disclosure is read from the current `ModernAurasProvider` overrides and the mainboard card records. The separate `AurasProvider` cast-order and Light-Paws hooks do not apply: `SelectDecisionProvider` routes this signature to `ModernAuras` before the broad Niv signature set by Keen Sense.

| Assumption or hook | Source | Classification | Consequence or limit |
| --- | --- | --- | --- |
| Passive opponent | `GoldFishRunner`, `GameEngine`, `OpponentDeck` | Goldfish model | One opponent does not cast, attack, or block. It does make scripted land drops, whose enter effects can change life; results are not a matchup win rate. The 2HG rows use the shared-life team variant. |
| Deterministic, known library; eight-turn cutoff | `AIEngine`, `test/regression_cases.sh` | Search model | The search sees the seeded shuffle. An unwon game scores as turn 9. Shipped suite cells use d0, d3/b10, and d5/b20; individual higher-budget replays are diagnostic. |
| Post-combat main | `GoldFishRunner::DeckUsesSecondMain` | Search scope | Keen Sense's combat-damage draw sets `aura_damage_trigger_draw`, so this deck searches a second main under default-on `MTG_NIV_SECOND_MAIN`. The engine still omits combat and opponent-turn instant priority windows. |
| Baseline mulligan profile | `Modern Auras.profile.json`, `AIEngine::LookaheadBottoming` | Heuristic | Fixed-recipe card scores, `one_drop` curve check, one to five lands, one playable card, `count_first` bottoms, and no required-piece or minimum-color rule. Depth greater than zero uses lookahead bottoming over the known shuffled library. Strong score examples are Ethereal Armor +0.447 and Path to Exile -0.275. Plains-only kept hands produced several overnight outliers; no exhaustive mulligan profile has been trained. |
| `Name`, `Certificate` | `ModernAurasProvider` | Routing and optimization stance | `Name` identifies this provider. Its certificate is `NotAssessed`, so no combat-only or no-haste certificate is claimed. |
| `KeepFloor` | `ModernAurasProvider` | Correctness shortcut / forced mulligan | At seven or six cards, a hand without Bogle, Scout, or Silhana is rejected; five-card hands use the profile. This can reject a hand that would draw an attacker promptly. The paired 400-game A/B showed a modest gain, with both gains and losses. |
| `ConsiderFetchHold` | `ModernAurasProvider` | Pruning | The autonomous search branches on holding/cracking a fetch only on turn one with Bogle or Scout in hand. A later held-fetch line can be missed. The narrowed rule recovered the exact oracle T4 line and passed the 20-game full-search comparison and same-run cost gate. |
| `LandSearchFetchPickOrder` | `ModernAurasProvider` | Ordering with a first-pick consequence | Temple Garden moves first and summoning-sick Dryad Arbor last among legal fetch targets. The generic autonomous on-play fetch path can take the first-ranked target, so another target's line can be missed there; human play retains the full target menu. |
| `HasAnyDigSource`, `ShouldConsiderDig`, `SelectDigSource`, `DigDecisionSearched` | `ModernAurasProvider`, delegated to `AurasProvider` | Default/horizon heuristic plus searched decision | Horizon Canopy sacrifice-draw is offered when four lands are in play or, from two lands, when no affordable nonland is in hand. `DigDecisionSearched=true` exposes dig and no-dig at the committed search decision. The default/horizon test can misjudge the value of drawing versus keeping a land. |
| `CleanupDiscardCandidates`, `CleanupDiscardShedStable` | `ModernAurasProvider` | Pruning / user-approved cleanup | Keep one hexproof attacker across board and hand, at most three lands, and at least three Auras; Path sheds first and useful surplus Auras outlast spare attackers/lands. The default returns one discard candidate and re-ranks after each shed, so a better discarded card can be omitted. `MTG_MODERN_AURAS_BUCKET_DISCARD=0` restores generic; the full-ranking fan is evidence-only. Five focused searched states chose an optimal discard; natural 100-game A/B outcomes tied. |
| No-win horizon tie-break | `DecisionProvider::GradesNoWinLeaf` | Global valuation heuristic | Default-on opponent-life grading can favor immediate damage over setup when no line wins within the horizon. The 400-pair quick check found zero changed games; the eight-block follow-up remains in progress. |
| Human-play choice surface | `audit_viewer_decisions.py`, card data | Viewer decision | Aura host, fetch target/hold, Path target/own basic search, land entry, and Canopy sacrifice are surfaced. Keen Sense's optional draw is automatically taken while the library is nonempty, as the user approved; this decline choice is not surfaced. The passive opponent's optional Path basic search is resolved automatically. Modern Auras does not use Colossus Hammer's opponent-target Path refusal, so the search may cast Path on an inert opposing body. |
| Mainboard-only scope | `Modern Auras.cod`, deck loader | Deck scope | The 15 sideboard cards are unreachable in this goldfish; their text and choices do not enter the result. |

The following appendix preserves every mainboard `cards.json` bracket note verbatim, including existing shared-card simplifications. The Path note was corrected during this audit because Keen Sense enables a second main in Modern Auras. `CardDatabase.cpp` explicitly strips `oracle_text` from card identity and the engine never reads it, so this prose-only correction does not alter the accepted play fingerprints. The offline card-field audit and static deck verifier passed after the correction. These notes disclose the card-model assumptions behind the table; unreachable sideboard entries are excluded.

### Accepted and provisional folds

- **User-approved:** Keen Sense's optional draw is automatically taken while the library is nonempty; the user approved this goldfish fold on 2026-12-12. Its viewer decline option remains absent.
- **Provisional inherited Path limits:** The passive opponent's optional basic search is a no-op; autonomous self-Path always searches while human play may decline; and instant casts are restricted to our main phases with an empty stack. Modern Auras has a post-combat main because of Keen Sense. These limits are in Path's exact bracket note below. No observed Modern Auras replay required a missing timing or search choice, but the optional self-search can change shuffle order in principle, so it is disclosed rather than claimed strictly equivalent.
- **Goldfish-inert card text:** Hexproof, blocking restrictions, trample, reach, umbra armor, and protection effects that matter only against opponent interaction are collapsed under the passive opponent. The exact per-card scope is in the notes below. No new Tier 4 `custom` card was deferred for this deck.

### Mainboard bracket notes (verbatim)

<!-- MODERN_AURAS_BRACKET_NOTES_START -->

#### Daybreak Coronet

```text
[Restriction modelled (aura_enchant_requires=another_aura). Lifelink modelled. First strike granted (aura_grants_first_strike, read by CreatureHasFirstStrike for the CR 510.4 two-step combat damage split (Combat.cpp ResolveCombatDamageTwoStep, shared by executor and rollout; 2026-10-18)): the host's damage and lifelink gain move to the first step, which changes no outcome in its deck (no life-gain watcher). Vigilance inert.]
```

#### Hyena Umbra

```text
[First strike granted (aura_grants_first_strike, read by CreatureHasFirstStrike for the CR 510.4 two-step combat damage split (Combat.cpp ResolveCombatDamageTwoStep, shared by executor and rollout; 2026-10-18)); it changes damage only through a between-step effect, of which its deck has none. Umbra armor inert vs the passive opponent.]
```

#### Ethereal Armor

```text
[Scales +1/+1 per enchantment you control (aura_scale_kind=enchantments, incl. itself). First strike granted (aura_grants_first_strike, read by CreatureHasFirstStrike for the CR 510.4 two-step combat damage split (Combat.cpp ResolveCombatDamageTwoStep, shared by executor and rollout; 2026-10-18)); nothing happens between the two damage steps in its deck that changes damage, so it changes no outcome there.]
```

#### Rancor

```text
[Trample inert; the graveyard-return is inert vs the passive opponent (no removal/combat destroys our auras, so Rancor never leaves the battlefield).]
```

#### Slippery Bogle

```text
[{G/U} hybrid modelled as {G}: the deck runs no blue source, so the U side is never payable; the parser maps the hybrid pip to its first colour (green). Hexproof is inert vs the passive goldfish opponent (no targeted removal).]
```

#### Gladecover Scout

```text
[Hexproof inert vs the passive goldfish opponent.]
```

#### Path to Exile

```text
[Removal template (damage:1 = the exile branch) + land_search_for_removal_controller. RESOLUTION, both worlds through the shared ResolveCreatureRemovalAt: exile the target; whatever was attached to it falls off (CR 301.5c / 303.4c -- the exile branch's detach fix); if WE controlled it, we search through the shared PerformLandSearch (one basic onto the battlefield tapped, then shuffle; the land drop is untouched). A target that left before the cast -> the spell is not cast (CR 601.2c), in both worlds. THE TARGET IS SEARCHED: one cast variant per own-creature identity class (enchant_target; RemovalSelfTargetFoldKey -- every per-permanent field, the attached Equipment / Auras by content, attack eligibility), the k-th Path in hand naming the k-th class member so two Paths can exile two copies; the basic rides land_search_pins (Plains vs Mountain). Shroud blocks our own targets, hexproof does not. The opponent-target cast is one variant (which spawn is inert), refused by the ColossusHammer provider (OffersRemovalCast: no effect in this goldfish -- spawns never attack or block, nothing here pays off on a cast or reads the opponent's board; MTG_UNPRUNE=uacast re-opens it). Horizon playouts and the d0 runner never self-Path (eval 0); the search weighs it inside its window. HUMAN PLAY: one cast; the target board click offers both sides (default = the plan's target, else your lowest-power creature); exiling your own creature then asks tutor_etb (-1 declines: no land, no shuffle -- ruling). PROVISIONAL deferrals: (1) the opponent's 'may search' is a no-op -- the passive opponent has no library unless the deck reaches it (opponentdeck::Deal), never taps a land, and no card here reads its lands; (2) instant timing -- casts are limited to our main phases with an empty stack. Modern Auras opens main 2 because Keen Sense can draw during combat, and Path can be cast there; combat and opponent-turn priority windows remain omitted as a provisional passive-opponent goldfish simplification; (3) the autonomous search always searches -- 'may' collapsed by dominance (a tapped basic is never worse; the land_search_optional precedent); the human may decline.]
```

#### Silhana Ledgewalker

```text
[The blocking restriction is inert against the passive goldfish opponent, which never blocks. Hexproof is inert against its spells and abilities because it casts none.]
```

#### Keen Sense

```text
[Enchant creature is a searched Aura target on our creatures and a human-selectable target on either side; opponent hosts are omitted from the autonomous goldfish search because they never attack or block. aura_damage_trigger_draw fires once per damage event by its host, including combat damage. The user approved the Curiosity choice fold for goldfish play (2026-12-12): draw if the library is nonempty; decline otherwise. This automatic choice is not surfaced in the viewer.]
```

#### Spirit Mantle

```text
[Protection inert vs the passive opponent (nothing blocks or targets our creature).]
```

#### Spider Umbra

```text
[Reach + umbra armor inert.]
```

#### Unflinching Courage

```text
[+2/+2 modelled (aura_power_bonus/aura_tough_bonus via AuraBonusFor; toughness stored, inert vs the passive opponent). Lifelink modelled (aura_grants_lifelink -> CreatureHasLifelink; our life total is not read by any card in this deck, so it is faithful but outcome-inert). Trample inert: the goldfish opponent never blocks, so all combat damage reaches the player regardless (precedent Rancor / Armadillo Cloak / Audacity).]
```

#### Dryad Arbor

```text
[The land drop and Forest fetch are selected through the shared land paths. mana_dork gates its tap ability on CanTapNow, so a newly controlled Dryad Arbor cannot tap without haste.]
```

#### Wooded Foothills

```text
[REAL battlefield fetchland: its entry and searched activation are separate decisions; the activation pays 1 life and sacrifices this land as costs, then searches Mountain or Forest and shuffles. It cannot tap for mana. Instant-speed activation is collapsed to our searched main-phase activation slots. Keeps a W/B/R/G `produces` ONLY so a copy in HAND counts as a flexible colour source for fixing heuristics (its pre-2026-11-06 legacy hint; its Mountain/Forest-typed targets reach those colours via duals); a fetchland on the battlefield has no mana ability (EffectiveProducesFor). Restored 2026-11-22 with Windswept Heath (docs/design/heath-produces-2026-11-22.md).]
```

#### Windswept Heath

```text
[REAL battlefield fetchland (Boars I1, 2026-11-13; the Wooded Foothills / Arid Mesa shape): its entry and searched activation are separate decisions; the activation pays 1 life and sacrifices this land as costs, then searches Forest or Plains (by CURRENT subtype, so a Stomping Ground or a basic Forest qualifies) and shuffles. It cannot tap for mana. Instant-speed activation is collapsed to our searched main-phase activation slots. Keeps a W/B/R/G `produces` ONLY so a copy in HAND counts as a flexible colour source for fixing heuristics (the Scalding Tarn / Misty Rainforest shape; its Forest/Plains-typed targets reach those colours via duals); a fetchland on the battlefield has no mana ability (EffectiveProducesFor). 2026-11-22: Boars I1 had moved the hint to a separate hand_fixing_produces key that only Creature Giving's cleanup-discard cover read, so every other land-drop / fixing reader saw a Heath in hand as colourless and held it behind a dual or basic (Five Colour d0, Anti-Lifegain, Creature Giving regressions; docs/design/heath-produces-2026-11-22.md).]
```

#### Spirit Link

```text
[Grants no P/T or lifelink. Each Aura has a separate life-gain trigger, so copies stack with each other and with lifelink. Combat damage is modelled; noncombat damage by an enchanted creature is unreachable in Modern Auras. The Aura still counts for scaling / Kor / restrictions.]
```

<!-- MODERN_AURAS_BRACKET_NOTES_END -->

## Resource recovery and audits

The initial `./build.sh` at `nproc=12` exhausted memory and restarted the container. A 4-job restart reached <1 GiB free during large C++ compilations; a 2-job restart still grew to ~8.6 GiB used. Serial `-O3` builds provided a safe continuation. The opt-in `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=4 ./build.sh` then compiled the two largest Release objects serially and the remaining objects at four jobs. The final staged build (`e7a31fec`) also completed under concurrent cost and leaf runs, with its largest compiler around 3.9 GiB RSS, more than 2.8 GiB available at the parallel-phase peak, and swap stable around 210 MiB. `bash -n build.sh test/regression_cases.sh`, `git diff --check`, and a subsequent no-op staged rebuild passed. It preserves the existing optimization level and keeps the ordinary build path unchanged. The three-card Scryfall field snapshot was updated; the full offline `audit_card_fields.py` passed with 1021 cards checked and no mismatches.
- Full live Scryfall cost audit: PASS, all 805 costed entries compared; no mismatches.
- Dryad Arbor timing probe: d0 seed 810101, 20 games. Game 17 kept Dryad Arbor and Slippery Bogle, played Arbor on turn 1 without casting Bogle, then cast Bogle with {G} on turn 2. Confirms the newly played land-creature did not supply mana while summoning sick; its later tap did.
- Static `verify_deck.py --no-sweep --no-network`: coverage, card fields, viewer and viewer wiring passed. Suite membership and regression tiers failed as expected before the profile and rows exist; runtime checks skipped by this static invocation.

## Convergence loop 1 — provider misroute

A one-game batch route probe (before the profile was written) reported `provider=NivMizzetCombo`: Keen Sense's `aura_damage_trigger_draw` sets the existing broad Niv signature, and the initial Modern Auras route was below Niv's early return. Stopped the profile generator immediately; its partial card-score work is invalid and will not be used. Moved Modern Auras above Niv, preserving its empty provider and avoiding Niv-specific pruning. Rebuild and re-run route probe, then restart profile.
- Corrected one-game route probe after serial rebuild: `[play] modernauras_route ... provider=ModernAuras`. Restarted fixed-recipe baseline profile on seed 810001 with `MTG_RSS_CAP_GB=7`.

## Codex-play sweep

- commit: `71543987f` (working-tree card and engine fixes described above were rebuilt during the sweep)
- seeds: 870001–870016, one distinct game at index 0 per seed; games: 16
- flags: 0 unresolved in reachable Modern Auras play; the Spirit Link noncombat-source limitation is disclosed above

The Codex driver read the card data and replayed each `--claude-play` choice stream to a result, with one process at a time and `MTG_RSS_CAP_GB=3` after the initial build OOM. The table records the driver's win turn, not a claim of optimal play. Final `one_drop` profile search d5/b20 comparisons at index 0 won on turns `[5,5,5,5,5,5,4,7,5,4,5,5,4,4,5,5]`. Search matched every winning Codex-play line or won earlier; at 870008 the Codex line did not win by T8 while search won T7.

| Seed | Codex result | Choices / finding |
| --- | --- | --- |
| 870001 | T5 | Exposed missing Aura toughness in `LethalToughness`, fixed in loop 3. Original choice CSV was not retained. |
| 870002 | T5 | `1,0,-1,-1,1,-1,-1,9,-1,-1,10,1,-1,0,-1,49,-1`; mulligan candidate. Final-profile search won T5. |
| 870003 | T5 | `1,0,3,1,-1,-1,96,1,-1,-1,0,-1,-1,4,-1,-1,-1` |
| 870004 | T5 | `1,4,-1,-1,10,1,-1,-1,14,-1,-1,55,-1,2,-1,3,-1` |
| 870005 | T5 | `0,1,1,6,-1,-1,21,-1,-1,0,1,-1,-1,4,1,1,-1,-1,17,-1` |
| 870006 | T5 | `1,0,-1,-1,1,1,-1,-1,1,-1,-1,0,-1,-1,0,-1` |
| 870007 | T4 | `1,0,-1,-1,0,-1,-1,0,1,-1,-1,2,1,-1` |
| 870008 | No win by T8 | `1,0,-1,-1,0,-1,-1,0,-1,-1,0,-1,-1,0,-1,-1,0,-1,-1,0,0,-1,-1,0,-1`; uninformative player line. |
| 870009 | T6 | `1,0,-1,-1,2,-1,-1,0,-1,-1,2,-1,-1,0,0,-1,-1,0,-1` |
| 870010 | T4 | `0,1,0,2,-1,-1,6,-1,-1,0,1,-1,-1,0,0,-1` |
| 870011 | T5 | `1,4,1,-1,-1,15,-1,-1,3,-1,-1,0,-1,-1,0,0,-1` |
| 870012 | T5 | `0,0,1,2,3,0,-1,-1,0,-1,-1,0,-1,-1,0,-1,0,-1,6,-1` |
| 870013 | T4 | `1,0,-1,-1,7,-1,-1,2,-1,-1,3,-1` |
| 870014 | T4 | `1,2,-1,-1,9,-1,-1,43,-1,-1,2,-1` |
| 870015 | T5 | `1,0,1,-1,-1,0,-1,-1,25,-1,-1,3,-1,-1,3,-1`; exposed missing Spirit Link trigger, fixed in loop 4 and replayed. |
| 870016 | T5 | `1,2,-1,-1,10,-1,-1,22,-1,-1,32,-1,-1,0,-1` |

## Buckets also choose the bottoms (USER 2027-01-02)

USER approved the 2026-12-12 discard buckets, unchanged, for London bottoms before a keep table
(`MTG_MODERN_AURAS_BUCKET_BOTTOM`, default ON; `=0` restores trial games). Against trial games on 150 fresh mulligan hands,
1v1 and 2HG, draws hidden: -0.050 turns (se 0.031), 24 faster and 14 slower; CPU per mulligan game 34 -> 2.7 s.
