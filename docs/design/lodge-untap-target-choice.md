# Wirewood Lodge: which Elf the untap targets (Perfect retoken DONE; the rest deferred, 2026-12-06)

Wirewood Lodge: `{G}, {T}: Untap target Elf.` The engine models it two ways (see
`enumerated-but-unplayable-activations.md` §1):

1. **The mana burst inside a payment** (`MTG_UNTAP_BURST`): untap a scaled mana dork (Priest of
   Titania, Elvish Archdruid) that has already tapped, so it taps again for its full count.
2. **The trailing main-phase action** (`Action::Kind::UntapCreature`, applied after the plan's casts).
   It has ONE target, chosen automatically: the tapped Elf with the highest mana yield. There are no
   target variants.

So the target choice is fixed, not searched. What that costs, by case:

| Case | Matters in | Status |
|---|---|---|
| Untap a scaled dork so it taps for mana again | goldfish and 1v1 | covered (the burst, plus the trailing untap's highest-yield target) |
| Untap a creature so it can **attack** | goldfish and 1v1 | USER 2026-12-06: the mana engine should make sure the untapped creature can either attack or tap for mana again. A cast-order agent (wip/elves-castorder) is checking whether it already does; the result goes here. |
| Untap Imperious Perfect for a second Elf token in one turn | goldfish | **DONE 2026-12-06** (`MTG_LODGE_RETOKEN`, default ON; branch `wip/wwelves-perfectlodge`; see "Perfect retoken" below). USER 2026-12-06: *"That's a good point on the Perfect with Wirewood lodge. That is likely a case we should actually support."* |
| Untap **Wellwisher** for a second life tap | **1v1 only** | deferred until 1v1 play. USER 2026-12-06, verbatim: *"I guess for things like Wellwisher Elves we might want to have the option to untap Wellwisher, but we wouldn't need this until 1v1 play."* In a goldfish game life scores nothing (the Wellwisher life-tap fold drops the activation from autonomous search), so the option would be pure branching. |

## When picked up

- Search the untap target among the tapped Elves, instead of auto-targeting the highest yield.
  Collapse targets with identical outcomes, e.g. two tapped Llanowar Elves with the same state.
- In goldfish play, the Wellwisher target stays folded away with the life tap itself. Enable it under
  1v1 / control-mode scoring, where life is part of the evaluation.
- Pin each case with a fixture: an attack-only untap, a Perfect second token, and a Wellwisher second
  life tap (1v1).

## Perfect retoken (DONE 2026-12-06, `wip/wwelves-perfectlodge`)

**What it adds.** A second `Action::Kind::UntapCreature` variant per tap-token Elf NAME: `sac_victim_id` names the Elf
(`victim_name` its name). Applying it pays the Lodge's `untap_creature_cost`, untaps THAT Elf, and fires the Elf's own
token through `FireTapTokenActivation` (SpellEffects.h). The action's cost is the Lodge's plus the token's ({G}{G}).
`sac_victim_id == 0` is the old highest-mana-yield auto-target, unchanged. Same-name Elves fold to one variant (an
identity collapse; a TAPPED representative is preferred). It is offered when the Elf is tapped now and would be live once
untapped, or (autonomous search only) when the Elf is untapped and its own `TapForTokenPay` is offered
(`TapTokenActivationOffered`). Human play gets the tapped case only, as the plan-menu row "Wirewood Lodge: untap
Imperious Perfect, which makes a token again". No decision type changed.

* **Order:** `TurnSolver::TrailingRetokenUntap` ranks it after every other activation in its band, so after Perfect's own
  token; Kessig's forced-last rule still runs after it. The rank is shared by `TrailingRankOf`, `TrailingRunsFirst` and
  both passes' early-outs (rollout and executor).
* **Sound folds** (`SubsetLodgeRetokenDead`, gated per walk by `AnyLodgeRetoken`, so a board without a variant is
  byte-identical): two untaps on one Lodge; a retoken of an UNTAPPED Elf whose own token is not in the selection when
  nothing else could tap it. The existing dead-untap fold already prices a lone retoken correctly (cost 2).
* **Site 9:** `PlanOpensBreakpoint`'s `kActScaledDorkTokens` mark counts a retoken plan, so the second token reaches the
  same main's Priest / Archdruid taps like the first.
* **Refactor:** both worlds' plain `TapForTokenPay` branches now call `FireTapTokenActivation` (same order: live check,
  {T}, the executor's pool snapshot, pay, untap on failure, life, token, exert). The A/B below shows it byte-identical.
* **Wellwisher is excluded** (it has no tap-token ability; its second life tap stays deferred to 1v1 per the USER).
  **Immaculate Magistrate** (a `TapTargetPump` Elf in decks/Elves) is not covered: a possible follow-up of the same shape.

**Fixtures:** `wwelves_lodge_perfect_second_token_lethal` (T3 main 1, opponent at 6: token, untap, token, then 6 on T4;
wins ON, FAILS at `MTG_LODGE_RETOKEN=0` with the opponent at 2), `wwelves_lodge_perfect_retoken_offered` (menu: two
tapped Perfects fold to one retoken row next to the auto row; 0 retoken rows at =0), `wwelves_lodge_retoken_not_offered`
(negative control: sick Perfect, tapped Wellwisher and Llanowar: no retoken row on either arm). Unit tests: section 6 of
`test/unit/test_wellwisher_elves.cpp` ("Lodge retoken: ..."). Full scenario suite ON: 709/709 pass.

**A/B (ON vs =0, arms adjacent, held-out seeds std 9451001+gi / 2HG 9452001+gi; Wellwisher Elves at d5 b20, the
others at their own play setting).** The first run (5,000 games, one pooled batch) had fold (b) inert (see the
correction below); the Wellwisher blocks were re-run after the fix (`MTG_LODGE_RETOKEN` is the only difference between arms).

| Block | Games | Digests moved | Faster | Slower | Net turns |
|---|---|---|---|---|---|
| Wellwisher Elves std (fold fixed) | 1000 | 3 | 0 | 1 (gi 676, 4->5) | +1 |
| Wellwisher Elves 2HG (fold fixed) | 500 | 1 | 0 | 0 | 0 |
| Elves std / 2HG | 300 / 200 | 0 / 0 | 0 | 0 | 0 |
| Selesnya Lifegain std | 300 | 0 | 0 | 0 | 0 |
| Stompy Surprise std | 200 | 0 | 0 | 0 | 0 |

Elves, Selesnya and Stompy are byte-identical (none holds a tap-token Elf, so no variant is emitted and the folds are
never called); that also confirms the `FireTapTokenActivation` refactor. Of the four Wellwisher games that moved, the
retoken was actually PLAYED in one (2HG gi 158, same win turn). The others moved because the extra branches change
where a 20 ms budget is spent. The slower game (std gi 676) diverges on TURN 1, before a Lodge or Perfect is on the
battlefield (Joraga Warcaller instead of Taunting Elf), and RECOVERS at `--depth 8 --budget-ms 0`: ON wins on turn 4,
digest-identical to OFF. (Before the fold fix the run also had 2HG gi 23 slower, 4->5, likewise recovered at d8 b0.)
The line is rare in this list: 0 games got faster in 1,500.

**The auto-target's "yield" is not 0 for a non-source (correction).** `PermanentManaYield` returns `ManaProducedPerTap` = `max(1, produces_amount)` for ANY permanent, so Perfect and Wellwisher rank as 1, tied with a one-mana dork, and the auto-target takes the first in battlefield order. The old engine could therefore untap a tapped Perfect, but never fired its token again: the retoken variant is still what makes the second token findable. The same quirk first left fold (b) inert (it asked `PermanentManaYield > 0` for "is a mana source"); it now asks `CreatureHasManaAbility` (printed or live grant) and refuses a selection that casts a mana granter. Whether the auto-target should rank a non-source below a real dork is a separate question, not changed here.

**Found on the way, NOT fixed here (pre-existing):** a scenario resumed at `main2` of a non-final turn makes no Perfect
token at all, even when one token is the only next-turn kill (T3 main 2, opponent at 4, untapped Perfect and three
Forests, no Lodge: no win at d5 or d8, budget 0, on the pre-change binary too). From `main1` the same board wins. Either
the post-combat-main resume does not search next-turn value of an activation, or the scenario harness's main-2 entry
differs from play; it is unexamined. The lethal fixture resumes at `main1` for that reason.
