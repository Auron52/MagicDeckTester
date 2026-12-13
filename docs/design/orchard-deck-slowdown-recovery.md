# Orchard-deck slowdown recovery: Hinata and Stuffy Doll (2026-12-13)

Owner: Claude (`wip/orchard-recover-claude`). Sibling for Creature Giving: `wip/cg-orchard-claude` /
`wip/cg-orchard-chain-edit`.

## The question

The Coin Flip landing (511b8c344; GT accept a92f296d1) moved every Hinata and Stuffy Doll row slower. Most of
it was attributed to the Forbidden Orchard rules correction: the pre-Coin engine created an illegal Spirit on
Orchard entry and at every turn start; the corrected engine creates one only when an Orchard is tapped for
mana (plus the legal "last-priority" tap before our untap step, `MTG_ORCHARD_LAST_PRIORITY_TAP`).

USER: *"We should not be accepting Hinata and Stuffy being slower..."*, *"There is no logical reason for them
to be slower"*, and for these two decks *"I don't think we should see any changes like that from Stuffy or
Hinata"*. Stuffy: *"If we need the mana in main 1 we create the token then. If we don't we create it at the
beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."* Rules
point: *"magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present"*,
and *"The token should be created before we cast and pay for the costs."*

So the bar is: zero slower games. A legal tap each turn reproduces the old Spirit count by every main phase,
so any game that is slower is a hole until shown otherwise.

## Apparatus

* OLD = 8513f5506 (pre-Coin tip; Hinata/Stuffy decklists, profiles and GT identical back to 25c36677a, the
  Coin branch base). Its Release build reproduces the pre-Coin `.wins` for all 101 slower games, digests
  included. NEW = 511b8c344 (src tree a374c31cc); reproduces the landed `.wins` for the same 101, digests
  included.
* Single-game manifests: `build/scratch/claude-orchard/mkman.py` (seed = row seed + gi, `game_index` = gi,
  identical job keys to `test/regression.sh`). Whole-tier manifest for the two decks: `mktier.py` ->
  `hs_tier.json` (22 jobs, 5,245 games; verified key-for-key against the harness manifest).
* Trace tools: `tr.py` (per-phase summary), `div.py` (first draw / action divergence), `spiritcheck.py`
  (Orchards tapped in a phase vs Spirits created in it).

## The slowdown, game by game (landed GT vs pre-Coin GT)

Searched rows (d3/d5, 2HG): 30 slower games, 8 faster. d0 rows: 71 slower (Hinata 53, Stuffy 18).

| row | slower | faster |
|---|---|---|
| hinata_smoke d3 s1001 | 30, 39 | 46 |
| hinata_smoke d5 s1001 | 39 | 11, 70, 89 |
| hinata_regression d3 s2002 | 13, 26, 40, 70 | 52 |
| hinata_regression d5 s2002 | 13, 26, 29, 70, 86 | 3 |
| hinata_regression d5 s3003 | 24, 70 | 4, 110 |
| hinata2hg_regression d5 s2002 | 17, 45, 70 | - |
| stuffy_smoke d5 s1001 | 7, 27 | - |
| stuffy2hg_smoke d5 s1001 | 7 | - |
| stuffy_regression d3 s2002 | 23, 27 | - |
| stuffy_regression d5 s2002 | 23, 101 | - |
| stuffy_regression d5 s3003 | 56, 94, 148 | - |
| stuffy2hg_regression d5 s2002 | 3, 23, 73 | - |

## Mechanism 1 (general engine bug): joint-prepay Orchard taps made no Spirit -- FIXED 2f6686ff4

`spiritcheck.py` over the 101 slower games' NEW traces flagged 94 of 2,382 phases where an Orchard went
untapped -> tapped and no Spirit appeared. Example: Hinata s2002 gi70 T2, Gamble paid `{R}` from the Orchard,
no Spirit. Cause: the joint line prepay (`BatchPrepayMainCasts`, `OwedActsJointPrepay`), used by both the
executor and the rollout, pays through `TapForCostBacktrack` directly, outside `TapForCostShared`'s
Orchard-trigger accounting, so the tap's trigger was never resolved. The opponent got fewer Spirits than the
rules give, and Act / Chain Reaction / Hinata's per-target discount saw fewer creatures.

Fix (commit 2f6686ff4, `OrchardPaymentTriggerScope`, ManaPayment.h/.cpp): every payment entry point
(`TapForCostShared`, `BatchPrepayMainCasts`, `OwedActsJointPrepay`) opens a scope that records the active
player's untapped Orchards; on a successful payment each one that ended tapped and whose tap site did not
already resolve its trigger (`OrchardTapTrigger` registers it) makes its Spirit. Nested scopes defer to the
outermost; a failed or unwound payment makes none. The combo-route TapLand site and the human pre-tap site
call `OrchardTapTrigger` directly. Verified: on gi70 the T2 Spirit appears and `spiritcheck` flags 0 phases.

## Mechanism 2 (rules ordering): an Orchard tapped while paying Blasphemous Act -- folded (fix 2)

USER: *"The token should be created before we cast and pay for the costs"* ... *"(to pay the higher cost for
Blasphemous Act)"*. Act's cost counts the creatures on the battlefield and is locked at CR 601.2f, before mana
is paid; a Spirit made by an Orchard tapped during the payment (601.2g) comes too late. The search already had
the legal alternative (a plan's Orchard `BankManaTap` runs before the plan's casts, `IsOrchardPreCastTap`,
and `SubsetPayableAsExecuted` credits the discount), but a plan that cast Act without that bank tap still let
the payer tap an Orchard during payment and lose the discount.

Fix (`OrchardPreTapForCreatureCost`, ManaPayment.cpp; `MTG_ORCHARD_COST_PRETAP`, DEFAULT ON): just before
either caster pays a printed-cost `cost_less_per_creature_on_battlefield` spell (`CastSpellFromHand` and the
rollout's `apply_one`, lockstep), the payment is dry-run on a copy; the Orchards it would tap (all untapped
ones when the bill is not payable as it stands) are tapped for mana BEFORE the cast through the engine's
pre-tap pipeline, which makes the Spirit, provided the discounted bill then pays on a second copy. Soundness:
the before-tap line taps the same Orchards, makes the same Spirits and pays a cost lower or equal, so it
dominates the during-payment line; the payment route is the standing mana-payment exemption, not a choice
inside the search window. Human play keeps the human's own taps. Chain Reaction needs nothing: its X counts
the creatures at resolution, and the payment's Spirit (fix 1) resolves before it.

Instant check (USER: *"If the spells were instants it would be possible to cast in response to the
trigger"*), from `cards.json`: Stuffy's creature-count payoffs, Blasphemous Act and Chain Reaction, are both
sorceries. Hinata (`decks/Hinata/Hinata.cod` against `cards.json` `types`): the sorceries that can target a
Spirit, for Hinata's {1}-per-target discount or more targets, are Crackle with Power, Distorting Wake and
Soulfire Eruption. Its target-count instants (Icy Blast, Reality Spasm, Magma Opus) could legally be cast with
the Orchard trigger on the stack, but a Spirit made before the cast is equally legal for them, so the engine's
one "tap before the cast" route serves both. No sorcery line in either deck can count a Spirit made after it is
cast.

## Hinata's Orchard pre-tap prune -- reader gate (fix 3, a completeness fold; no measured effect)

`MTG_HINATA_ORCHARD_TAP_PRUNE` (Hinata provider, `CollectedActionAllowed`, default ON) refused every Orchard
`BankManaTap` in autonomous search (its two default-OFF exceptions aside). The pre-cast tap is the only legal
way to have a Spirit on the battlefield while a later spell's targets are chosen (CR 601.2c) or its cost is
locked (601.2f); a Spirit made by the payer is too late. So the prune can remove a legal line (Soulfire
Eruption or Crackle taking the Spirit as one more target), which the completeness rule forbids.

Fix 3 (`MTG_HINATA_ORCHARD_READER_GATE`, DEFAULT ON) replaces the blanket refusal with a sound fold: an
Orchard pre-tap is admitted while the hand holds a READER, a spell whose cost or targets can count one more
opposing creature: Hinata's per-target discount spells with a variable cap or a cap above the always-present
opposing faces, Soulfire Eruption, or a creature-count cost. Without a reader the pre-tap is dominated. When
the plan needs the Orchard's mana, the payer taps it for the same mana and the same Spirit. Otherwise the
Orchard stays untapped, and its last-priority tap makes the same Spirit before our next turn without wasting
the float. A reader drawn mid-phase is seen by the breakpoint re-solve, which collects again on the new hand.

Measured: the whole Hinata tier is byte-identical with the gate (every Hinata row digest equals fix 1's). The
admitted pre-taps never won a search in these 2,634 Hinata games (634 searched). An earlier reading had the prune as gi26's
cause, because `=0` turns gi26 from T7 into T6. That reading was wrong: the `=0` game diverges at T3 on a
pre-tap with NO reader in hand, which is exactly the dominated kind. The real difference is that game casting
Ponder on T4 instead of T3, which changes the land sequence (Izzet Boilerworks) and so the T5 mana. Ponder
timing is open to the gated search too, so gi26 is a search-order question, not a prune hole. The d8 b0
classification is below.

## The incremental chain (USER: "an incremental change to the original ... then work from there")

Arms from the Creature Giving sibling (`build/scratch/claude-cg-orchard/arms/<arm>/{mtg,cards.json}`, run with
its `run_arms.sh` over `hs_tier.json`, all 22 Hinata/Stuffy smoke+regression rows, 5,245 games):

| step | slower | faster | note |
|---|---|---|---|
| OLD (25c36677a) vs pre-Coin GT | 0 | 0 | reproduces GT |
| OLD -> MAIN (b1fec9f78: the Spirit at the start of the main phase instead of the turn start) | 0 | 0 | all 22 row digests identical |

(later steps: as the sibling's arms are built)

## After fixes 1-3: rows and d8 b0 classification (fix3 binary = 2f6686ff4 + fixes 2-3)

Rows vs pre-Coin GT / landed GT / fix3 (full table: `logs/orchard-recover/fix3_rows.txt`): Hinata d3 s2002
5.6000 / 5.6400 / 5.6267; d5 s2002 5.3933 / 5.4200 / 5.4200; d5 s3003 5.6733 / 5.6733 / 5.6667; smoke d3
5.4800 / 5.5000 / 5.5200; smoke d5 5.4000 / 5.3800 / 5.3900; 2HG d5 s2002 5.3333 / 5.3733 / 5.3467. Every
Stuffy searched row equals landed. Searched games slower than pre-Coin: Hinata 16, Stuffy 13.

d8 b0 (`ignore_play_profile`, one pooled batch over the 23 distinct slower games):

| class | games |
|---|---|
| (b) recovers at d8 b0 | Stuffy: all 13 (2HG s2002 gi3 at T7 = pre-Coin). Hinata: s2002 gi13, gi19, gi29, gi70, gi86; s3003 gi24; smoke s1001 gi22, gi30, gi39 |
| persists at d8 b0 | Hinata s2002 gi26 (T6 -> T7), Hinata2HG s2002 gi45 (T5 -> T6) |

The persisting games are under investigation (see `logs/orchard-recover/handoff.md`). Neither is yet shown to
be class (a), and neither is yet a named hole.

(further sections below are filled in as the work proceeds)
