# Set8 fixes, group `burn` (Midrange Burn's play)

Branch `wip/s8fix-burn`, off `origin/wip/ctl-int12` f8d8f09d1 (the set8 binary). Reviews: `logs/duel/set8-review/`
EE-MBurn.md (items 1-3), MBurn-Stompy.md (findings 2-3 and the G6 seq 5 row, added by the parent). Inference only:
syntax-checked with `g++ -fsyntax-only`. No build, no engine run, no unit-test run, and no replay (none was needed: item
2 was settled from the code and the trace). The parent's combined build runs `test/unit/test_s8fix_burn.cpp` and the
repros below.

## Summary

| item | verdict | change | kind |
|---|---|---|---|
| 1a PoP into zero nonbasics | defect: self-damage unpriced in the cast value | `EvalCard` prices PoP at its NET swing | play change (tie-break term), no flag |
| 1b idle pass at v=-1 | defect: the appended pass kept the -1 "nothing castable" sentinel | appended pass gets value 0 | play change (tie-break key), no flag |
| 2 "Bolt -> O-Ring" combat menu | NOT a rules bug: O-Ring WAS attacking; the replay's DECLARE_ATTACK step was written after the window | `RecordDeclaredAttackers` writes the step as the window opens | log only |
| 3 haste Swiftspear in main 2 | not an X-1 defect: a vote exact tie fell to candidate order | none (USER question below) | -- |
| (a) face-vs-elf main-2 ties | objective indifference (win-turn plateau) | none | USER levers |
| (b) no split "kill both elves" candidate | not a generation defect | none | -- |
| (c) no T1 land in main 2 | the held-land main-2 bar (a fold) after a main-1 vote that searched and rejected the land | none | -vote group's lone-world item |

## Item 1. Price of Progress cast into zero nonbasics (S8__EE__MBurn__02 seq 25, S8__MBurn__EE__02 seq 48)

**Mechanism.** Main 2 is the one-sample `SolveWithLookahead` (blind mode keeps only main 1 of the voted line;
`MTG_NCK_MAIN2` is off). Its pass loop's key order (TurnSolver.cpp, `better = ...` chain after the candidate's rollout):
win turn, own death, inf, life-leaf, graded leaf tb, life twin, own-life tie (`MTG_DUEL_LIFE_TIE`, off), dropped casts,
then `plan.value > pass_best.value`, strict, so a later candidate needs a strictly higher value to take a tie. Seq 25:
`win T9 v=0 PoP` against `win T9 v=-1 <pass>`. Two halves:

- **(a) PoP's value read the opponent's half only.** `EvalCard`'s DirectDamage branch used
  `NonbasicLandDamage(opponent)`; the resolution (`ResolveNonbasicLandDamage`) hits both sides, so Burn's own Fiery
  Islet cost 2 life and the value never saw it. 0 opposing nonbasics scored 0. In the 5 small-set decks (frozen
  cards.json) PoP is the only "each player" damage card; it is also the only card with `damage_per_nonbasic_land` in
  the whole pool. Searing Blaze's self-pins were s7fix-burn item 2; Chandra +1 hits opponents only.
- **(b) the appended idle pass scored -1.** `Plan::value` defaults to -1 ("nothing castable"). `AppendSwlIdlePass`
  appended `Plan{}` and kept that sentinel, while the enumerator's own cast-nothing plans (the DEFER branch's no-land
  pass, each land-only baseline) carry 0, an empty action sum. So "do nothing more" sat one unit below every
  cast-nothing plan the enumerator builds. It lost every exact tie against a plan valued -1, and those are exactly the
  plans given -1 ON PURPOSE to lose that tie: s7fix-burn item 2's own-side burn pin and s7fix-ee item 4's own-permanent
  Wave exile. Each is listed before the pass, so it kept the tie. The pass was also outside
  `IdleBeforeNegativeWinner`'s cast-nothing set (`value >= 0`), although that function's comment and its v12 unit test
  both assume the pass is 0. This is a systematic penalty on the idle pass against the USER rule. The pass was still
  offered and scored, but it was mis-keyed.

**Fix.**
- (a) `EvalCard` (TurnSolver.cpp, the DirectDamage branch): value = `(NetOpponentSwing(opponent's half) - our half) x
  100`. The reach term `Action::direct_damage` stays the opponent's half, since it is what can kill them. Seq 25 now
  scores PoP -200 against the pass, so the pass takes the tie. A 2-for-2 PoP scores 0. It still beats the pass's 0 only
  by list order, the same as any zero-value cast, and ahead of the pass.
- (b) `AppendSwlIdlePass`: an idle pass appended beside other plans has `value = 0`; its axis clones copy it. The lone
  pass (returned unscored) keeps `Plan{}`. The comparison is strict and the pass comes last, so a plan valued >= 0
  keeps every tie it had. Only plans valued exactly -1 (the deliberate own-side ones) now lose to the pass, and the
  pass now joins `IdleBeforeNegativeWinner`'s cast-nothing set, as that function's comment intended.

**Kind.** A play change to tie-break terms, with no flag (as s7fix-burn item 2). Nothing is removed at any budget. A
line that changes the win turn, survival or the graded leaf still wins on the earlier keys. The beyond-horizon greedy
(Solve's max-`total_eval` subset) also reads (a), so it no longer casts a 0-for-2 PoP. **Goldfish play can move**:
Midrange Burn with a Fiery Islet (PoP now negative when no opponent nonbasics, i.e. every goldfish game), and any
deck whose -1 own-side plan used to tie the appended pass (Searing Blaze self-pins, EE's own-Wave exile). Expect GT
movement on Midrange Burn rows in smoke/regression.

**Should change:** S8__EE__MBurn__02 seq 25 (pass; PoP held, and on r6 EE controls 3 Temple Gardens, so PoP is 6),
S8__MBurn__EE__02 seq 48 (pass).

**Repro:** `S8__EE__MBurn__02` (seed 10300033, gi 9732, duel seed 10310033), r2 Burn main 2: `[search] B T2 main2 ...
chose <pass>` with the PoP row at `v=-200` and `<pass>` at `v=0`. `S8__MBurn__EE__02` (seed 10310033, gi 9732, duel
seed 10300033), r3 Burn main 2: no PoP cast while EE has no nonbasic.

## Item 2. "Bolt's only target was the non-attacking O-Ring" (S8__EE__MBurn__02 seq 79-80): not a rules bug

**What happened.** EE attacked with Enchantress's Presence AND the Opalescence-animated Oblivion Ring (both 3/3; O-Ring
had been under EE's control since r3). Burn's after-attackers menu held `Lightning Bolt -> Enchantress's Presence` and
`Lightning Bolt -> Oblivion Ring`. The window line's `options=2` counts the menu WITHOUT pass (DuelRunner.cpp, the
`[options=` line prints `menu.size()`; set8's other windows confirm it: `Parallax Wave exiles Elvish Archdruid
[options=1` took that one option). The search took the O-Ring kill, which also returned Swiftspear, and Presence hit
for 3 (`dmg3c -3`, Burn 17 -> 14). `CreatureTargets` was right, and `site->atk_idx` indexes the same battlefield the
menu reads (in-process: `NcModelOf` copies X without reordering; split: attackers re-found by card number).

**The defect was the record.** The DECLARE_ATTACK step is written by `CombatResponse` / `BlockHook`
(`ReplayRec::Attackers`), which run AFTER the after-attackers window (GameEngine: `t_priority`'s window first, then
`t_combat_response`), from the attacker list the window left. The bolted O-Ring was gone from it, so the step said
"attacks with Enchantress's Presence". That made the menu look inverted, and it also made the review's seq 79 finding
("O-Ring stays home with nothing to block") a trace artifact: it attacked.

**Fix (log only).** `RecordDeclaredAttackers` (DuelRunner.cpp) is called at the top of `GenericWindow`, `EmuWindow`
and `RemoteWindow`. At an after-attackers window on the real state it flushes the queued response lines and then
records the declaration on the board as declared. `ReplayRec::Attackers`' `attack_open` guard makes the later calls
no-ops. Nothing reaches play or a digest.

**Unit test:** the after-attackers Bolt menu with two animated 3/3 attackers offers both, and with Presence alone
attacking it does not offer the O-Ring at home.

**Repro:** `S8__EE__MBurn__02` r5: the DECLARE_ATTACK step (seq 79) reads `attacks with Enchantress's Presence, Oblivion
Ring` and its board still shows the O-Ring; the RESPONSE `Lightning Bolt -> Oblivion Ring [options=2 ...]` follows.

## Item 3. Haste Swiftspear cast in main 2 (S8__EE__MBurn__01 seq 8-9)

**Mechanism.** It is not an X-1 classification problem. The main-1 vote HAD `{Islet + Swiftspear}` (candidate 5), so
the main-1 cast of the haste creature was searched. It tied the land-only candidate 3 in every world
(`T5 T4 T4 T4 T4 T4 T4 T8`): the 1 damage of the attack moves no world's win turn. `nck::Pick`'s exact-tie order is
death turn, land key, cost key, then candidate index, so land-only won on index. Main 2 then cast the creature, on its
sample's plan.value. No change in this group (see the USER question). `MTG_NCK_MAIN2` would not cover it, because main 2
cannot attack. `MTG_DUEL_WINPROB` does not separate it either (both lines win in all 8 worlds).

## The parent's added instances (MBurn-Stompy.md)

- **(a) Face-vs-elf main-2 ties** (G3 seq 34, G6 seq 14, G6 seq 37). The target IS searched: each pin is its own
  candidate (s7fix-burn item 3). Every row was an exact win-turn / no-win tie, and EvalCard is target-blind (face 300 =
  elf 300), so list order (face first) decided. That is the win-turn objective's indifference to disruption, not a
  missing option. `MTG_NCK_MAIN2` would score main 2 on 8 samples and could separate G3 seq 34 (whose vote scored the
  played line worse) and G6 seq 14. G6 seq 37 read `win T6` on every row, because the forecast does not model Stompy's
  Natural Order, so neither lever fixes that one. That needs the opponent forecast to see NO. No change here.
- **(b) No split "kill both elves" candidate** (G3 seq 45). Not a generation defect. CollectActions fans each burn
  cast's target pins independently, and nothing folds two spells' pins together, so every world's own search
  enumerates the split pair. The vote's candidates are the worlds' winners plus one completeness round, and no world
  preferred the split under win-turn: face reached T5 in some worlds, and killing elves never shows as an earlier win.
  Same objective gap as (a). Neither USER lever is likely to cover it, because the gain is Stompy's DELAYED Natural
  Order, which the forecast does not price.
- **(c) No T1 land drop** (G6 seq 5). Main 2 offered only the pass because a land held through main 1 is barred from
  main 2 (`HeldLandBarredFromMain2`, since 2026-09-30). Its premise is that main 1 already searched the land against
  holding it, and here it had: candidates 0 and 2 played Fiery Islet. The defect is the vote's lone-world pick (world
  0's T11), the known set8 item owned by the vote group. It is not a missing option. Re-offering the land in main 2
  would let a one-sample search overrule the K-sample vote, which is the same shape as seq 88. `MTG_NCK_MAIN2` would not
  cover it, because the land is barred either way.

## Which of the review's main-2 instances these fixes address

| instance | addressed here? | would `MTG_NCK_MAIN2` cover it? |
|---|---|---|
| PoP for zero, G3 seq 25 and G6 seq 48 | YES (1a + 1b) | no (every sample ties at T9 / T5, and the tie order is the same) |
| lost prowess, game 1 seq 39-43 | no (main 1's vote picked land-only; the +2 is invisible to win turn) | no (main 2 is after combat; needs the vote / WINPROB) |
| hard-cast Rift Bolt over two suspends, game 1 seq 55 | no (a suspend's eval is 0 by design: "the multi-turn search values the suspend") | possibly, if some sample separates them; otherwise it needs suspend pricing (a judgement change, not made) |
| Fireblast off 2 of 3 Mountains, game 3 seq 88 | no (every row `no win`; Fireblast v=400 against pass v=0, so 1b does not change it) | YES, this is the s7fix-ee 1c shape (main 1's 8-world hold undone by one sample) |
| own-side burn pin / own Wave exile against the appended pass | YES (1b) | -- |

## Unit tests

`test/unit/test_s8fix_burn.cpp` (registered in CMakeLists.txt after test_s7fix_ee.cpp):
- PoP's net value: -200 with 0 opposing nonbasics and our Islet; +400 with 3 Temple Gardens against our Islet; +200
  with no nonbasic of ours; Bolt unchanged at 300;
- the appended idle pass carries value 0, above a -1 own-side plan;
- the after-attackers Bolt menu: both animated attackers offered, and no creature at home.

## USER question

1. **Main-1 vote exact ties: should the vote's last tie key be the plan's value (sample 0's own last key), as
   `LandTieKey` restored the land order?** That would make game 2 seq 9 cast the haste Swiftspear in main 1 and attack.
   But it would also move any non-combat cast (burn) to main 1 on an exact tie, which runs against X-1 ("main 1 only
   when it affects combat"). A combat-aware form (the value only of casts that change this turn's combat) is the
   X-1-consistent version. Default taken: no change (candidate order, as shipped).
