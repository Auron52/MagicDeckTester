# CMC Burn analysis ledger

## Scope and CPU limit

Deck: `decks/CMC Burn/CMC Burn.cod` (60 cards). The user requested a maximum of six threads for CPU work to leave capacity for the other container. Use `taskset -c 0-5`, `MTG_BUILD_JOBS=6`, and `THREADS=6` for builds and batches. This explicit cap supersedes the repository default of `nproc` (24 on this container at the start of analysis).

## Coverage and implementation

The initial coverage check found 11 missing cards. Oracle text and printed costs were fetched from Scryfall on 2026-12-09. The existing Zagoth Triome, convoke, cycling, and tapped-land code paths cover the following additions:

| Card | Status | Viewer decisions |
|---|---|---|
| Autochthon Wurm | Full coverage | Existing convoke casting route; trample has no choice |
| Ziatora's Proving Ground | Full coverage | Existing land play, mana and cycling routes |
| Savai Triome | Full coverage | Existing land play, mana and cycling routes |
| Raugrin Triome | Full coverage | Existing land play, mana and cycling routes |
| Blast of Genius | Full coverage | Existing any-target burn chooser and searched post-draw discard chooser |
| Draco | Full coverage | Existing human upkeep pay-or-sacrifice chooser |
| Kaboom! | Full coverage | Viewer chooses each card in the bottom order in sequence; autonomous play uses reveal order |
| Krosan Verge | Full coverage | Existing searched activation and tutor_etb viewer prompts, with the second find constrained by the first |
| Earthquake Dragon | Full coverage | Graveyard return uses an ability plan variant per land sacrifice |
| Calibrated Blast | Full coverage | Existing any-target burn chooser and flashback cast route; reveal order has no choice |
| Shadow of Mortality | Full coverage | Ordinary creature cast; no card-specific choice |

Important source correction: Autochthon Wurm costs `{10}{G}{G}{G}{W}{W}` and has mana value 15; an early unverified research draft said 13.

`CmcBurnProvider` now has a card-param signature across Calibrated Blast, Blast of Genius, and Shadow of Mortality. It searches the fixed-burn target axis so Kaboom! can choose the opponent, our own player (which can discount Shadow of Mortality), or both with opponent-first resolution. Routing audit and the full deck verifier passed. Kaboom!'s autonomous bottom order uses reveal order, with no ordering search axis; the human viewer can choose every card. A zero-target cast is pruned as inert for this deck.

Scalding Tarn uses the provider's default fetch timing: autonomous play cracks it on play, while human play and the unpruned audit can hold it. This deck has no landfall trigger that gains from waiting; an earlier life payment can also reduce Shadow of Mortality's generic cast cost. The search still chooses the fetched land and its entry mode.

## Verification

Coverage is full for all 24 deck cards. The card-field audit checked 1,000 referenced cards and the independent Scryfall mana-cost audit checked 785 costed cards, with zero hard mismatches. A pinned six-job Release build passed. The final analyzer run scored 1,000 games at depth 5 and wrote 24 card scores; its cost diagnostic was `NO_COST_INTERACTIONS`. The 400-game discard evidence pass recommended `STATUS_QUO_OK`. The provider routing audit selected `CmcBurn` and passed. The reference safety scan passed across 123 checkouts/worktrees.

The first profile's `curve_check: two_drop` rejected every seven- and six-card hand because all nonlands in this deck have printed mana value at least 3. Seed 2028 game 26 lost after that forced mulligan, while keeping the original seven won on turn 5. The baseline now uses `curve_check: none`. On 200 paired fresh depth-5 games, setting `min_playable: 1` improved the mean win turn from 4.90 to 4.47 (71 faster, 31 slower changed games), so the profile uses that setting. It does not contain an exhaustive mulligan table.

The final pooled regression cost gate measured CMC Burn at 8,921.497 core-ms per searched game against Hinata at 11,199.047 in the same run: 0.80× the pinned reference, below the 3× limit. CMC Burn's five regression keys are accepted with averages 5.8970 (depth 0), 4.5867 (depth 3), 4.5733 and 4.5067 (depth 5), and 4.7800 (two headed giant depth 5). The ground-truth diff changed only those keys and the normal header.

The first full verifier found 17 forward-divergence lines, all caused by Calibrated Blast's flashback cast missing its target on the real stack. A reproduced game predicted turn 6 but resolved turn 8; after the fix it wins on turn 6. Repeating the verifier's 120-game depth-5 forward arm and 120-game depth-3 nonconvergence arm found zero flags. The viewer audit had no hard missing decisions; targeted replays confirmed Blast of Genius's `target` and `discard` prompts and Kaboom!'s `bottom_order` prompt. The generic legend-rule human chooser is covered in source, although the Emrakul choice did not occur in the guided seed sweep. The play-invariant driver now recognizes `bottom_order`.

Smoke passed and its four new keys were accepted: averages 5.7850 (depth 0), 4.5200 (depth 3), 4.4500 (depth 5), and 4.6400 (two headed giant depth 5). Overnight passed all 16 new keys after 11,200 games and the full 4,569-case unit gate. The four overnight depth-5 averages were 4.5733, 4.4067, 4.3933, and 4.3700; the four two headed giant averages were 4.7000, 4.7000, 4.8400, and 4.6300. The 1,200 same-seed games at depths 3 and 5 had identical win turns, though 48 play digests differed. All overnight keys were accepted. The final deck verifier passed coverage, Scryfall cost and field audits, all three GT tiers, viewer and nine decision types, both 120-game mismatch arms with zero flags, and eight guided games with 184 deterministic legal decisions. The leaf tie-break A/B changed zero of 400 paired games in the quick check and zero of 800 more paired games across eight fresh seed blocks, so the engine default remains in force.

## Codex-play sweep

- commit: `d9b8bdd20f86a332c1bc1854f1dae1661da1b499`
- seeds: 92001-92015 games: 15
- flags: 0 unresolved

Each game used a same-seed depth-5, 200 ms search benchmark and one stateless Codex-play run, with CPU work pinned to one core per agent. The observed benchmark/Codex win turns were 92001 4/5, 92002 5/5, 92003 4/7, 92004 5/5, 92005 5/5, 92006 9/7, 92007 4/4, 92008 5/5, 92009 9/9, 92010 4/4, 92011 4/4, 92012 5/6, 92013 6/7, 92014 5/6, and 92015 5/8. All observed legal options and state changes matched the card definitions. A 12-turn rerun confirms the seed 92006 benchmark's turn-9 win; the default eight-turn cap also reports a numeric 9 for an unwon game, so the cap must be specified for this comparison.

Seed 92006 is one search decision improvement candidate: Codex-play chose both players as Kaboom! targets on turn 5, dealing 15 to each. The resulting life difference made Shadow of Mortality cost `{B}{B}` on turn 6 and its attack won on turn 7. The search used Kaboom! on turn 6 against only the opponent, then won with creatures on turn 9. Both target choices are legal and the dual-target line resolved correctly. The provider exposes both targets to search; this isolated win-turn gap does not indicate a missing action or engine state error.

## Assumptions and limits

The benchmark uses the simulator's passive goldfish opponent. The generated baseline uses rule-based mulligan and bottom decisions; exhaustive mulligan-table generation and a learned value leaf are separate later workflows. The generic legend-rule chooser is implemented but its Emrakul choice did not occur in the guided games. Kaboom!'s automatic bottom order is the revealed order, while its viewer still offers the rules-required order choice.

## Approved deferrals

None.
