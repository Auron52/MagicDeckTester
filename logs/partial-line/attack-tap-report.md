# Attack-tap: does the autonomous payer tap a would-be attacker for mana before combat? (2026-12-25)

Measurement only. Nothing is adopted and no default changes. Branch `wip/partial-line-measure-20261225`. The two
instruments are default-off and exist only on this branch:

- `MTG_ATTACK_TAP_DIAG` (env, count-only).
- `MTG_ATTACK_TAP_PROBE` (heurarm slot, a measurement arm).

Both live in `src/ai/AttackTapDiag.h` and `atktap::` in `src/ai/ManaPayment.cpp`, with hooks in `TapForCostShared`,
`TurnSolver::BatchPrepayMainCasts`, `AIEngine::DeclareAttackers` and the batch per-game line. `references/` was not
touched.

## 1. The two reference cases as autonomous decisions

Each case was reproduced in two ways. First, `scripts/ref_handoff.py` handed the human's T3 board to the autonomous
search at the deck's shipped play setting (value_play). I re-ran its command without the T3+ side channels
(`--tap-pref`, `--force-attackers`, T3+ `--cast-order`). Second, a scenario fixture was run in autonomous mode.
`MTG_TAPDBG=1` shows the payments.

### Boars `claude_s8_gi7` T3: the autonomous payer does the same thing

Board: Birds of Paradise x2, Forest, Stomping Ground, Zhur-Taa Druid. Hand: Raggadragga, Goreguts Boss and Somberwald
Sage. The search (d6 b40) casts Raggadragga, and the payer pays `{2}{R}{G}` with Stomping Ground, Birds #2, Forest and
**Zhur-Taa Druid**. That leaves Birds #3 untapped. Birds attacks as a 2/3 (opponent 19 to 17). The Druid sits out
tapped, so there is no attack and no end-step ping. The human line taps both Birds instead. The Druid then attacks as a
3/3, Raggadragga untaps it, and the end-step sweep pings: opponent 20, 17, 16. **Autonomous play loses 1 damage on
T3**, the same strand the viewer replay found. Both lines still win on T5 in this game.

**Root cause: the provider rank, `BoarsProvider::ManaSourceRank` (`MTG_BOARS_DRUID_TAP_FIRST`, default on).**

- It ranks a ready Druid one slot ahead of a ready Birds ("spend the pinging green first").
- It has an attack exception: with Raggadragga or vigilance and combat ahead, keep the Druid. But the exception tests
  `AttackUntapsAttacker(s, p)` on the **current battlefield**.
- Here Raggadragga is the very spell being paid for, so it is not on the battlefield yet. The exception does not fire,
  and the Druid is tapped.
- The generic attack-aware layers never get a say:
  - The provider hold value (`MTG_ATTACK_BODY_TAP_ORDER`, power-ordered, so a 0-power Birds taps before a 1-power
    Druid) only breaks ties inside one rank. The Boars rank makes the two ranks unequal.
  - The creature-only / big-spell attack exceptions (`SacPayFodderCostsAttack`) cover only `creature_mana_only` and
    big-spell sources.
  - The awakened-land rule covers lands only.
- Confirmed: with `MTG_BOARS_DRUID_TAP_FIRST=0` the payer taps both Birds. The Druid then attacks for 3, untaps, and
  pings at the end step (opponent 17 after T3, then 15 after T4's Decimator payment ping). The game still wins on T5.

### Wellwisher Elves `claude_s4_gi3` T3: a different line autonomously, but the same payer defect when the line is played

Board: Elvish Archdruid, Forest x2, Llanowar Elves. Hand: Elvish Archdruid, Imperious Perfect x2, Priest of Titania.

- **Hand-off as recorded.** The search does not play the human's line (Priest + Perfect). It casts the second
  Archdruid + Imperious Perfect, which genuinely needs Llanowar's mana: Archdruid #2 is paid with Forest + Llanowar +
  Forest, then Archdruid #1's three-Elf burst pays Perfect. It wins on **T4**, against the recorded T5. So the hand-off
  game shows no strand, because the search picked a line where the tap is necessary.
- **The human's line, autonomously** (scenario `build/scratch/attack-tap/ww_priest_perfect.json`: the same board with
  only Priest + Perfect in hand, d6 b20, the shipped setting). Priest `{1}{G}` is paid with Forest + Forest. Then
  Perfect `{2}{G}` is paid with **Llanowar Elves AND Elvish Archdruid**. The Archdruid's tap makes `{G}{G}{G}` (three
  Elves), which alone covers the whole `{2}{G}`. One `{G}` floats away, and Llanowar (a 3/3 attacker under two lords)
  is tapped for nothing. No T3 attack: opponent 20 after T3 against 17 with Llanowar swinging. It still wins on T5.

**Root cause: a per-pip over-tap that the post-payment refine is barred from undoing.**

1. The greedy pays the `{G}` pip first. Under the plan-aware creature band (`MTG_SCALER_PLAN_BIAS`: the plan casts an
   Elf, so the scaler goes last at F+2), the flat Llanowar (F+1) outranks the scaled Archdruid, so Llanowar taps for
   the `{G}`. The `{2}` then has only the Archdruid left, whose burst yields 3 for 2 pips.
2. `PayRefineAfter` triggers (the surplus float: two sources tapped and the float grew). `RefinePayment` finds the
   subset `{Archdruid}` (`MTG_PAY_REFINE_TRACE`: one candidate rejected at `rej[6]`, the reaches/no-trade cover).
   It refuses it because `no_trade = deck_has_mana_untapper` is set: Wellwisher Elves runs Wirewood Lodge. In such a
   deck a candidate must keep the engine's float outright, and `{Archdruid}` floats 0 `{G}` against the engine's 1.
   The rule exists for Cloud of Faeries, which untaps lands so an untapped land is not worth its float. Here the
   untapped Llanowar is worth at least the floating `{G}`: it can tap for it, the Lodge can only untap it again, and it
   can also attack.
3. The refine does not value an attack in any case: it is a mana-dominance test. So even outside a no-trade deck, it
   drops a redundant attacker only because the attacker's tap was redundant, not because it was an attacker.

**What the viewer case adds.** In the viewer replay (arm P, human play) the payer took a third route: Archdruid for
Priest (yield 2, before Priest landed), then Forest + Forest + Llanowar for Perfect. That is the same class of loss,
reached through the human-play payer's segment payment. Autonomous play reaches it through the over-tap above.

(Sections 2-4 follow once the pooled batch has reported.)
