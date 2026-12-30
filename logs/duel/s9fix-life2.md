# Set9 fix group `life2`: life paid for nothing on exact ties (where s8fix-life's twin did not reach)

Agent s9fix-life2, 2026-12-29. Branch `wip/s9fix-life2` off `origin/wip/ctl-int13` (e5f3cc098). Inference only: no
builds, no unit-test runs. Every changed file passed `g++ -fsyntax-only` (flags from ctl-int11's compile_commands.json).
Single-game replays on the set9 binary through the small-job lane: listed per item.

Inputs: `logs/duel/set9-review/{EE-Stompy,EE-Merfolk,EE-MBurn,MBurn-Merfolk,Cyclone-MBurn,Cyclone-Merfolk}.md`,
`logs/duel/s8fix-life.md` (the life twin, `src/ai/LifeTwin.h`).

USER ruling this group rests on (verbatim): "For regular non-basics you play them whenever it is convenient, taking
advantage of cases where we don't need the mana in particular. ... In a deck with shock lands we may choose to be a bit
cautious, but it would be rare to hold back on casting things to avoid the 2 damage. Either way the search can make the
decision as to whether we should hold back to save the life as the damage should be taken exactly when we need to take
it to play our spells."

Note on the flag name: the s8fix-life lever is `MTG_LIFE_TWIN_TIE` (DEFAULT ON) in the code; the brief's
`MTG_DUEL_LIFE_TWIN_TIE` is the same lever. `MTG_DUEL_LIFE_TIE` (OFF, the USER's call) is untouched.

## Summary

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 Wild Growth host | FIXED | `OwnLand` reads a hand / library card's land-ness off its definition (placeholders have empty type masks) | tie order (keying bug), ON under `MTG_LIFE_TWIN_TIE` |
| 2 dig-tagged Horizon lands | FIXED | the twin key drops the DECLARED dig; twins must match the REALISED dig | tie order, ON (under `MTG_LIFE_TWIN_TIE`) |
| 3 pass root, T1 Forest | FIXED (same root cause as item 1) | as item 1; the FSLineWin inclusive cut and the item 4 hold then reach the Forest twin | as item 1 |
| 4 Sink into Stupor land face | FIXED | the life-twin HOLD: an in-horizon win that spent life is held for its cheaper twins | tie order's completeness, ON (`MTG_LIFE_TWIN_HOLD`) |
| 5 Grove upkeep {1} off the Wild Growth land | FIXED | the upkeep payment spares a land Aura's host when a dominated plain land can pay | payment dominance, ON (`MTG_UPKEEP_SPARE_AURA_HOST`) |
| 6 Exploration extra drop, untapped Temple Garden | analysed; mechanism narrowed to two candidates, not fixed | diagnostic only (`MTG_LIFE_TWIN_TRACE` prints the shock pin, the fetch target and `t_land_life`) | - |
| 7 two Grove tutors for the same card | analysed, not changed | proposal below | |
| 8 Cyclone T1 Steam Vents | analysed: not a twin, no option was missing | none | |

## Items 1 and 3: an Aura on a land still in hand or library kept its card number in the twin key (FIXED; ON)

**Item 1, S9__EE__Stompy__02 seq 31-32** (r3, A main 1, no land on the battlefield, Temple Garden #42 and Forest #18 in
hand, Wild Growth #50). All 8 worlds were no-win, so the play fell to the fallback SolveWithLookahead. Replay r1 (set9
binary, `MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=3 MTG_TRACE_SOLVE_BOARD=1 MTG_DUEL_STOP_AFTER_ROUND=3`,
`build/scratch/s9fix-life2/r1/`) reproduced it exactly. Its top-level block, every sub-depth 0-4:

    spells[Wild Growth]  val=100  win=16  tb=9223372036853727227  all=[land:Temple Garden;k0:Wild Growth,]
    spells[Wild Growth]  val=100  win=16  tb=9223372036853727227  all=[land:Forest;k0:Wild Growth,]
    <pass> x3 (Temple Garden, Forest, no land)                     win=16  same tb
    -> COMMITTED spells[Wild Growth]  (the Temple Garden one: 17 -> 15)

So the two plans tied on every key above the life twin, and the twin order did not fire.

**Item 3, S9__EE__Merfolk__02 seq 9-11** (r1, A main 1: Windswept Heath cracked for an untapped Temple Garden, 1 + 2
life, + Wild Growth, with a basic Forest in hand). Replay r2 (`MTG_FS_ROOT_DUMP=1 MTG_FS_ROOT_DUMP_SIM=1
MTG_DUEL_STOP_AFTER_ROUND=1`, `build/scratch/s9fix-life2/r2/`): in the real worlds the pass root scored
`Windswept Heath(x1) + Wild Growth->#43` (the fetched Temple Garden) at T6 where one exists, and then
`Windswept Heath(x1) + Wild Growth->#19` (the fetched basic Forest, 1 life), `Forest: Wild Growth->#17` (0 life) and
`Temple Garden[rad]: Wild Growth->#41` all read `tail win=16`: the STRICT cut (`no better than T6` in the why record),
never the life twin's inclusive one. The review's three FSLineWin-root instances (R13__EE__Merfolk__02 seq 10,
S9__EE__Merfolk__02 seq 9, S9__Merfolk__EE__02 seq 4) are all this shape: an Aura (Wild Growth / Utopia Sprawl) on the
land just played or fetched.

**Mechanism (both).** `lifetwin::SpellsKey` keys an Aura whose target is one of OUR lands as `@land` (so Wild Growth on
the shock and on the basic are one play), using `lifetwin::OwnLand(root, n)`. For a card in HAND or LIBRARY that test
was `c.IsLand()` on the zone's `Card`. In real play a hand / library Card is a name-only placeholder
(`DeckLoader::MakePlaceholder`): its type masks are empty, so `IsLand()` is false for every land there. The battlefield
test (a real `Permanent`) was right; the hand / library tests never matched. So `Wild Growth@42` and `Wild Growth@18`
(or `@43` / `@19` / `@17` for fetched lands) kept their card numbers and were never twins, at all three sites: the
SolveWithLookahead fallback (item 1), the FSLineWin pass root's inclusive cut and tie (item 3) and the vote's twin bit.
The s8fix-life unit test built its hand with FULL card definitions (`CardLt` copies `d->card`), which hid it. This is
also why the review saw the twin work at the no-win fallback (S9__EE__Merfolk__00 seq 22: Presence, no Aura) and fail
for every Aura-on-a-land case.

**Fix.** `lifetwin::ZoneCardIsLand` reads a hand / library card's land-ness off its definition
(`CardDatabase::LookupCached`; a card the database does not know keeps its own masks), and `OwnLand` uses it for those
two zones. Nothing else changes: the twin order, the inclusive cut and the item 4 hold now see these plans as twins.

**Kind.** A keying bug in an existing tie order (`MTG_LIFE_TWIN_TIE`, DEFAULT ON; `=0` restores the old order
everywhere). Orders exact ties only; nothing is removed.

**Expected set9 changes.**
- S9__EE__Stompy__02 seq 31: the fallback commits `Forest + Wild Growth` (EE stays at 17).
- S9__EE__Merfolk__02 seq 9: each world searches `Forest: Wild Growth->#17` (and the basic-fetch line) at the inclusive
  cut behind a T6 shock line; where the Forest line reaches the same turn it takes the world's proposal (0 life against
  3), and the vote's twin bit orders any exact tie. Where the Forest line is really slower on a world (the Temple
  Garden's W matters), that measured difference stands, per the USER ruling.
- R13__EE__Merfolk__02 seq 10 and S9__Merfolk__EE__02 seq 4 (the same T1 Temple Garden + Aura with a Forest in hand):
  as seq 9.
- R13__MBurn__EE__02 seq 67-77 (item 7's crack for an untapped Temple Garden): no Aura there, so this fix does not cover
  it; see item 7.

**Repros (combined build).**
1. S9__EE__Stompy__02, round 3, A main 1, as r1 above: the top-level block commits the Forest plan; A is at 17 after its
   turn. With `MTG_LIFE_TWIN_TRACE=1` (new, print only) the `[life-twin] swl` line for the Forest candidate shows
   `order=-1 better=1`.
2. S9__EE__Merfolk__02, round 1, A main 1 with `MTG_LIFE_TWIN_TRACE=1`: `[life-twin] fs ... same_key=1` lines for the
   Forest and basic-fetch plans; the played land is the Forest when its line ties.
3. `MTG_LIFE_TWIN_TIE=0` restores the set9 plays (the control arm).

**Test.** `test/unit/test_duel_lifetwin.cpp`, "a hand or library land is a land, though its Card is a placeholder"
(placeholder hand and library cards, built as `MakePlaceholder` builds them).

**New diagnostic.** `MTG_LIFE_TWIN_TRACE` (print only, default off; `lifetwin::TraceOn`): SolveWithLookahead prints the
two records of every equal-win-turn comparison (`[life-twin] swl`), the FSLineWin pass root every equal in-horizon win
(`[life-twin] fs`), and the vote every candidate's record (`[life-twin] vote`), each with the key's text
(`lifetwin::SpellsKeyText`). Without it, the set9 traces could show that the twin did not fire but not which field
differed.

## Item 2: dig-tagged Horizon lands never paired (FIXED; tie order, ON)

**Mechanism.** `lifetwin::SpellsKey` (src/ai/LifeTwin.h) keyed `Plan::dig_choice` (`#dig2` / `#dig0` / `#dig-1`). A
Horizon land (Waterlogged Grove, Fiery Islet: `sacrifice_draw_cost`) is a dig source, so every plan that drops one is
fanned into a dig BASE (`dig_choice` 2: the provider's dig gate runs) and its no-dig sibling (0). A plan that drops a
basic has no dig source (-1). So `Grove + Master dig` (base) and `Island + Master` (-1) were never twins. Where the base
did not dig, the dig fold (`DigFoldMemo`) declines the no-dig sibling on that world, so the base is the ONLY candidate for
"Grove + Master" and the twin bit could never reach it. Set9: R13__MBurn__Merfolk__01 seq 29 (cand 0 `{Grove + Master
dig}` exactly tied cand 5 `{Island + Master}` T4 T4 T4 T5 T4 T5 T5 T4 and won on index; only cand 8, the no-dig sibling,
took the twin bit; Merfolk died at exactly 0), R13__Merfolk__MBurn__02 seq 10 (all 8 worlds `{Grove + Tide Shaper dig}`;
FSLineWin's `life_tie` key mismatch, so the Island line was searched with the strict cut), S9__MBurn__Merfolk__01 seq
32-37 (`{Islet + Bolt dig}` tied `{Mountain + Bolt}`), Cyclone-MBurn's `{Islet + Swiftspear dig}` vs `{Mountain +
Swiftspear}` at T4 x8.

**Fix.** The DECLARED dig is out of the key; the REALISED dig is in the twin test:
- `SpellsKey` no longer emits `#dig`.
- `lifetwin::RootCost::dug` (new): whether the root apply's cycle / sac-to-draw loop ran (`g_apd_last_dug`, which
  `ApplyPlanDirect` publishes on every exit and the etb fold republishes for a skipped apply). `Twins` requires equal
  `dug`. A base that dug drew a card, a different play from a plan that did not; a base that did not dig made exactly the
  plays of the basic's plan.
- Stamped at all three sites: FSLineWin's pass root (`p_dug`, after the root apply; a breakpoint node child ORs the
  prefix's), `SearchLine::root_dug` for the vote (AIEngine NC-K `twin_rc`), and SolveWithLookahead (`root_dug`,
  `pass_best_dug`). A combat-pin share variant applies nothing itself; it takes its base's realised dig (`cp_dug`,
  recorded beside `cp_cache`), so the share does not take it out of the twin order.

**Kind.** Part of the life twin's tie order (`MTG_LIFE_TWIN_TIE`, DEFAULT ON, `=0` restores the old order everywhere).
It orders exact ties only; nothing is removed. Duel sides only.

**Expected set9 changes.** R13__MBurn__Merfolk__01 seq 29: the vote's exact tie goes to `{Island + Master}` (Merfolk at
11 -> 12 after r2, i.e. alive at 1 where it died at 0). R13__Merfolk__MBurn__02 seq 10: worlds whose Grove base did not
dig propose `Island + Tide Shaper` (inclusive cut, equal win turn, 0 life). S9__MBurn__Merfolk__01 seq 32: the tie goes
to `{Mountain + Bolt}` when the Islet line paid life at its root (an Islet tap for Bolt); where both paid 0 at the root
(the Islet's pain only in main 2) there is no order to give (see "not covered").

**Not covered.** A land-only twin whose pain comes in MAIN 2 (S9__MBurn__Cyclone__00 seq 6-7: `{Islet}` vs `{Mountain}`
tied exactly; Lavamancer was paid by the Islet in main 2). Both roots spent 0 life, so they are twins with equal life.
Pricing the turn's later main would need the line's end-of-turn life stamped beside the root's, and the twin key to cover
the main-2 plays too. Under the USER ruling the Islet "whenever convenient" is fine on a turn whose mana is all used
either way, so I left it.

**Repro (combined build).** R13__MBurn__Merfolk__01, round 2, B main 1, `MTG_NCK_TRACE=1`: the vote's played candidate
is `{land=Island + ...Master...}`; `MTG_LIFE_TWIN_TIE=0` restores cand 0 (the control arm).

**Test.** `test/unit/test_duel_lifetwin.cpp`, "the declared dig is not the play; the realised dig is".

## Item 4: Sink into Stupor's land face for 3 life with a basic Island in hand (FIXED; ON)

**Mechanism.** S9__Cyclone__Merfolk__01 seq 24, every world: `passes: ... 3=d3/no-leaf/1 opts/win T4*`. At T2, depth 3,
a T4 win is IN-HORIZON (turn + depth - 1 = 4). FSLineWinBody's in-horizon exit (TurnSolver.cpp, "Stop at the first
VERIFIED win") either returns at once, or, on a duel pass root with the progress tie on (`FsProgressTieOn`, DEFAULT ON),
HOLDS the win and then SKIPS every later plan whose opponent life is no lower (`prog_pending && p_opp_life >= prog_life`).
A life twin leaves the opponent exactly as low, so it is skipped before its tail: the pass scores ONE option, and the
life twin's inclusive cut (s8fix-life) never runs. The ID-hint hold (`idh_pending`) has the same shape: once the
lower-index plans are tried, `p_pos > idh_rot` breaks the loop. `Sink into Stupor/back[rad]: Master` (3 life) was the
hinted plan; `Island: Master` was never scored at d3.

**Fix: the life-twin HOLD** (`lifetwin::HoldOn`, `MTG_LIFE_TWIN_HOLD`, DEFAULT ON; FSLineWinBody `life_hold_root`,
decision pass root only: `g_rollout_nest == 0`, duel side, `MTG_LIFE_TWIN_TIE` on). When the incumbent's root apply spent
our life (`best_twin.life_lost > 0`) and its win is later than this turn:
- the progress tie's skip spares a plan that is the incumbent's cheaper twin (`&& !life_tie()`);
- without the progress tie, the in-horizon exit holds the win (`life_pending`) instead of returning;
- past an ID-hint hold's range the scan goes on (`life_past_idh`) instead of breaking;
- under either hold, every plan whose `SpellsKey` differs is skipped BEFORE its apply, and every plan that after its apply
  is not a cheaper twin (`life_tie()` false: more life, a drop, another cast count, another dig) is skipped before its
  tail -- an in-horizon win is the global minimum, so those could only tie, and a tie keeps the incumbent;
- the held end returns exactly as the first in-horizon win would have (or takes the COMPLETE-NODES break).
A twin that ties replaces the incumbent through the existing `drop_tie_wins` (which includes `life_tie`).

**Kind.** Completeness of an existing tie order: it adds searches of twins only, removes nothing, and leaves the idle
pass alone. Cost: the applies of the later plans sharing the incumbent's key, and their tails at the inclusive cut, only
at a decision root whose in-horizon win spent life. DEFAULT ON (`=0` restores the immediate return).

**Expected set9 changes.** S9__Cyclone__Merfolk__01 seq 24: each world's pass 3 scores the Island twin too, ties T4, and
proposes `Island: Master` (Merfolk at 20, Sink kept as a spell). The EE-Merfolk game 6 seq 45 instance is a THIS-TURN
kill (10 damage was lethal): the hold deliberately does not apply to a this-turn win (life after a kill is worth
nothing), so that play is unchanged and harmless.

**Repro.** S9__Cyclone__Merfolk__01, round 2, B main 1: the played land is the Island, B's life stays 20; the why record
shows pass 3 with more than one option. `MTG_LIFE_TWIN_HOLD=0` restores the set9 play.

## Item 5: Sterling Grove's upkeep {1} paid with the Wild Growth land (FIXED; ON)

**Mechanism.** `AIEngine::CastUpkeepTutor` (the Grove branch; executor and rollout both reach it) pays the {1} through the
shared payer `TapForCost` with no knowledge of the turn ahead. The payer's ladder took Forest #18 (Wild Growth: taps for
2). The bonus G floated and emptied with the upkeep step, and main 1 had Plains, Plains, Forest: 3 mana for Opalescence
(4). The only Opalescence line was `Wooded Foothills(x1) + Opalescence`, cracking for an untapped Temple Garden (3 life):
R13__EE__Stompy__00 seq 60-65, R13__Stompy__EE__00 seq 75-79 (and set8 game 1 seq 82-86).

**Fix.** `upkeeppay::AuraHostSitOut` (new header `src/ai/UpkeepAuraHost.h`), used by the Grove branch: for a
generic-only cost, when a land with a live land-Aura bonus is untapped and a plain, painless, non-depletion, one-mana land
whose colours ONE such host also makes is untapped, every other untapped permanent of ours sits out (tapped for the
call, restored after) and the payer chooses among the dominated lands. If they cannot pay, the plain payment runs as
before. Dominance: tapping the plain land leaves the host (its colours plus the bonus), tapping the host leaves the plain
land (a subset of its colours), so the remaining supply is a superset for anything the turn can cast. One host per
dominated land on purpose (two hosts' colour union is not a superset: a G/W dual spared for a Forest host and a Plains
host leaves one W where tapping a host leaves two). The Plains are NOT dominated by a Forest host (W), so they are never
chosen over the host by this rule: in the set9 board the Forest #20 pays, leaving Forest+Wild Growth, Plains, Plains = 4
with WW for Opalescence.

**Kind.** Mana payment ORDER (the standing payment exemption) restricted to a provably dominated tap. DEFAULT ON
(`MTG_UPKEEP_SPARE_AURA_HOST=0` restores the old payment). Not duel-gated: it is a payment dominance, valid in any game
(goldfish smoke can move where an Aura deck pays a Grove upkeep; accept as a play change).

**Expected set9 changes.** R13__EE__Stompy__00 seq 60: the {1} is paid by Forest #20; seq 63-65: Opalescence off Forest +
Wild Growth, Plains, Plains, the Foothills uncracked or cracked later (EE at 17, not 14). R13__Stompy__EE__00 seq 75-79
the same (EE at 19, not 16).

**Repro.** R13__EE__Stompy__00, round 5, A upkeep + main 1: the upkeep log shows Forest #20 tapped, #18 untapped into
main 1, and no `ABILITY Wooded Foothills` before Opalescence. `MTG_UPKEEP_SPARE_AURA_HOST=0` restores set9.

**Test.** `test/unit/test_duel_lifetwin.cpp`, "upkeep {1} spares a land Aura's host ...".

## Item 6: Exploration's extra drop, Temple Garden untapped with nothing cast after it (analysed, NOT fixed)

S9__Merfolk__EE__02 seq 53 (r4, B = EE main 1, life 9; board Temple Garden x2, Forest, Wild Growth x2, Presence,
Parallax Wave, Utopia Sprawl, Exploration; hand Opalescence, Temple Garden, Wooded Foothills). Windswept Heath was this
turn's first drop (seq 44, cracked at seq 49); Exploration's extra drop is the last one. Presence drew the Foothills at
seq 51, and the re-solve played Temple Garden untapped (9 -> 7) with nothing cast after it.

Replay r3 (set9 binary, `MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=4 MTG_TRACE_SOLVE_BOARD=1`,
`build/scratch/s9fix-life2/r3/`, stopped once the window was logged) shows the re-solve's top level, 12 candidates:

    <pass>  land:Temple Garden            + 3 variants with a Parallax Wave activation
    <pass>  land:Wooded Foothills         + 3 variants with a Parallax Wave activation
    <pass>  land:(none)                   + 3 variants with a Parallax Wave activation
    sub_depth 0: every row win=16, the same leaf (the no-land rows one leaf point apart); sub_depth 1: every row T6
    -> COMMITTED <pass> land:Temple Garden

**What is established.** Only ONE Temple Garden entry per group was scored, so the shock's pay / tapped pair had been
reduced to one entry before the ranking; the land-less pass and the Foothills rows tied it exactly. The twin key cannot
pair the land-less pass with a land drop (`L0` vs `L1`: "whether a land is dropped at all" is a different play by
design), so the only twin the order could use was the Foothills drop.

**What is not.** The trace does not print the shock pin or the life spent, and the replay budget is spent. Two
mechanisms fit everything seen:
1. The duel land-timing model was live (`duelhook::t_land_life`): both pins were enumerated and `DuelLandTimingFold`
   kept only the TAPPED one (no drop stays open after this land, so the fold's extra-drop exemption does not apply). Then
   the search scored a tapped Temple Garden (0 life, so no twin order against the held Foothills), and the executor's
   drop paid 2 life: an executor / search mismatch on the pin.
2. The model was NOT live in this mid-turn re-solve: no pins (`LandShockPayPinned` needs `t_land_life`), the Temple
   Garden took the engine's always-pay rule in the search as in the executor, and the Foothills took the non-duel
   crack-on-play (into a paid Temple Garden: 3 life, which the twin order correctly ranks BELOW the 2-life shock).
The first is a correctness bug in the pin's execution; the second is the timing model missing from a re-solve. Either
fix belongs outside this group's tie-order scope, and picking one blind would be a guess.

**What I added.** `MTG_LIFE_TWIN_TRACE`'s SolveWithLookahead line prints each record's `rad` (the shock pin), `fetch`
(the crack target) and `land_life` (`t_land_life`), so one traced run on the combined build settles it:
S9__Merfolk__EE__02, round 4, B main 1, `MTG_LIFE_TWIN_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=4`, the `[life-twin] swl T4`
lines whose land is Temple Garden. `land_life=0` -> mechanism 2; `rad=0` with the game then paying 2 -> mechanism 1.

**USER ruling it touches.** The play is exactly what the ruling forbids ("the damage should be taken exactly when we need
to take it to play our spells"). No question for the USER: it is a defect either way.

## Item 7: two Sterling Grove tutors for the same Enchanted Evening (analysed, NOT changed)

R13__MBurn__EE__02 seq 67-77, EE at 7 on a one-sample no-win plateau (`[search] B T5 main1 d5: pass 1, 19 scored; chose
no cast (no win)`, every row the same leaf, `v=2`). The chosen plan activates both Groves (each `>Enchanted Evening`) and
pays each {1} by cracking a Wooded Foothills for an untapped Temple Garden (7 -> 1).

- **Why the busy plan:** on a no-win plateau where every leaf is equal, the last key is `plan.value`, one point per
  activation. A plan with one activation (or none) has a lower value and loses. It is not a life twin of the
  two-activation plan (different plays), so the twin rule cannot order them.
- **Is the second activation a dominated no-op that should fold?** Its effects are: pay {1}, sacrifice the second Grove,
  shuffle the library and put the same Enchanted Evening back on top. To a non-clairvoyant player the shuffle of the
  unknown rest is no change, so the activation equals "sacrifice Grove #2 for {1}". That is dominated by not activating
  EXCEPT where losing the Grove is itself useful: its shroud on our other enchantments (it blocks our own Auras / O-Ring
  targeting them), an enchantment count, a leaves-play trigger. So a fold here is not provably sound in general; it is a
  narrowing. **Proposal (not implemented, it is a prune the USER must agree to):** in the EE provider, drop a SacTutorTop
  whose tutor target is the card an earlier SacTutorTop of the SAME plan already put on top, unless the plan casts a card
  that targets one of our enchantments after it. It needs an A/B on EE's pairings before it could be adopted.
- **The 6 life:** the crack target is the unpinned crack's front pick (an untapped Temple Garden), on a plateau where the
  basic-fetch pins tie exactly. With the s8fix-life twin order at SolveWithLookahead, a basic-fetch pinned twin of the
  same two activations should have taken the tie. Item 1's cause (an Aura host in hand / library) does not apply to
  this plan (no Aura), so why the twin did not order it here is not known from the set9 trace; the
  `MTG_LIFE_TWIN_TRACE` lines on the combined build will name the field (R13__MBurn__EE__02, round 5, B main 1).

## Item 8: Cyclone T1 Steam Vents shocked to cycle Curator (analysed: not a twin, no option was missing)

S9__MBurn__Cyclone__02 seq 5. Every world's root DID score the tapped Vents and the Bluffs:
`Steam Vents[no-rad]: (nothing)`, `Cascade Bluffs: (nothing)`, `(defer)`, each "no better than T6" (world 1) behind
`Steam Vents[rad]: Curator of Mysteries`. The vote's candidate set is the worlds' proposals plus `<pass>`, and under the
1v1 land timing model (`DuelLandTimingFold`: a shock / land not needed in main 1 is played in the last main) `<pass>` IS
the "land later, untapped or tapped as needed" line. The vote: cand 0 `{Vents #rad1 + Curator}` T8 T6 T5 T7 T4 nw T7 nw
against `{<pass>}` T8 T7 T6 T7 T4 nw T7 nw: both 6/8, and the cycle is one turn faster on worlds 1 and 2 (the card drawn a
turn earlier). That is a measured difference between different plays, so neither the twin order nor any exact-tie rule
applies; per the USER ruling the search decides whether to hold back to save the life. The one-turn differences on two
worlds may be search noise (the noise-edge theme of s8fix-life item 2 / s8fix-vote's re-score), but nothing about the
options was missing. No change.
