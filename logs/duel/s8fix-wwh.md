# s8fix-wwh: World War Hulk's freed creature, Cyclone's missing / passed windows (set8 Cyclone-Stompy G3 + G6)

Branch `wip/s8fix-wwh` off `origin/wip/ctl-int12` f8d8f09d1 (the set8 binary). Inference only: no build, no unit-test run.
`g++ -fsyntax-only` with the int11 compile_commands flags (src pointed at this worktree, no PCH): rc=0 on
`src/core/EffectHandler.cpp` (SpellEffects.h, HandEntry.h through it), `src/duel/DuelRunner.cpp`, `src/duel/DuelChannel.cpp`,
`test/unit/test_duel_s8fix_wwh.cpp`, `test/unit/test_duel_nckeep.cpp`.
Source review: `logs/duel/set8-review/Cyclone-Stompy.md` (G3 and G6 rows). One single-game replay of
S8__Cyclone__Stompy__02 on the frozen set8 binary with `MTG_FOV_DUMP=1` (small lane, 1 slot): see item 3.

Commits: 74f8b8244 (item 1: Hulk's real cast + units + cards.json), 7121296fc (item 3: `best-alt` log, log only),
629a6423d (item 3: NC return-stamp fix + units + duel-nc.md), then this record. Each is independent; the parent may
cherry-pick any subset (7121296fc touches only DuelChannel.h / DuelRunner.cpp's window log).

| item | verdict | class | default |
|---|---|---|---|
| 1 Hulk chapter I puts the freed creature (no counter window) | RULES BUG, fixed | rules / play change (duel windows; cast counters in every world) | always on (a rules fix, no lever) |
| 2 G6 r4: no after-cast window on Stompy's four spells | NOT A DEFECT: Cyclone held no counter (its only Remand was spent on r2) | - | - |
| 3 G3 seq 29 "Remand scored exactly equal to pass" | misread log (pass prints its own keys twice); Remand really lost 5/8 vs 6/8 alive, on sampling noise: the leaves' X-hand samples differed per candidate (NC keep-evidence stamp cleared on a countered return) | log-only (`best-alt`) + sound NC bookkeeping fix | ON (`MTG_NCKEEP_RETURN_STAMP`, =0 restores) |

## Item 1: World War Hulk chapter I is a cast, not a put

**Mechanism.** `FireSagaChapter(…, 1)` -> `PerformSagaFreeCast` (`src/core/SpellEffects.h`) chose the creature, erased
it from the hand and called `PutCardOntoBattlefield` inside the Saga's resolution. Nothing counted the cast, no on-cast
trigger fired, and in a duel no priority point existed between "cast" and "resolve", so the other side's AfterCast
window (`GameEngine::ResolveStack`, WP10a) never opened. The cards.json bracket justified it with "no opponent to counter
it". In S8__Cyclone__Stompy__02 seq 28-30 Cyclone held Remand + 2 Islands while a free Ghalta (and, through Ghalta's
ETB, an Archdruid) landed; in S8__Stompy__Cyclone__02 seq 51-52 a free Vaultborn Tyrant landed (Cyclone held no counter
there, see item 2).

**Fix (74f8b8244).** New `CastSagaFreedCreature` (SpellEffects.h, just above `PerformSagaFreeCast`), called after the pick
and before the put. It mirrors the house's in-resolution free casts (`CastFromMadness`, `ApplyReboundOption`,
`EffectHandler::PushFreeCast`'s bookkeeping) and `GameEngine::ResolveStack`'s cast points, in that order:
1. `spells_cast_this_turn`, `mv_cast_this_turn` (printed MV), `casts_remaining_this_turn` / `max_casts_after`;
2. the duel replay log line (`CAST_SPELL <creature> free (World War Hulk)`, log only, real duel state only);
3. `FireOnCastTriggers(…, 0)`, `FireProwess`, `FlushNoncombatTriggersAtPriorityBoundary`;
4. the W3-HOLD recorder `duelhook::t_fc_cast_record` (a development forecast records the freed creature as its own
   event, so a counter counterfactual can strike it, and the Saga's event no longer "produces" the creature);
5. ONLY on a duel side's real state (`duelhook::t_priority && duelhook::t_real == &state`): the AfterCast window, then the
   EtbTrigger window for a `self_etb_trigger` creature (Ghalta, Vaultborn Tyrant). A window that changed the state sets
   `duelhook::t_resolution_changed`, so `GameEngine::ResolveStack` drops the committed line after the Saga's resolution
   (the Chain Lightning copy's mechanism). A counter moves the card (`MoveCounteredSpell`: Remand to hand, FoW to
   graveyard) and the function returns false: the creature never enters. The permission is spent with it (it covered
   "the next red or green creature spell", and that spell was cast); the engine never re-reads the grant.
6. Otherwise the put runs as before; the EtbTrigger response's after-resolve part runs right after it.

Also: a creature that cannot be cast is not cast free (`casts_remaining_this_turn == 0` or `AllSpellsCastLocked`), the
permission going unused; both apply to every candidate, so the searched chapter-I rank (`Plan::saga_ch1_choice`,
`MTG_SAGA_CH1_AXIS`) sees the same menu. The searched axis (which creature / decline), the trial-put scoring, the human
chooser and the Terastodon trigger scope are untouched. The window's scorer resolves the pushed-back creature through the
normal `ResolveStack` path on its probe (GenericWindow `cont`), so the leaf is a normal creature-spell resolution.

**Scope.** Valid everywhere, so not gated: the bookkeeping runs in every world (executor and rollout both reach
`PerformSagaFreeCast`, lockstep). The windows are duel-real-state only by construction (no opponent elsewhere). Goldfish
Stompy: the cast now counts (`spells_cast_this_turn`, `mv_cast_this_turn`), which no Stompy card reads, so goldfish play
should be byte-identical except through any state key or tie that includes those counters; accept GT as a play change if
it moves. STATED REMAINDER (D-A1-1 precedent): the card does not sit on `state.stack` while the window is open, so
`PushCastTriggers` (cascade / demonstrate / ripple / cast-trigger extra turn) is not run for it (no red/green creature in a
Hulk list has one), and the control-mode injection counter (`ctrlinject::OnSpellResolving`) does not see it.

**cards.json.** World War Hulk's bracket: the DISCLOSED SIMPLIFICATION paragraph is replaced by the cast description above.

**Unit tests** (`test/unit/test_duel_s8fix_wwh.cpp`, registered in CMakeLists.txt): goldfish cast counts and enters; real
duel state opens AfterCast with the creature off the hand, a Remand-style counter returns it once and it never enters,
`t_resolution_changed` set; an unanswered window lets it resolve; a search copy (`t_real` elsewhere) opens no window but
counts the cast; a spent cast allowance leaves it in hand.

**Repro the build must confirm.** S8__Cyclone__Stompy__02 (seed 10310053 / B 10300053, gi 9752; manifest job from
`build/scratch/duel/set8/manifest.json`): at r3 T3 after Stompy's World War Hulk resolves there must be a THIRD
`[duel-resp] … by=A window after-cast` line, on Ghalta (Cyclone holds Remand + 2 untapped Islands: this time it is the
window that can stop the free 12/12), and the trace shows `CAST_SPELL Ghalta, Stampede Tyrant free (World War Hulk)`.
Whether Cyclone Remands it is the window search's call (it now sees "Ghalta back to hand, chapter I spent" against
"Ghalta + Archdruid on board"). The game diverges from set8 from that point. S8__Stompy__Cyclone__02 seq 51-52: the
Vaultborn cast is now logged as a cast; no window (Cyclone holds no counter).

## Item 2: G6 r4, no after-cast window on Stompy's spells: not a defect

The review's premise is wrong. Cyclone (side B) had **no Remand** on r4: its only Remand was cast on r2 (seq 23,
`window after-cast: Remand -> Elvish Archdruid`) and is in its graveyard from then on. B's hand at seq 46 (Stompy's r4
begins): Brainsurge, Curator of Mysteries, Emrakul, Myriad Landscape, Unpredictable Cyclone x2; graveyard: Ponder x3,
**Remand**, Scalding Tarn. The window gate is `opresp::CounterWindows` (OpponentResponses.cpp: AfterCast only with a
counter or Hexcatcher in hand, or a Hexcatcher / Wanderer / Ranger-Captain in play) plus `OwnActionWindows` (AfterCast for
a cycler only with Unpredictable Cyclone ON THE BATTLEFIELD); neither held, so B named no AfterCast window for Stompy's
r4 (`DuelResponseWindows`, read before the turn) and `windows=2` (the r2 Remand window and the r4 end-step Brainsurge
window) is exactly right. The same false premise is under G6 seq 59-61 ("taps out for Curator, so no Remand on Stompy's
r5"): there was no Remand to hold on r5 either (r5 draw: Curator). Worth telling the review's owner: that row's
"decided the game" verdict does not stand as written.

## Item 3: G3 seq 29, Remand on World War Hulk vs pass

**What the log line means.** `window after-cast: pass [... keys P->B]` prints `pass_score -> best_score`, and when pass
wins `best_score` IS `pass_score` (`exch::Select`, DuelExchange.cpp: best starts at vals[0] and is replaced only by a
strictly better candidate). So every pass logs identical keys: all 14 pass windows in set8's batch.err do. The line never
showed Remand's score; "scored exactly equal to pass on every key" is a misreading. Remand scored at most pass (a strict
loss, or an exact tie that pass wins as candidate 0; no race-tie demotion, which would print "race-tie kept pass").

**Log fix (7121296fc, log only).** `RespSearchResult::alt_score` / `has_alt` (DuelChannel.h), filled in GenericWindow's
`decide_uncapped` from the combined candidate values; a pass now logs `… keys P->P best-alt A]`. No decision reads it.

**The replay (frozen set8 binary, `MTG_FOV_DUMP=1`, one game, byte-identical keys to set8).** Output:
`build/scratch/s8fix-wwh/g3fov/err.txt`. The WWH window scored 16 leaves = K 8 determinisations x {pass, Remand}, in
pairs (the Remand leaf is the one with World War Hulk back in X's hand). Keys per determinisation (outcome/won/tier/clock/
clock2/board/life; outcome 1 = Cyclone alive at the horizon, 0 = dead):

| det | pass | Remand |
|---|---|---|
| 0 | 1/0/1/1/-5/-10/-10 | 1/0/1/1/-5/-38/-1 |
| 1 | 1/0/1/1/-1000/-28/-6 | 1/0/1/2/-1000/-16/-4 |
| 2 | 1/0/1/1/-5/-28/-14 | **0**/0/1/3/-1000/-12/0 (X: Worldly Tutor -> Craterhoof, Cyclone dead r4) |
| 3 | 1/0/1/1/-1000/-38/-16 | 1/0/1/1/-1000/-36/0 |
| 4 | 0/0/1/3/-1000/-16/2 | 0/0/1/4/-1000/-12/2 |
| 5 | 0/0/1/2/-1000/-24/-3 | **1**/0/2/-2/3/-3/-4 |
| 6 | 1/0/1/1/-2/8/-13 | 1/0/2/-1/5/26/-8 |
| 7 | 1/0/2/-2/3/32/-11 | **0**/0/1/3/-1000/-12/0 (X: Craterhoof, Cyclone dead r4) |
| sum | **6**/0/9/8/-4009/-104/-71 (the logged keys) | **5**/... |

So the leaf did see a difference: Remand lost on the FIRST key, 5 dets alive against 6. The leaves model the Hulk denial
correctly (pass: Hulk resolves, chapter I frees whatever the sampled hand holds; Remand: Hulk back in hand, recast on r4).
What decided it is that **the two candidates of one determinisation were played with DIFFERENT hidden X hands**. det 0:
pass's sample was {Turntimber Symbiosis, Forest}, Remand's {Worldly Tutor, Priest of Titania}; det 2: pass {Elderscale Wurm,
Fyndhorn Elves}, Remand a Worldly Tutor line that found Craterhoof; every pair differs. Common random numbers -- "one
seed for every candidate of a window", the premise of comparing K-sample sums -- were broken, so a +-1 death swing from
the samples decided the window, not Remand.

**Mechanism.** `WindowSpace::Leaf` (DuelRunner.cpp) runs `finalize_cont` (pass: the Hulk pushed back on the stack; Remand:
`MoveCounteredSpell` -> `ReturnCounteredSpellToHand` -> `EnterHand(…, Countered)`) and THEN `Determinise(probe, me,
FovDetSeed(seed, d))`. Under nc with mulligan-keep conditioning (`MTG_DUEL_NC_KEEPCOND`, default on), the sample comes from
`nckeep::ConditionedHand`, whose evidence M = the modelled side's public cards carrying `Card::m_priv_hand` (stack,
battlefield, graveyard, exile, known hand). On the pass leaf the Hulk is on the stack, stamped, so in M. On the Remand leaf
`NoteKeepEvidence` (HandEntry.h) had CLEARED the stamp for a `Countered` entry ("a public entry clears it"), so the Hulk,
now a known hand card, was not in M: m dropped by one, the accounting n_open + d = m + f + hu + x invented a put-back
(x + 1), the trial-set cache key changed, and the sampled hand changed with it. The doc's own accounting (duel-nc.md 7.9.3)
counts "private-entry cards now known in hand" in m, and the precedent test "a card cast from the kept hand keeps its hand
mark on the battlefield" exists for exactly this drop-out on the battlefield side.

**Fix (629a6423d; sound, model bookkeeping).** `NoteKeepEvidence`: a RETURN to the hand (`Countered`, `Bounce`, `Recur`) keeps the
stamp the card carried; fresh public entries (reveal, tutor, stage) still clear it. A card that never entered privately has
no stamp and is unchanged. Lever `MTG_NCKEEP_RETURN_STAMP` (DEFAULT ON, `=0` restores the clear) for the parent's A/B.
duel-nc.md 7.9.2 updated. With it, the pass and Remand leaves of this window share M (the Hulk is its last element either
way: stack loop vs known-hand loop, nothing between), so the same key, trial set, hand and library: the comparison is
paired. Units: `test_duel_nckeep.cpp` "a spell countered back to hand keeps its mark, so the window's leaves share one
sample" (60 seeds: identical hidden hand and library) and "bounce / recur / countered keep the mark; a fresh public
entry still clears it". Play change: every NC duel that counters to hand / bounces / recurs a card of a side that is
then sampled; accept it as a play change.

**Stated remainder.** M's ORDER still follows the zone scan, and `ConditionedHand`'s key and `mi` indexing read it in
order; when a candidate moves a stamped card between zones with OTHER stamped cards between them in scan order (e.g. a
bounce of one of several stamped permanents), the multiset is equal but the order is not, and CRN can still break. Sorting
M by card number fixes that soundly but re-realises every conditioned sample in every duel, so it is left as a follow-up
(proposed, not done). Also not covered: the leaf's re-determinisation after `finalize_cont` (a SECOND sample on top of the
decision's `NcModelOf` one) is otherwise candidate-independent; moving it before `finalize_cont` would be another route to
the same pairing but changes every window's continuation sample, so I did not take it.

**Repro the build must confirm.** S8__Cyclone__Stompy__02 seq 29 (r3 T3, Stompy's World War Hulk with Cyclone holding
Remand + Island x2): with `MTG_FOV_DUMP=1`, each det's Remand leaf (Hulk in X's hand) shows the SAME other hidden cards as
the pass leaf before it. The window line now carries `best-alt` keys; expect Remand to win or at least to lose on a paired
comparison. (Item 1 also adds a third window there, on the freed creature, if the Hulk resolves.) The game may already diverge at
seq 27: the Fyndhorn Elves window also had a Remand leaf (a countered return), so its pairing changes too.
