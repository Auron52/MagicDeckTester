# s12fix-deck3: set 11 FIX-QUEUE #39-#41 (Merfolk Sink on Wave, EE Presence pass, Cyclone main-1 cycle)

Branch `wip/s12fix-deck3` from `wip/ctl-int13kf` (6fa7ac7463). Not built (inference + one lane replay + a syntax check).
Unit tests: `test/unit/test_s12fix_deck3.cpp` (registered in CMakeLists.txt). Repro manifests (one job each, stop round
set): `build/scratch/s12fix-deck3/repro/r39.json`, `r40.json`, `r41.json` (copies of the set-11 jobs from
`build/scratch/duel/set11/manifest.full.json`). Run each as the FIX-BRIEF recipe says, with `--cards-json
build/scratch/duel/set11/cards.json`.

## Item 1 (#39): Merfolk casts Sink into Stupor on Parallax Wave in its own main 1

**Evidence.** `AB__CH__EE__Merfolk__00` r4 seq 41: all 8 NC-K worlds proposed `{land=Secluded Courtyard + Sink into
Stupor -> Parallax Wave}` as **"win T4"**. EE then (seq 43, its after-cast window) spent the Wave's counters exiling
Kumena's Speaker, Lord of Atlantis, Master of the Pearl Trident and Merfolk Mistbinder; they came back summoning sick and
no attack happened. EE recast the Wave (r4 seq 49) and the same thing happened at r5 seq 53.

**Is the off-turn cast offered?** Yes. `OpponentResponses.cpp` section 6 (c) offers Sink's permanent mode at the END
STEP (and after attackers, at an attacker), ordered by the E1 threat tiers (a TEMPORARY answer prefers a Wave holding our
cards). It was never available here: at EE's r3 end step Merfolk had two lands, both tapped for Mistbinder + Master;
r4 the Sink was spent in main 1.

**Root cause (searching side).** The own-turn search's model of EE's Wave (`DuelDefenderModel.cpp`
`ApplyDefenderAttackerExile`, USER 2026-12-13 "Yes, it should") acts only in the rollout COMBAT. A removal of the Wave
projection in the search (`TurnSolver.cpp` ApplyPlanDirect's single-target bounce branch, `BounceOpponentNonlandAt`)
just took it away, so "bounce, then swing into an empty board" scored a T4 kill that the real EE answers for free (a
leaving Wave's counters are lost anyway). The opponent side (EE's response) was correct.

**Fix A (sound model, DEFAULT ON): `MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE`.** `dueldef::ApplyDefenderWaveRemovalResponse`
(DuelDefenderModel.cpp): when our search/rollout removes the defender's charged fade-exile projection, with the spell on
the stack the Wave first exiles our creatures (tokens first, then, before combat only, every creature that could still
attack this turn and has no haste, highest combat power first; one counter each, LINKED), so the bounce's leave trigger
returns them as new, summoning-sick objects. With the Wave + Opalescence loop live, every targetable creature is exiled
for good (as the combat model does). Called from ApplyPlanDirect's bounce branch (Sink / Boomerang) and Force of Vigor's
resolution (its pinned targets), never on the real state (`duelhook::t_real`: the real window answers there). Nothing is
removed from the search; only the outcome is priced. Stated gaps: only the removed Wave's counters answer; the loop's
self-exile dodge is not modelled; other removal paths (destroy-target spells, tuck) are not hooked (no small-set deck
holds one that hits a Wave besides Force of Vigor).

**Fix B (lossy provider restriction, DEFAULT OFF): `MTG_DUEL_SINK_WAVE_EOT`** (`MerfolkDuel::CollectedActionAllowed`,
search enumerations only like the Vial-windows rule). Merfolk's own-turn bounce of the other side's charged Wave
projection is not offered when it buys nothing this turn: in MAIN 2 always, in MAIN 1 when the Wave's counters cover
every creature of ours that could attack (Fix A would exile them all). With fewer counters than attackers the main-1
bounce stays (it clears the way for the surplus). The end-step cast stays offered; so do the spell mode and "do nothing
more". Census: `MTG_DUEL_SINK_WAVE_EOT_CENSUS=1` prints `[sinkwave-census] job=.. site=main1|main2 verdict=drop|would
n=..` (works with the lever off: `would`).

**Why B is lossy (USER question Q1 below).** Waiting gives EE a turn: a Sterling Grove then shrouds the Wave (no end-step
target at all; EE held two Groves at r4), or an Opalescence makes the loop live (the end-step bounce is answered by the
for-good loop). Sink's spell mode can still bounce the Opalescence / Grove SPELL in their after-cast window.

**Tests.** `s12fix-deck3 item 1` cases: the set-11 board (5 counters, four Merfolk) -> 4 exiled, counter 1 left, they
return summoning sick after the bounce; bounded by counters (2 -> 2 exiles); nothing after combat / for a tapped or sick
creature / an empty Wave / a non-duel state / a non-Wave target; `SinkWaveWaitsForEndStep` true/false cases; defaults.

**Repro.** `r39.json` (`AB__CH__EE__Merfolk__00`, stop after round 5; b_flags kept from the set-11 job). Expected with
Fix A: at r4 seq 41 no world reports the Sink line as "win T4" (the trace's `[fd] B T4 NC-K world k` proposals). Whether
the vote still casts the Sink in main 1 is the search's call. With `MTG_DUEL_SINK_WAVE_EOT=1` as well: no main-1/main-2
Sink on the Wave at r4 (and r5); if Merfolk keeps {1}{U}{U} open, the end-step window offers `Sink into Stupor ->
Parallax Wave (opp)` at EE's end step.

## Item 2 (#40): EE passes with 3 mana and Enchantress's Presence in hand

**Evidence.** `ctl__EE__Stompy__01` r2 seq 14 (set 11 ran int13j): hand Presence, Force of Vigor, Forest, 3x Wooded
Foothills; board Forest + Utopia Sprawl. Vote (8 worlds): cand 0 `{Forest + Presence}` nw T9 nw nw T8 nw nw nw; cand 1
`{land=Wooded Foothills}` nw nw nw nw T7 nw T8 nw (PLAYED); cand 2 `{Foothills, crack, Presence}` nw nw nw nw nw nw T7
T8; pass nw nw nw nw T9 nw T8 nw. All 2/8 worlds; cand 1 led on summed turn. Under int13j there was no land-only
idle yield, so the land-only lead stood.

**Root cause in int13k-f (the base; s12fix-vote added the land-only yield).** The yield from a land-only lead admits
only rivals with the SAME land decision (`nck::ExtendsLandOnly`), and three USER-ruled rules then block every Presence
line:
1. cand 2 (Foothills + crack + Presence) carries the **life twin's "life spent for nothing" bit** (cand 0 makes the same
   plays on a basic Forest), so `cost_nolife != 0` marks it "useless or worse";
2. cand 0 (Forest + Presence) drops another land, so ExtendsLandOnly refuses it;
3. both carry **`holdhint::kInstantAnswer`**: Force of Vigor (instant, role removal) stays in hand. But it costs
   {2}{G}{G} and EE has 3 mana this turn (and off-turn FoV is free by its pitch), so nothing is being held up.
The combination leaves the land-only pass standing, against the USER's "do nothing should usually lose out" and the
USER's EE order (Presence first).

**Fix 2a (DEFAULT ON): `MTG_HOLDHINT_ANSWER_PAYABLE`** (`duel/HoldHints.h`): kInstantAnswer counts an instant answer only
when its mana cost fits the side's mana this turn (`AvailableManaPool` total + 1 for an open land drop with a land in
hand) and it has no pitch alternative cost (`pitch_alt_cost_color`). It is the hint's own definition ("mana held up for
it").

**Fix 2b (DEFAULT ON): `MTG_NCK_IDLE_TWIN_EXTENDS`** (`holdhint::TwinExtends`, called in AIEngine's idle-yield block):
a candidate that is a STRICTLY CHEAPER life twin (LifeTwin.h: the same plays, another mana base) of a rival that extends
the land-only lead extends it too. So cand 0 becomes the rival (equal wins, not consistently beaten: lead better in
worlds 4 and 6, cand 0 in world 1) and is played. Order among equal-wins candidates only.

Both are reconciliations of USER-ruled defaults (idle yields, life twin, hold hints); they change play, so the parent
should accept them as play changes (repro + the usual tiers).

**Tests.** `s12fix-deck3 item 2` cases: FoV with 2-3 mana is no held answer, with 5 it is; the lever off restores the old
read; Force of Will never needs held mana; TwinExtends admits the cheaper twin and the set-11 values then yield to cand 0
(and return -1 without the fix); lever off / pricier twin / non-twin admit nothing.

**Repro.** `r40.json` (`AB__ctl__EE__Stompy__01`, stop after round 2). Expected: EE r2 plays Forest and casts
Enchantress's Presence (not Foothills + pass).
**Replay on the int13k-f binary (base, no fix; `MTG_NCK_TRACE=1 MTG_LIFE_TWIN_TRACE=1`, lane 1 slot, ~25 min):** the
defect reproduces. EE T2 vote: cand 0 `{Forest + Presence}` wt nw 9 nw nw 8 nw nw nw; cand 1 `{land=Wooded Foothills}` nw
nw nw nw 7 nw 7 nw (PICKED, `yield=0`); cand 3 `{Foothills, crack (#lsp1), Presence}` nw nw nw nw nw nw 7 8; pass 1/8.
Life-twin records: c=0 lost=0 and c=3 lost=3 share the SpellsKey `L1 ... + 0:Enchantress's Presence` (twins; c=3 carries
the waste bit). With 2a + 2b: cand 0 is admitted (cheaper twin of the extending cand 3), has no hold hint (TurnMana 3 <
Force of Vigor's 4), wins 2 = 2, and the lead is not consistent over it (lead better in worlds 4 and 6, cand 0 in world
1), so the yield plays cand 0: Forest + Enchantress's Presence.

## Item 3 (#41): Cyclone cycles Curator of Mysteries at sorcery speed in main 1

**Instances.** (a) `ctl__Cyclone__Merfolk__01` r1 seq 8: T1 Island + Curator cycle ({U}, the last mana) over T1 Ponder;
vote: Ponder 6/8 `T6 nw T8 T8 T8 T7 T7 nw`, Curator 6/8 `T5 nw T8 T7 T7 T7 T9 nw` (PLAYED on summed turn), pass 4/8.
(b) `vADK__Cyclone__Stompy__01` r2 seq 14 (the A/B arm, not ctl): after Scalding Tarn (cracked) the Curator cycle won
9/16 against pass 8/16 with {1} left after it.

**Verdict.** (a) is a mild misplay in context: no Cyclone out (no walk: the USER's exception does not apply), the land
drop is spent, and no mana is left to use the draw this turn, so cycling at Merfolk's end step (offered:
OpponentResponses section 6 cycling window) gives the same draw for our next turn, keeps {U} up through Merfolk's turn and
shows us that turn first. The own-turn search cannot price the timing (its lines hold no off-turn window), so the
main-phase cycle wins exact-wins ties. (b) is not covered: it won a world more, and {1} was left for a drawn Ponder (a
sorcery-speed follow-up), so it is not deferrable by the rule below.

**Design (DEFAULT OFF, a USER-owned tie order): `MTG_NCK_EOT_CYCLE_LAST`** (`duel/CyclerConserve.h`
`EotDeferrableCycle` / `EotCycleRival`, wired after the cycler-conservation order in AIEngine's vote). A pick whose root
plan cycles walk fuel (a nonland cycler, not the replacer, not a typecycler) with no cycle-draw replacer live or cast
earlier in the plan, with the land drop spent (this turn or by the plan) and no ritual, whose declared mana spend reaches
the side's mana this turn (nothing left to cast a drawn card), yields to an equal-wins candidate without such a cycle,
present on every world, unless the pick is consistently better (nck::IdleConsistent). A known top of library is
excluded (the Deluge cycler rule's case). Nothing is removed; a world-count difference always decides.
Census: `MTG_NCK_EOT_CYCLE_CENSUS=1` prints `[eotcyc] job=.. T.. pick=.. rival=.. applied=0|1` per firing (either lever
state).

**Tests.** `s12fix-deck3 item 3`: deferrable with 1 mana, not with 2 (a {1} left), not without the land drop, not
without a replacer in the deck, a Ponder plan is not; the set-11 vote yields from the cycle (cand 2) to Ponder (cand 0);
a consistently better pick keeps its cycle; default OFF.

**Repro.** `r41.json` (`AB__ctl__Cyclone__Merfolk__01`, stop after round 1) with `MTG_NCK_EOT_CYCLE_CENSUS=1` (and
`MTG_NCK_EOT_CYCLE_LAST=1` for the arm): expected `[eotcyc] ... T1 pick=2 {land=Island + 5:Curator of Mysteries} rival=0
{land=Island + 0:Ponder} applied=1` and T1 Ponder. Note int13k-f's vote may already differ from int13j's.

## USER questions (defaults taken; nothing blocks on them)

- **Q1 (#39, MTG_DUEL_SINK_WAVE_EOT, default OFF).** Should Merfolk stop bouncing a charged Parallax Wave in its own
  main phase when the Wave's counters cover all its would-be attackers (and in main 2 always), keeping Sink for EE's end
  step? Data: set 11 has two such casts (`AB__CH__EE__Merfolk__00` r4 seq 42, r5 seq 53), both answered by four exiles
  and each losing an attack; that game was lost. Risk of waiting: EE casting Sterling Grove (shrouds the Wave, no
  end-step target) or Opalescence (loop live) in its turn. No A/B yet (CPU); the census lever counts firings. Default:
  OFF; Fix A (the model) is ON and may already move the search off the main-1 cast.
- **Q2 (#41, MTG_NCK_EOT_CYCLE_LAST, default OFF).** When a main-phase cycle of Street Wraith / Curator (no Cyclone out,
  land drop spent, no mana left to use the draw) ties on worlds won with another play, prefer the other play and leave
  the cycle to the opponent's end step? Data: one set-11 ctl instance (`ctl__Cyclone__Merfolk__01` r1 seq 8, Ponder vs
  Curator, 6/8 each; the AB analysis rated Ponder better). Relation to `MTG_NCK_CYCLER_CONSERVE` (also OFF): that one
  prefers NOT cycling at all (its hold twin); this one prefers any equal play over a cycle that could wait. Default OFF.
