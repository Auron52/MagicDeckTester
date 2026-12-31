# Cipher deck analysis ledger

- Objective: analyze `decks/Cipher/Cipher.cod` (`.claude/skills/analyze-deck.md`, all stages). Mulligan profile and value leaf are not part of it.
- Tree: worktree `.claude/worktrees/cipher`, branch `cipher-analysis` (off `phase-1-2-deck-analyzer`). Scratch: `logs/cipher/`.
- Deck (61 cards, as saved in the file): 4 Hidden Strings, 4 Stolen Identity, 4 Hands of Binding, 4 Last Thoughts, 4 Invisible Stalker, 4 Silhana Ledgewalker, 1 Venomthrope, 4 Sentinel Tower, 4 Aetherflux Reservoir, 4 Ponder, 4 Wild Growth, 3 Island, 1 Forest, 4 Simic Growth Chamber, 2 Breeding Pool, 4 Botanical Sanctum, 4 Misty Rainforest, 2 Scalding Tarn.
- New cards (8): Hidden Strings, Stolen Identity, Hands of Binding, Last Thoughts, Invisible Stalker, Venomthrope, Sentinel Tower, Aetherflux Reservoir.

## Design

- **Encode:** `GameState::cipher_links` (exiled card, host creature number), folded into every state key through `CipherKey()`. `EncodeCipherCard` runs at the zone move in both worlds (Last Thoughts: before its draw breakpoint).
- **Copies:** `FireCombatDamageCipher` (both combat paths) really casts a copy of each card encoded on a connecting creature. Copy makers resolve first.
- **Stolen Identity's target is searched:** one cast variant per target from hand, and the combat-time pin (`Plan::combat_dig_choice`, a rank into `CopyTokenCandidates`) for encoded copies.
- **Cast triggers:** Tower and Reservoir in `FireOnCastTriggers`. `GameState::is_casts_this_turn` counts instants and sorceries, tracked only for decks with this shell.
- **Second main:** only on turns an encoded Hidden Strings can attack, or an encoded Last Thoughts drew a card that is playable now (a land with the drop unused, or a spell with mana left) (USER 2026-12-24; `MTG_CIPHER_M2_PER_TURN`, default on; =0 plays it every turn). `UntapSecondMainLive`'s cipher clause.
- **Provider:** `CipherProvider`, routed on `cipher` or Tower's param, above EldraziFlicker.

## To disclose (Stage 6a)

- Reservoir's 50-life ability fires by itself the moment it wins; it is never offered otherwise.
- Tower damage always goes to the opponent's face.
- Encode always happens, on a creature that can attack this turn when there is one. Copies are always cast.
- Hidden Strings untaps the two highest-yield lands (a human picks any two permanents).
- Copy targets: Tower or Reservoir (searched); a creature (the largest, either side) when no artifact is in play, or when we control no creature to encode on (USER 2026-12-24; `MTG_CIPHER_COPY_ARTIFACTS`, default on). Open: offering an opposing 4+ power creature with an artifact out (`MTG_CIPHER_COPY_BIG`, off), being measured on the 6/6 and 4/4 boards.
- Inert: hexproof, unblockable, flying, deathtouch.
- Hands of Binding is castable in most games. The simulator gives the opponent creatures in 8 of every 10 games (`GoldFishRunner::PopulateOpponentSpawns`), and the search casts it (seed 910010, game index 2). The tap and freeze do nothing here, because those creatures never attack or block; its value is as a cipher body and a Tower / Reservoir trigger. In the 2 of 10 games with no opposing creature it cannot be cast. (An earlier note, from the rules review, called it dead in every game. That was wrong.)
- Cast order (`MTG_CIPHER_ORDER`, default on): Aetherflux Reservoir, Wild Growth, Invisible Stalker, Silhana Ledgewalker, Sentinel Tower, Stolen Identity, Hidden Strings, Ponder, Last Thoughts, Hands of Binding. Reservoir ahead of Wild Growth when both are affordable, Wild Growth first when its mana is needed, is the USER's (2026-12-24). The whole order is APPROVED by the USER (2026-12-24), with the land drop before the casts. Hidden Strings moves ahead when its untap pays for an earlier card. The USER confirmed that option (2026-12-24). Wild Growth's early move first worked only beside Hidden Strings; fixed with `RampAuraAfterPayoffDomain`.
- A fourth Stolen Identity copy resolving in one combat took the provider's first target (`kCombatDigMaxOrdinals` = 3). A four-ordinal fix is staged on `wip/cipher-ordinal-followup-20261231` pending verification.

## Known gaps no card in this list can reach

- An encoded creature that leaves and is recast before the next encode keeps its old link (`PruneCipherLinks` runs only when encoding).
- A non-draw cipher card cast from the graveyard resolves its effect in the executor but not in the rollout.

## Claude-play sweep

- commit: `51610e525` play code (binary frozen as `build/Release/mtg.sweep`); fixes in the commit after it
- seeds: 910001..910016 (one game each, several opponent boards), d5 b20
- games: 16
- driver: four Opus agents, four games each
- flags: 0 unresolved
  - RESOLVED: "Growth Chamber, Hidden Strings untapping it, Sentinel Tower" was never listed at any budget, because a bounce land's casts were enumerated on the board without it. `add_karoo_first_untap_plans` adds those lines. Pinned by three `cipher_strings_*_new_chamber*` scenarios.
  - RESOLVED: the opponent's untap step ignored the Hands of Binding freeze (no win turn depends on it). Unit test added.
  - RESOLVED (human play): a held fetchland was tapped for mana to fund Hidden Strings. Unit test added.
  - RESOLVED (viewer): the Stolen Identity prompt defaulted to the first permanent, not the provider's pick.
- Known, not fixed: after a held, enchanted fetchland is cracked, Wild Growth stays on the board unattached until combat (human play only, cosmetic). Copy prompts still appear once the opponent is dead, and a card drawn by a combat copy is missing from the "drew" list.
- Uncertain: on 910007 a plan "Island, Ledgewalker, Wild Growth" lost Wild Growth because Ledgewalker's payment used the green; a sibling plan reaches the same board.

All 16 games won. 13 matched the search's win turn, 2 were a turn slower (910001, 910003) and 1 a turn faster (910014 game index 3, turn 4 against 5: the missing Growth Chamber lines). Not exercised: four or more Stolen Identity copies in one combat, an encoded creature leaving play, declining to encode.

## Cleanup-discard proposal (NOT implemented; needs the user's approval)

Evidence (400 games, d3 b10, `logs/discard_analysis/Cipher/`): 53 cleanup discards. The generic rule (highest mana value first) was optimal in 49, and 15 of the 53 were ties across the whole hand. Mean regret 0.0755 turns per discard, so about 0.01 turns per game at most. The four misses hinge on unseen draws (in one, two copies of Last Thoughts score differently). No measurable gain is on offer; a bucket rule would have to be non-inferior.

Proposed keep quotas, filled in this order, counting the battlefield first:
1. Mana: lands up to four, blue and green covered; Growth Chamber counts only with another land; one Wild Growth.
2. Carrier: one evasive creature (Invisible Stalker, then Silhana Ledgewalker), a second if there is room. Venomthrope last.
3. Payoff: one Sentinel Tower or Aetherflux Reservoir.
4. Cipher spells: two, in the order Hidden Strings, Last Thoughts, Stolen Identity, Hands of Binding.
5. Ponder.

Shed from the overflow, first to go: Hands of Binding, a second payoff, extra Stolen Identity, lands past four, then the rest from the bottom of the list. Doubt: a hand with Stolen Identity already castable may want it above Last Thoughts, since copying a Tower is the faster kill.

## Status

Checkpoint 2026-12-24. Worktree `.claude/worktrees/cipher`, branch `cipher-analysis`, local commits only (not pushed).

**Done**
- Code, data, provider, viewer prompts, unit tests. Rebuilt binary: 26 unit cases pass; coverage has no gaps.
- 40-game trial on the first build: average win turn 5.775 at d3 and d5 (before the cast-order fix below).
- Independent rules review (2026-12-24): Tower, Reservoir and cipher rules correct; cast order was wrong. Payoffs were never tried ahead of a sorcery when hand order said otherwise. Fixed in `CastOrderRank`, `MayPrecedeCantrip` and `UntapSorceryOrderDomain`, pinned by `test/scenarios/cipher_*.json` (seven of eight fail on the old binary).
- Regression rows added to all three tiers; no GT yet, unbudgeted backstop rows still to screen.

**Verified on the fixed binary (2026-12-24 11:02 UTC)**
- 70 of 70 unit cases (`cipher-unit`: cipher, mana payment, pirates provider) and all eight `cipher_*` scenarios pass.

**Rebased build (2026-12-24 16:47 UTC; base d462dbb24)**
- 77 of 77 unit cases and all 11 `cipher_*` scenarios pass. Tier binary frozen as `build/Release/mtg.tier`.
- Baseline profile regenerated on it (sha1 93117f4e).
- Sweep-fix A/B, d5 b20, 160 games (seeds 910001..910160, paired, `logs/cipher/ab.py`): average win turn 5.4875 -> 5.45625; 5 games a turn faster, 0 slower, 13 with changed play. Seed 910011 game 3 (the missed turn-4 kill the sweep found) is recovered.

**Tiers**
- Smoke and regression run and accepted (2026-12-24 18:02 UTC): d5 b20 regression 5.28 / 5.44, 2HG 5.68 / 5.44; all 1,153 references replay; `check_gt_logs.py` clean.
- Overnight entry set run and accepted (2026-12-24 21:09 UTC): d5 b20 5.53 over 1,200 games (13 unwon), d3 b10 5.57 over 1,600 (20 unwon), d0 7.34, 2HG 5.57. Makespan 3 h 5 min. All three tiers now have ground truth.
- Unwon d5 overnight games (13): 2 Chamber-only hands, about 4 short of land after mulligans, the rest with no payoff or creature in time. No play bug seen.
- REBASED 2026-12-24 21:15 UTC onto a995b08f1 (line payer default ON, `pay_ledger` deleted). The accepted GT predates that payer: re-check smoke and regression; leave the overnight rows to the next periodic run.
- Running: `logs/cipher/build6.sh` (result `build6.out`): Release build, unit cases + 11 scenarios, `suite_gate.py --cost` (also replays Cipher's and Hinata's regression rows), pooled nonconv / fd-diverge harness with d5 b20 vs b200, `leaf_tiebreak_check.py`. Output in `logs/cipher/verify/`.
- Backstop blocks: the budget-0 tail is very heavy (d5 games of 5-20 minutes, nine at the 2,000,000-unit cap in the wide screen), so the rows are two-game blocks: 30017 (regression), 30057 d3 and 30021 d5 (overnight).
- Viewer-decision audit over 24 games: PASS. `provider_audit.py --check` fails only on other decks; it does not name Cipher.
- Discard evidence run done: see the proposal below.

**Finding: hands whose only lands are Growth Chambers are kept**
- Regression d5 seed 2002 game 18 never wins: its opening hand held two Growth Chambers and no other land, and a lone Chamber can only return itself, so nothing was cast until turn 6. The rules are modelled correctly; the default keep rule counts a bounce land as a land. About 5.2% of seven-card hands are like this.
- Known shared behaviour (Critter Lifegain records the same with Selesnya Basilica). A keep table learns it. Mulligan policy is the user's: not changed, to be reported.

**Cost check**
- d3 b10 games average about 58 CPU-s, up to 444 s (seed 910204, game index 4). The turn census puts that game at 82 decisions with fewer than five candidates per list: it mulliganed to five, and each candidate bottom is played out as a full game. No branching defect found; a keep table would remove most of that cost.

**Side task: Firebreathing CI repair (closed 2026-12-24)**
- Another session landed the same two fixes first (d462dbb24, a superset of ours), so `wip/firebreathing-ci-repair-rebased` (885e62ab1) is redundant and was not landed. Only its "mana pays before life" unit check is kept, on this branch.
- The primary checkout still holds Codex's uncommitted pause entry in `analysis-Firebreathing.md` and local commits: do not discard them. No Firebreathing mulligan profile.

**Fetch-hold review**
- Misty Rainforest and Scalding Tarn are cracked on play: the root default (`ConsiderFetchHold` false, USER 2026-11-14: "We shouldn't fetch hold for the decks. Only very specific decks care about the hold.").
- No landfall or graveyard payoff here. The one state where holding could help is keeping Ponder's top cards from being shuffled away; the search can already keep the land in hand for that, at the cost of that land drop. Not measured. The viewer still offers the hold for Misty Rainforest.

**List change (USER 2026-12-24): 61 -> 60, the single Venomthrope is out** ("half-baked potential modification state ... leave it without that card for now"). Every Cipher number, the baseline profile and all accepted Cipher rows above are for the 61-card list and are superseded. The card stays implemented.

**USER rulings measured on the 60-card list** (d5 b20, 160 paired games, seeds 950001+; `logs/cipher/staged.out`, `ab7.py`)
- Old rules 5.581; approved cast order 5.588 (0 faster / 1 slower); per-turn second main 5.525 (11 / 2, ~21% less wall); artifact copies 5.531 (0 / 1).
- The four slower games are explained: three are equal or recovered at 10x budget; seed 950142 gi 1 diverges at the turn-1 Ponder (a guess past the horizon; its faster line uses no second main).
- Opposing 6/6 or 4/4 with an artifact out (`MTG_CIPHER_COPY_BIG`): 120 games, 5.408 both ways, 1 changed play. Lever deleted (2026-12-25).
- Discard analysis: STATUS_QUO_OK (43 of 46 decisions optimal in 400 games). Keep the current rule unless the USER objects.
- New baseline profile committed (f2aaed9de). 81 of 81 unit cases, 13 of 13 boards.

**Next, in order** (2026-12-25 05:00 UTC)
1. DONE: cost gate PASS, 57.0 s a game = 0.77x Hinata in the same run (60-card list, pre-rebase binary). Stages 08 (nonconv / fd-diverge) and 09 (leaf tie-break) run on the rebased binary.
2. Rebase DONE (onto 461e7e8bc, HEAD 07e415108; pre-rebase tip = branch `cipher-prerebase`). Chain queued: `logs/cipher/final/run.sh` -> `chain.out` (build + 81 unit cases + 13 boards, nonconv / fd-diverge, leaf tie-break, smoke, regression, overnight; CHAIN_DONE or CHAIN_STOPPED_AT_BUILD). It accepts nothing: inspect each tier, then accept.
3. All three tiers for the 60-card list (accepted Cipher rows are still the 61-card list's), accept Cipher rows only; `verify_deck.py`.
4. Push queue (at most one join per 4 h; `hold`, MTG_PGO=0 smoke), Windows CI, final report, CronDelete 0fd2398a (timer for both decks) once Panglacial Ramp is also landed.

## Checkpoint 2026-12-26 01:35 UTC: LANDING IN PROGRESS, LEASE HELD (since 2026-12-25 22:22 UTC)
- Rebased onto origin 84b7734ad (tip 3418d6bf1; old tip kept as `cipher-prerebase-1225`). Origin has since gained dfd8e7ede (CLAUDE.md only). `wip/line-payer-batch5-20261225` waits behind us. NOT PUSHED.
- Full smoke: 320 pass (all four Cipher rows match), 2 FAIL: `edf_smoke_d5_s1001` and `edf2hg_smoke_d5_s1001`, one game each (gi 2, win turn 4 unchanged, play differs).
- Likely cause (inferred, not traced): this branch's general Karoo-before-untapper plans (`add_karoo_first_untap_plans`, `KarooSlotCounts`). A scan of the suite's lists found only Cipher and Eldrazi Displacer Flicker (Azorius Chancery + Cloud of Faeries / Peregrine Drake) holding both pieces.
- Running: Cipher regression rows (`logs/cipher/land/chain.out`, LAND_CHECKS_DONE), then edf regression rows (`edf_chain.out`, EDF_DONE).
- Next: read both; trace gi 2 to confirm the cause (`test/explain_game.py` hit its own 90 s limit beside the batch; rerun on a free box). If confirmed and no searched game is slower: `bash test/regression.sh --smoke --accept --deck=edf,edf2hg`, the same for regression, `check_gt_logs.py`, commit, `git fetch` + rebase, `push_queue.py land` as its OWN command, only after reading the results. If it needs a code fix: `push_queue.py requeue`.
- Overnight rows of edf are not re-run; the periodic overnight picks them up.
- Do not run Panglacial's comparison (`panglacial-next/logs/panglacial/bottom/run.sh`) before the landing is done.

## Checkpoint 2026-12-25 13:45 UTC
- Done: all three tiers accepted for the 60-card list, `check_gt_logs.py` clean, `verify_deck.py` GATE PASS.
- Next: land through the push queue in one batch with Panglacial Ramp (rebase, Release build, scoped smoke), watch Windows CI, final report. No mulligan profile or value leaf (USER 2026-12-25).

## Checkpoint 2026-12-25 09:25 UTC
- Horizon tie-break (`GradesNoWinLeaf`), 720 paired games at play settings, unwon scored 9: off 5.4444 / 5.5167, on 5.4389 / 5.5083 (seeds 1000000 / 1100000), a net 5 turns saved. **Keep the default.** Only aggregates were kept for the "on" arm, so the count of changed games is unknown and the sign is weak; it shows no harm.
- Harness on the rebased binary: nonconv 0, fd-diverge 0. Running: smoke, regression, overnight for `cipher,cipher2hg` (`logs/cipher/final/chain.out`; nothing is accepted automatically).
- Next: inspect, accept the Cipher rows, `check_gt_logs.py`, `verify_deck.py`, land.

## Viewer rejection: missing Hands of Binding target — 2026-12-30

USER artifact `logs/play/rejections/Cipher_cod_s2_gi1_t5.json` attempts `cast=Hands of Binding` at decision17/T5 pre-main with only opposing lands. Exact replay on previous enginebf086e reproduced `legal_not_enumerated`. The omission from enumeration was correct: the spell needs a target creature an opponent controls (CR601.2c). CheckLine's payment-only fallback had mistaken a payable bill for a legal cast.

The fallback now uses the existing shared target-availability check. A solitary cast without a legal opposing creature reports `illegal` with `failed_action=cast=Hands of Binding` and the actual missing-target reason. An unenumerated compound line with no current target reports `unsupported` when earlier actions could supply one; the payment-only walk cannot certify those effects. Enumeration, cast order and autonomous play are unchanged. Pre-taps are evaluated on their actual copied board; a land queued after the spell does not enable it.

Official optimized build and unit rebuild passed. Actual verification `build/scratch/codex-root-restart-20261230/W9-cipher-validation/VERIFY-DONE.json`, completed11:56:29UTC: 16focused cases/478assertions plus four human cases/309assertions; all15Cipher scenarios; exact before/after saved-artifact replay with identical complete decision board/menu and corrected verdict; Hidden Strings accepted. Tests include own-creature-only, opposing lands, hexproof opponent, already-tapped legal opponent, Orchard pre-tap positive, land-before/after negatives, and no mutation of the caller's board. StrictCipher+Cantrips:11references/664steps, zero drift/enum gaps/fallbacks. Cipher validate-line:7accept/3choose/zero regressions. ActualCipher client and linebuild checks passed. Native build88917 actual0/cdcbd5; unit75796 actual0/26f8fd; verification20359 actual0/56bd30, all CLOSED. EngineSHA256c680e8dd4ce263c6c6691b171731ab50f903dd075802510d2868ac90f2ab2ed4; unit73e921e34341deee8a0d5b4e299aa6d825d509934457c2eb381f6177fd2b345c. Independent conditional source review35032a68c753b9c2e0d1c01b30575b122c070b78e70f2ca9b4c270de47728e3d found no concrete blocker; requested edge-case tests were added and passed.

No live viewer restart/reload or active game engine-pin replacement. The current game keeps its original engine for deterministic replay; new games use the corrected engine.

## Codex follow-up — 2026-12-31

The current shipped deck has four Stolen Identity cards, and its evasive hosts can carry all four links across turns. Four copy triggers on one connecting host are therefore reachable. The combat pin has four low nibbles (bits 0–15), but `kCombatDigMaxOrdinals` was three, so the fourth trigger used the provider's first target. The follow-up branch stages a four-ordinal correction and a fixture that requires both the fourth search variant and the fourth target's effect. Build and decision verification are pending; this is not yet accepted or landed.

The two other historic model limits remain unreachable in the current 60-card goldfish list: it has no way to remove and recast an encoded host, and no way to cast a non-draw cipher spell from the graveyard. The list was checked from `decks/Cipher/Cipher.cod`. These are recorded engine limits, not current Cipher deck blockers.

The old 2026-12-26 landing checkpoint is superseded. The branch contains accepted 60-card Cipher smoke/regression rows (`1fb45325d`), overnight rows (`9216e9d68`), and deck-gate receipt (`9822d88b8`). Current `test/gt_logs/` contains Cipher and Cipher2HG rows for all three tiers. Preserve the USER's no mulligan profile/value leaf instruction for Cipher.
