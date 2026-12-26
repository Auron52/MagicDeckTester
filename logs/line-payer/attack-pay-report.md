# The attack release: within-turn payment for the attack (2026-12-25)

Branch `wip/attack-pay-20261225`, based on `b810c6ad9` (line payer CPU round 4). Flag `MTG_LINE_PAYER_ATTACK`
(default on; a heurarm slot, so both arms pool in one batch). `references/` untouched.

## 1. The problem

Before combat, the payer sometimes taps a creature that would attack, while another payment of the same plan
leaves it free. The turn then deals less damage. `logs/partial-line/attack-tap-report.md` (branch
`wip/partial-line-measure-20261225`) measured 917 substitutable taps in 18,000 games, mostly in the Elf decks.
Example: Boars `claude_s8_gi7` T3 pays Raggadragga with Zhur-Taa Druid instead of the second Birds, so the
3-power attack is lost.

The USER's design, which is binding: this is a WITHIN-TURN payment optimisation in the line payer, and it adds
no search branch. *"best way to pay turn with plan X is not something that should add branches"*; *"The mana
system NEVER adds branches."*

## 2. What the line payer covered, and why a new piece was needed

- **The frame is per main phase.** `ApplyPlanDirect` applies one main's plan: main 1 is `is_pre_combat`. Combat
  is `SimulateCombat` (search and rollouts) or the executor's real combat. Main 2 is a separate solve and apply
  after combat. Only a provider with `MayDeferToPostCombat` carries main-2 actions inside a main-1 plan
  (`GameState::m2_tail`).
- **The restart backtracker runs only on a DROP.** HookA runs when a cast fails for mana and an earlier cast of
  the same apply paid. An attacker tap is not a drop, because every cast pays. A one-cast plan (the Boars case)
  is not even eligible (`why = 4`). So no existing line-payer path sees this case.

## 3. The mechanism (TurnSolver.cpp, "THE ATTACK RELEASE"; ManaPayment.h `atkpay`)

It wraps every top-level pre-combat apply and has three parts. Each part has one seam.

1. **The chooser: the intended attack** (`AtkRelIntendedAttack`).
   - In goldfish, the chooser is the engine's own declaration with no blockers: `DeclareAttackerIndices`. That is
     the function `AIEngine::DeclareAttackers` and `SimulateOneCombat` declare with.
   - It is read on the plan's end board, with the creatures the plan tapped untapped again for the question.
   - Each declared creature is valued by its attack power there. The chooser orders the candidates, most
     valuable first.
   - Raw power is only the ORDER of the offer. Which creatures count as attackers is the attack policy's answer.
2. **The offer: what the payer can leave untapped** (`atkpay::Hold`, `atkpay::HoldPay`).
   - The plan is re-applied from its entry, with the hold armed on the apply's own board.
   - Every outermost payment on that board (`TapForCostShared`, and the joint prepay `BatchPrepayMainCasts`) first
     pays with the longest prefix of the chooser's order that it can pay with. The listed creatures are held,
     tapped for the span of the payment, as `PayHoldingSet` holds. The least valuable is dropped first, and the
     payment is made unheld when no prefix pays.
   - That costs one re-apply and no enumeration. Payments on any other board (walks, scratch copies) are
     untouched.
3. **The exact test** (`AtkRelBetter`). The re-applied line replaces the payer's own only when all of these hold:
   - **Identity.** The end-of-main board equals the payer's line in every `GameState` member (complete
     `operator==`), with three exceptions:
     - which of our permanents are tapped (and the prepay's scratch `mana_flex` label);
     - the floating mana, which empties as the main ends (`CombatPreDeclare`'s `CrossManaBoundary`). It must
       match when a retention effect keeps it (`ManaRetentionFor`);
     - the opponent's damage family: its life, `opponent_lost_life_this_turn`, `player_dealt_damage_this_turn`,
       `noncombat_damage_received_this_turn` and `opt_pings`. A tap trigger's ping in one line is combat damage
       in the other.
   - **Damage.** Both boards are played through the engine's own `SimulateCombat`, then the end-step ping sweep
     (`PingDorkEndSweep`). The new line must take the opponent strictly lower, at no cost in our life. After
     combat, every damage record the payer's line has must be present in the new line too.
   - **Main 2 unchanged.** Either every permanent the payer's line leaves untapped after combat is untapped in the
     new line too (vigilance, or Raggadragga's untap), or main 2 has nothing to spend the difference on. That
     means no open land drop with a land in hand, and every plan of the payer's main-2 menu (`EnumeratePlans` on
     the post-combat board) is on the new line's menu as well.
   - When any test fails, the payer's own payment stands. The apply is rewound (`ApplyRewind`, the restart loop's
     list, now shared) and re-applied as it was.

**Scope.**

- Covered: pre-combat, top-level applies (`g_apd_depth == 0`), in the search, the rollouts and the real game.
  They share one applier, so the search scores what is played.
- Excluded:
  - human play: a stated rest (`wip/stated-rest`) owns the viewer's line, and the release is the default only
    when nothing is stated;
  - the mana oracle's copies;
  - a breakpoint prefix capture or resume;
  - a preparation stub;
  - a plan with a deferred post-combat tail;
  - triad rules (1v1).
- **Under the NC guard** (`MTG_NC_SEARCH`, human play), `linepay::NcRechoiceAllowed` refuses any apply that met
  hidden information (`HiddenKinds`, or the hidden-event epoch). A payment is never re-chosen across a draw.

**Cost shape.**

- Every pre-combat apply: one bool chain. A plan of land plays only stops there.
- One battlefield scan (`Precheck`). It needs an untapped, attack-capable creature of ours with a mana ability.
- When that passes, an entry copy. The line payer's restart loop reuses this copy (`t_atkrel_entry`), so an
  apply the payer is eligible for still makes only one copy.
- After the payer's own line: the released set (creatures the plan tapped that were free at entry) and the
  intended attack (`DeclareAttackerIndices`). It stops unless an intended attacker was released.
- **The idle-source test.** The plan's mana is the same in both lines. A payment that keeps a released attacker
  free must take that mana from a source the payer's line left unused at the end of the main. That means an own
  untapped land or mana permanent, a mana creature worth less in the attack than a released one, or leftover
  floating mana. With none, it stops. Round 1 showed why this matters: 88% of re-applies re-made the payer's
  line (19.5M of 22.1M).
- Then one held re-apply. Combat evaluations and main-2 menus run only when the held line differs. A rejected
  line restores the payer's end board and outputs from a snapshot, with no third apply. The real game, whose log
  cannot be truncated back, still re-applies.

## 4. The 1v1 seam (not built)

The coordinator's correction: `feature/control-mode` searches attacks. Its fan over attacker subsets
(`docs/design/duel-provider.md` §B.2, "Searched attack holds (`MayDeclineAttack`)", `TurnSolver.cpp:108220-108278`
and `Combat.cpp:61` on that branch) is where the offer would be consumed.

**On this base the equivalent sites are:**

- `TurnSolver.cpp` "ATTACK vs HOLD" (step 9c, around line 123640). It fans plan variants over the subsets of
  `MayDeclineAttack` creatures, and the hold rides `dmgrx::AttackHoldCode` onto the state.
- `Combat.cpp:61`, the human ask of step 9e.
- Under triad rules, `TurnSolver::ChooseAttackDefenders` (`TurnSolver.cpp:142661`).

**The future shape:**

- The payer, paying plan X, reports what it can leave untapped. That is the frontier of attacker sets it can keep
  while X still realises identically: `atkpay::HoldPay` per candidate set, and `AtkRelBetter`'s identity test
  without the damage half.
- The search's attack step (the subset fan above) chooses among those sets, or a 1v1 priority does. That branch
  belongs to the attack phase, not to the mana system.
- In goldfish the attack policy is the chooser. It is computed only as far as the default chooser needs: one
  ordered prefix, never a frontier.
- Until that exists, the release stands down under `triad_rules_observable`. That is where `AtkRelIntendedAttack`
  would read the search's attack set instead.

## 5. The held-out A/B (round 2: the committed mechanism, a8004388f + 48ac93c0e)

**Setup.** One pooled batch held the big-run lock: 22 decks, 2 arms, 500 games per deck and arm, seed base 9450001
(disjoint from 9250001, 9350001 and the regression tiers), 32 threads, Release, `MTG_PGO=0`. The arms are the
`MTG_LINE_PAYER_ATTACK` heurarm slot, off and on. In the table, `delta` is the mean win turn of rel minus base
(unwon games score 9), and `se` is the paired standard error.

| deck | games | base | delta | se | faster | slower | net | units% | cpu% | digest |
|---|---|---|---|---|---|---|---|---|---|---|
| alchemist | 500 | 4.8380 | +0.0000 | 0.0000 | 0 | 0 | +0 | -3.68% | +10.87% | moved |
| angels | 500 | 4.6040 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.00% | +1.96% | same |
| antilife | 500 | 4.0920 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.00% | -0.97% | same |
| boars | 500 | 4.7280 | -0.0040 | 0.0028 | 2 | 0 | -2 | -0.08% | +11.03% | moved |
| bruna | 500 | 4.8680 | -0.0020 | 0.0020 | 1 | 0 | -1 | -0.24% | +6.20% | moved |
| burn | 500 | 4.2780 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.00% | +1.46% | same |
| elementals | 500 | 4.3260 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.45% | +1.67% | moved |
| elves | 500 | 4.1360 | +0.0000 | 0.0000 | 0 | 0 | +0 | +2.63% | +22.63% | moved |
| fivecolour | 500 | 4.7780 | -0.0060 | 0.0035 | 3 | 0 | -3 | -0.34% | +14.78% | moved |
| goblins | 500 | 3.7300 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.00% | +4.67% | same |
| greenstompy | 500 | 5.1400 | +0.0000 | 0.0000 | 0 | 0 | +0 | +1.02% | +10.31% | same |
| hinata | 500 | 5.3720 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.00% | -2.38% | same |
| jumbo | 500 | 4.0420 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.56% | +14.39% | moved |
| melira | 500 | 4.6300 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.21% | +4.95% | same |
| merfolk | 500 | 4.1880 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.00% | -1.96% | same |
| mirrorwing | 500 | 4.1700 | +0.0020 | 0.0020 | 0 | 1 | +1 | +6.24% | +14.25% | moved |
| morph | 500 | 4.0280 | +0.0000 | 0.0000 | 0 | 0 | +0 | +0.00% | +4.32% | same |
| selesnyav2 | 500 | 4.5360 | -0.0040 | 0.0028 | 2 | 0 | -2 | +2.83% | +34.88% | moved |
| snow | 500 | 5.6600 | +0.0000 | 0.0000 | 0 | 0 | +0 | +1.43% | +5.70% | moved |
| stompy | 500 | 4.0600 | -0.0060 | 0.0035 | 3 | 0 | -3 | +1.37% | +20.08% | moved |
| walls | 500 | 4.5720 | +0.0000 | 0.0049 | 3 | 3 | +0 | -1.78% | +0.91% | moved |
| wwelves | 500 | 4.4940 | -0.0040 | 0.0028 | 2 | 0 | -2 | +2.72% | +39.32% | moved |
| ALL | 11000 | 4.5123 | -0.0011 | 0.0004 | 16 | 4 | -12 | +0.21% | +4.68% | |

**Reading.**

- **Play.** 16 games faster and 4 slower, net -12 turns over 11,000 games, delta -0.0011 (se 0.0004).
  - Faster: Boars, Bruna, Five Colour, Selesnya, Stompy and Wellwisher Elves.
  - Slower: one Mirrorwing game and three Walls games. Walls is 3 faster and 3 slower, net 0.
  - Every deck is at net 0 or better except Mirrorwing (+1). Its game recovers at d8 b0 and is clairvoyant
    (section 6).
  - The non-dork decks (Angels, Antilife, Burn, Goblins, Hinata, Melira, Merfolk, Morph) have identical
    digests.
- **Round 1** (the first commit, 1e80b091c) moved the same way: 18 faster, 6 slower, net -12, delta -0.0011. Its two
  slower Alchemist games are gone in round 2. The idle-source test cut every one of those re-applies, which could
  only re-make the payer's line or trade it for a worse one.

## 6. Slower games

Every slower game of round 2 was replayed at `--depth 8 --budget-ms 0` under both arms, and at play settings under
`MTG_NC_SEARCH=1` under both arms (`build/scratch/attack-pay/slow_d8.*`, `slow_nc.*`).

| game | play (base / rel) | d8 b0 rel (base) | NC play (base / rel) | verdict |
|---|---|---|---|---|
| Mirrorwing gi415 | 4 / 5 | 4 (4) | 6 / 6 | recovers; clairvoyant |
| Walls gi59 | 5 / 6 | 5 (5) | 6 / 6 | recovers; clairvoyant |
| Walls gi147 | 4 / 5 | 4 (4) | 5 / 5 | recovers; clairvoyant |
| Walls gi268 | 4 / 5 | 4 (4) | 4 / 4 | recovers; clairvoyant |

All four recover at d8 b0: the rel arm wins on the turn the base arm won at play settings. Under the
non-clairvoyant search the two arms tie. These losses are therefore a clairvoyant search's luck at play settings,
which the USER's adoption rule lets us ignore. The game diffs agree: the first divergence is a different search
choice (another cast or land), not a payment the release made.

## 7. Non-clairvoyant and thread checks

- **NC A/B** (`MTG_NC_SEARCH=1`, play settings): Boars, Stompy, Wellwisher Elves, Selesnya, Elves and Five Colour, 40 games
  per deck and arm, 238 pairs (two Five Colour games were not played: I stopped the run's slowest tail).
  Result: 2 faster (Wellwisher), 0 slower. Under the NC guard the release refuses any apply that met hidden information
  (`NcRechoiceAllowed`). The slower check above also used NC.
- **Thread invariance**: Boars, Stompy and Selesnya on the rel arm, 24 games each, at 4 threads and 1 thread. The
  digests are identical.
- **Unit tests**: `test_line_payer_attack.cpp`, 3 cases in both arms: Boars T3, the Smokebraider / Myriad Landscape
  invariant, and a dork the plan needs. The full `mtg-test` passes 5420/5420 (3,893,919 assertions). **Scenarios**:
  797/797 on the a8004388f binary.

## 8. CPU

CPU is the `cpu=` thread time of each job in the pooled batch, rel arm against base arm on the same seeds. On cheap
decks it is noisy: decks with identical digests read anywhere from -3% to +5%.

| round | mechanism | dork decks | non-dork (identical play) | release funnel (rel arms) |
|---|---|---|---|---|
| 1 | 1e80b091c, every attack-capable dork board re-applied | +13.9% | -2.0% | armed 22.1M, same 19.5M, accepted 338K |
| 2 | + idle-source test, shared entry copy, restore on reject | +8.2% | -2.1% | armed 12.8M, same 10.8M, accepted 339K |
| 3 | + damage decided before the main-2 menus (play identical to round 2) | +8.5% | n/a | (two rel arms pooled) |

- **Per deck (round 3):**
  - Selesnya +43%, Wellwisher +30%, Elves +20%, Stompy +21% and Alchemist +20%. Selesnya measured +29.5% in a
    separate 200-game, 2-thread run.
  - The rest are +15% or less. Units move by -4% to +6%.
- **What remains is the held re-apply that re-makes the payer's line.** It is 83-88% of the re-applies.
  - Typical case: the payer's line leaves an off-colour land idle (a Plains when GG was needed). The held payment
    then cannot pay, and it falls back to the payer's own payment.
  - A local colour test is not sound, because the alternative can reshuffle which land pays which pip.
  - A sound next cut: record in the payer's line which outermost payments tapped a released attacker. Then end the
    re-apply as soon as the hold has failed at all of them. That keeps the accept set and removes most of the
    remaining cost.
- **A tried cut that was unsound and was reverted** (9c9138b86, reverted in dd8b5cd4c): treating a summoning-sick
  mana creature as no source. It moved five decks' digests, because Heritage Druid taps sick Elves and convoke taps
  sick creatures.
- **Rollout scope** (`MTG_LINE_PAYER_ATTACK_ROLLOUT`, round 3's third arm). This turns the release off in
  beyond-horizon rollouts only:
  - Play is equal within noise: 13 faster and 2 slower against base, net -11, against rel's -12. Rel against relnr
    is 3 faster and 4 slower.
  - It costs about 4% less CPU: +4.0% against rel's +8.5%.
  - Rollouts are 25% of the re-applies and 24% of the accepts (5.1M / 0.13M).
  - **The default stays ON**, the consistent shape: the search scores what the executor pays. Turning it off is a
    CPU-for-consistency trade, raised as a question.


## 9. The Boars provider rule (`MTG_BOARS_DRUID_TAP_FIRST`, `BoarsProvider::ManaSourceRank`)

One pooled batch of Boars, 500 games per arm, seed 9450001, with the rule off by env (`r2_boars_nr2`). The rule-on
arms are round 2's.

| arm | release | rule | mean win turn | digest |
|---|---|---|---|---|
| base | off | on | 4.7280 | 153551c0 |
| basenr | off | off | 4.7260 | 9e2ce63f |
| rel | on | on | 4.7240 | 71fcaa35 |
| relnr | on | off | 4.7240 | 39ab2846 |

- **With the release on, the rule changes no outcome.** rel vs relnr is 0 faster, 0 slower over 500 games. The
  digests differ, so some play differs, but no win turn does.
- **Without the release, the rule is slightly worse.** basenr is 1 game faster than base, which is within noise.
- **Mechanism.** In the case the rule was written for (the Raggadragga being cast), the hold overrides the rank:
  the Druid is held during the payment. In the remaining case the rank still orders a tie. With no untap and no
  vigilance, the Druid's ping and its 1/1 attack are both 1 damage, so the release rejects and leaves the rank
  in place.
- **Verdict: redundant once the release is adopted.** Retiring the rule would be outcome-neutral on this sample and
  would delete a provider heuristic. That is a provider default, so I left it ON and raise it as a question.

## 10. Commits, open questions, USER rulings

**Commits** (`wip/attack-pay-20261225`, on `b810c6ad9`; not landed):

- `1e80b091c`: the attack release (`MTG_LINE_PAYER_ATTACK`, default ON), `atkpay::Hold`, `ApplyRewind` shared with
  the restart loop, and the unit tests.
- `a8004388f`: the idle-source test, the shared entry copy, restore instead of re-apply on a reject, and the
  diagnostic trace trimmed.
- `48ac93c0e`: the damage decided before the main-2 menus. `MTG_LINE_PAYER_ATTACK_ROLLOUT` added as a heurarm
  slot (default ON), with stats split by rollout.
- `9c9138b86`, reverted by `dd8b5cd4c`: the summoning-sick filter (section 8). The tree equals `48ac93c0e`.

**Questions for the USER:**

1. **Retire the Boars rule `MTG_BOARS_DRUID_TAP_FIRST`?** With the release on it changes no outcome in 500 games
   (section 9). Default until you answer: it stays ON.
2. **Rollout scope.** `MTG_LINE_PAYER_ATTACK_ROLLOUT=0` saves about 4% CPU on the dork decks with equal play
   (section 8). Default until you answer: ON, so the search scores what is paid.

**USER rulings this work follows (verbatim):**

- "I don't think this is the same as what I imagined with the "search informs the mana system". In this case there
  should be a clear winner and a clear loser within the turn. So we don't really need multi-turn search to show us
  which is better. If the lines change as a result then search would already tell us that and choose the line best
  suited. The problem you are outlining here is just optimization within the mana system for the current turn and
  shouldn't really be causing additional branching as a result. Essentially what I'm getting at is that best way to
  pay turn with plan X is not something that should add branches."
- "Honestly, the mentioned case here is the type we could technically fix based on just general scoring if it does
  more damage to the opponent and has the same results otherwise."
- "Remember that we still need to be careful about the non-clairvoyant case".
- "Yes, and even in the case where the search does inform the mana system the mana system itself is not adding the
  branches. The search is seeing what it might need and letting the mana system know. The mana system NEVER adds
  branches."
- "Similarily in 1v1 the search chooses what attacks and not. We may have to get that information from the search to
  inform us. In goldfishing the decision is simpler because there is no evasion and such, but in a real game perhaps
  the bird would be the right decision for the attack because of the flying."
- "We'll have to figure out how that fits in with the current 1v1 design. I think preferable would be more like a
  priority from 1v1. I suppose that does create an extra branch, but it's not the end of the world if it happens in
  the search attack step. Realistically it does need to consider what it wants to attack with. This might actually be
  a case where the payer should specify what it can leave untapped and then let the search choose what it wants to
  keep. I suppose that idea is close to the mana system branching, but this is an actual distinguished plan for the
  attack phase and hence fair game."
- Adoption (2026-11-24): "I think I would be willing to accept something that helps a lot of decks, but doesn't help
  a few deck and then look for ways to mitigate the cost on the other decks without blocking the adoption.
  Naturally, if the only reason it is worse on those other decks are the specific seeds we can just move on. d0 is
  not very important at all as I said previously. The primary thing that matters is play settings, though we should
  also check whether any worse case is a result of clairvoyant play. We can ignore those."

**CI** (run 51881809145, `34d1cd4cf`): windows-latest green. Release build, unit tests, viewer line-build check and
viewer reference-safety check all passed. It is the only OS the workflow builds.

## 11. CPU round 4: where the release's cost is, and the exact memo (2026-12-26)

Branch `wip/attack-pay-cpu2-20261226`, rebased on batch 6 (`5066130b0`). Commits `1194c1d5e` and `06ecbf2c6`.
The previous round's WIP cut (`e4bb18aba`, `wip/attack-pay-cut-20261226`) is **not carried**. Section 11.2 gives the
reason.

### 11.1 Profile: the cost is the held re-apply

Selesnya and Wellwisher, 200 games each, seed 9450001, 2 threads, `48ac93c0e` code. Base is `MTG_LINE_PAYER_ATTACK=0`
on the same binary.

- **Totals.** Instructions rose from 295.6G to 389.5G (+31.7%), and cycles rose 24%.
- **Where the time goes.** I put `rdtsc` timers around every phase of `ApplyPlanDirect` (a temporary patch, not
  committed). The release's whole CPU delta is inside the outermost apply wrapper: 10.9 s of the 10.2 s CPU delta,
  equal within noise. So nothing outside the release (search shape, cache pollution) costs measurable CPU.
- **Shares of the release's cost:**

  | phase | share |
  |---|---|
  | **held re-apply** (`apply()` with `atkpay::t_hold`) | **83%** |
  | `AtkRelBetter` (identity 1.4%, `SimulateCombat` 2.4%, ping sweep 0.5%, main-2 menus 2.3%) | 6.7% |
  | released / intended / idle-source tests (`DeclareAttackerIndices` included) | 3.3% |
  | `BoardsEqual` (the "same" test) | 2.5% |
  | entry copy | 2.1% |
  | payer's-end copy and `ApplyRewind` | 1.5% |
  | restore to entry before the re-apply | 1.0% |
  | restore on reject | 0.2% |

- **Inside the held re-apply** (uncontended counters):
  - `atkpay::HoldPay` is 52% of the re-apply. Held trials that pay are 26%, held trials that fail 16%, the final unheld
    payment 7% and the `pre` copy 3%. The plan's non-payment work is the other ~48%.
  - A successful held trial costs about 4x the final unheld payment. The unheld payment repeats the payer's own board,
    which the payer's caches already hold. In the perf samples, ~29% of the trial cost is the post-payment refinement
    (`manaoracle::RefinePayment`).
  - The funnel: 289K re-applies, 870K `HoldPay` calls and 1.48M trial payments. 216.6K final unheld payments FAIL, after
    563K trials that all failed. That is the joint prepay (`BatchPrepayMainCasts`) failing with or without the hold.
- **Outcome mix.** 74% of the re-applies re-make the payer's line ("same"), 7.5% are accepted and 18% are rejected.

### 11.2 Why the WIP cut saved nothing (it is dropped)

The WIP cut ended a "same" re-apply by throwing `atkpay::Cut` at the last payment that tapped an intended attacker.

- In verify mode, the remainder after that point was only **14%** of the re-apply time (`tail_v` 10.4G of 74.5G).
- Each throw and unwind cost about **20%** of a re-apply: 106K ticks per throw against 315K per cut re-apply, on the
  same contended box.
- So the cut lost more than it saved, which explains the "no saving" of the 40-game check.
- Its other piece, `cut0`, skips the re-apply when no recorded outermost payment tapped an intended attacker. That was
  only 4% of armed applies. It also rests on the assumption that an unused source's absence does not change a payment.
- **Not carried, by choice:** the record/compare machinery, the throw, and the `MTG_LINE_PAYER_ATTACK_CUT_VERIFY` and
  `_DUMP` flags.

### 11.3 What landed: an exact memo of re-made lines (plus two exact copies removed)

- **The release memo** (`atkrel::Memo`, TurnSolver.cpp).
  - The search re-applies the same plan to the same board over and over.
  - An armed release can skip its re-apply when an earlier release, already in the memo, re-made the payer's line, and
    all of these are equal: the entry board (`BoardsEqual`), the plan (`Plan::operator==`, except the breakpoint and
    scheduling tags; see below), the payer's end board (`BoardsEqual`), and the output-channel flags (breakpoint, passive
    and mute, the put-back table request, rollout scope). The payer's end board, already in `state`, then stands.
  - On a hit, the skipped re-apply's counted work is replayed (`workctr` kinds as replayed, `combatpin` reads).
  - An entry is not stored when its re-apply read the budget or charged a decision or game meter.
  - It applies to the search only (`snap_ok`). The ring holds 1024 entries per thread and is cleared per game.
  - Only "same" outcomes are kept.
- **Exact copies removed:**
  - The payer's end board is kept by `std::swap` into the warm lease. `ApplyRewind::RestoreOutputs` is split out of
    `Restore`.
  - `HoldPay`'s `pre` board is a warm thread-local buffer, not a fresh copy for every held payment.
- **The breakpoint tags are measured, not proved.** Plans equal in everything else differ in
  `bp_choice / bp_at / bp_all / bp_pre / rv_cont_*` (a base plan and its continuation variants). Those tags are read only
  at a breakpoint occurrence. The scheduling tags (`bp_wave0 / bp_sched / bp_base / bp_self / dig_group`) are never read
  by an apply.
  - Compared strictly, the memo hit 13.8K times on Selesnya + Wellwisher. Without these tags it hit 70.2K times.
- **Verification flag, VERIFICATION ONLY, default off:** `MTG_LINE_PAYER_ATTACK_MEMO_VERIFY=1`. It re-applies every
  hit and counts `v_bad` (a hit whose re-apply did not re-make the payer's line) and `v_wdiff` (replayed work that
  differs from the re-apply's own: a warmer cache, i.e. re-pricing). It stays in the code, marked verification-only.
  Delete it when the memo is accepted.

### 11.4 Verification

- **Selesnya + Wellwisher, 400 games, verify mode.** Digests and units are identical to the pre-memo binary. 70,235
  hits, `v_bad` = 0, `v_wdiff` = 28,918.
- **Normal mode.** Digests are identical. Units moved by -0.18% and -0.13%, the re-pricing.
- **22 decks x 500, rel arm, verify mode** (`after_ver.*`): 2,793,460 hits re-applied, `v_bad` = 0 (no MEMO VIOLATION line), `v_wdiff` = 1,197,359. All 22
  verify-mode digests AND units equal the batch-6 binary's rel arm, so the swap and the warm buffer are exact.
- **Scenarios:** 810 passed, 0 failed (`mtg.after`, 2 lanes).
- **Thread invariance** (`th.json`: Boars, Stompy, Selesnya, 24 games each, at 1 and 4 threads): 1 and 4 threads give identical digests on all three (`7e44a37ff7614d81`, `5d2e25deeea8af1a`,
  `1529bc22c9e669ef`).
- **Unit tests:** full `mtg-test` 5,440 test cases, 3,895,234 assertions, 0 failed (the 3 `attack release:*` cases included), the same counts as batch 6.

### 11.5 CPU and play: the A/B (22 decks x 500, seed 9450001, 32 threads, interleaved arms, `MTG_PGO=0`)

Two pooled batches on the same manifest (`c1_ab.json`: base, rel and relnr per deck):

- **before:** the batch-6 binary (`mtg.b6` = `5066130b0`);
- **after:** this branch.

Each arm is compared with its own batch's base arm.

| | before: rel | after: rel | before: relnr | after: relnr |
|---|---|---|---|---|
| ALL 22 decks | +5.71% | +5.32% | +2.56% | +3.21% |
| the 18 dork decks (report's set) | **+9.18%** | **+8.56%** | **+4.08%** | **+4.05%** |
| Selesnya | +35.0% | +36.9% | +30.9% | +32.1% |
| Wellwisher | +27.8% | +24.7% | +21.4% | +21.4% |
| Elves | +19.2% | +19.2% | +17.8% | +18.8% |
| Stompy | +16.9% | +19.1% | +12.7% | +12.3% |
| Alchemist | +21.6% | +18.4% | +5.5% | +5.2% |
| release cost, CPU s (rel - base, 22 decks) | 1,225 s | 1,129 s (-8%) | | |

- **What the memo buys.**
  - Instruction counts are the steadier measure on the 400-game Selesnya + Wellwisher pair: rel over base fell from
    +31.8% to +28.7%, i.e. the memo removes about 10% of the release's cost there.
  - In the A/B, 4.37M of 17.1M "same" outcomes were memo hits.
- **Noise.** Per-deck CPU shares carry about ±2-3 points of box noise: the base arm alone moved 1.07% between the two
  batches. So the per-deck rows above do not resolve a 10% cut of the release cost.
- **Play.**
  - 64 of 66 jobs have identical digests, before against after.
  - The two that differ, Elves rel and relnr, have identical win turns in all 500 games each. Only units moved: -0.19%
    and -0.13%.
  - So every deck nets 0 against batch 6, with no slower game, and no d8 b0 recovery is owed.

### 11.6 What is left, measured (not built)

- **The held re-apply is the cost, and it is mostly irreducible exactly.** It replays the plan (48% of it is the plan's
  non-payment work) and the held payments.
- **Leads, each a verified (not by-construction) shortcut that needs a per-payment record of the payer's line:**
  1. **Skip the held trials of a payment the payer's own line failed.** The joint prepay accounts for 563K failing trials
     on Selesnya + Wellwisher, about 10% of the re-apply. This assumes payment is monotone in the available sources.
     The record is needed: asking "unheld first" without it costs more in the cases that pay than it saves.
  2. **End a cut-able re-apply early through the returned restart chain** (the `t_restart_unwinding` status path)
     instead of a throw. This saves at most the 14% tail.
  3. **`cut0`**: about 4% of armed applies.
  4. **Memo the rejected outcomes too.** This needs the published-on-exit globals (`g_apd_last_*`, `pbfan::t_last*`)
     stored and put back, because a rejected line currently publishes the held line's values.
- **Rollout scope.** `MTG_LINE_PAYER_ATTACK_ROLLOUT=0` still halves the release's cost (+4.05% against +8.56% on the
  dork decks). The default is unchanged; it is the coordinator's decision.
