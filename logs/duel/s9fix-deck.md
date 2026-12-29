# s9fix-deck: deck-specific play (providers, blocks, attacks)

Input: the set9 duel review (`logs/duel/set9-review/{EE-Merfolk,Merfolk-Stompy,MBurn-Stompy,MBurn-Merfolk,EE-MBurn,
Cyclone-Stompy}.md`, engine wip/ctl-int13 cc9aa4b3f "int13c"). Branch `wip/s9fix-deck` off `origin/wip/ctl-int13`
e5f3cc098 (int13d2). No builds and no unit-test runs here (FIX-BRIEF); every changed file was `g++ -fsyntax-only` checked
with the ctl-int11 compile flags. Replays used the set9 binary (`build/scratch/duel/set9/mtg.kab`), one at a time through
`scripts/box_lane.sh`; output under `build/scratch/s9fix-deck/r<N>/`.

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 EE tutor prune treats a fading Wave as held | defect in the USER rule's census (a widening fixes it) | `eeprune::WaveHeldOnlyFading` + `MTG_EE_TUTOR_FADING_WAVE` | widening of a USER rule, nothing removed; DEFAULT ON (USER question) |
| 2 Stompy blocks trade away mana creatures | the static race leaf cannot see development; the clock horizon alone does not flip seq 21 | `MTG_DUEL_LEAF_MANA` (calm-board mana key) | valuation lever, DEFAULT OFF (USER's call after an A/B) |
| 3 Merfolk holds back a free attacker | not a defect: the attack was scored and lost on life (the Speaker stays tapped through Burn's turn) in burn-heavy worlds | none | -- |
| 4 Burn misuses mana against EE's lock | 4a: window-leaf horizon (lands / castable hand not priced) + one det on the first key; 4b: a coherent hold in the lone deciding world. No clear defect | none | -- |
| 5 Craterhoof copied by Phantasmal Image | structural opponent-model gap (the forecast is played on the pre-turn board; counterfactuals only REMOVE) | none (design below) | -- |
| 6 Cyclone cycler rule / Remand hold | analysis only | none | -- |

## Item 1: the EE tutor prune and a fading Parallax Wave

**Mechanism.** `EnchantedEveningProvider::TutorCandidates` (DecisionProviders.cpp, the USER's rule B) lists a Parallax
Wave only when `!c.have_wave`. `eeprune::CensusOf` marks `have_wave` for any Wave in hand OR on our battlefield, so a Wave
with 0 fade counters (sacrificed at our next upkeep, CR 702.32a, and with no exile left) still counts as held.
R13__Merfolk__EE__00 seq 73 (r6, EE at 1 life, Opalescence in hand): every Grove option was `Sterling Grove>Enchanted
Evening`; Wave #2 on top (the deck's plan: Wave #2 on turn 7 under Opalescence, the self-exile loop exiling the returned
attackers for good) was unfindable. S9__EE__Merfolk__02 seq 59: the same rule with a 1-counter Wave on EE's own turn.

**Fix** (DecisionProviders.cpp/.h, `eeprune::WaveHeldOnlyFading`, `eeprune::FadingWaveTutorOn`). A Wave is "held only by
fading Waves" when none is in hand, at least one is on our battlefield, and every Wave of ours has 0 fade counters, or 1
while it is our turn (its last counter is the only exile it has left before the upkeep that removes it). Then the Wave is
ALSO listed, in the slot a missing Wave takes (after EE and Opalescence). The census is NOT changed, so rule B4 (mana
Aura) and B5 (Presence) read exactly what they read before: the change only adds a name. The duel tutor arm
(`t_ee_tutor`, USER A5) no longer appends a second copy of the same name.

**Kind.** A widening of a USER-owned rule: nothing removed, one option added. `MTG_EE_TUTOR_FADING_WAVE` (heurarm slot
`EE_TUTOR_FADING_WAVE`), DEFAULT ON, `=0` = the old rule B. The USER owns the rule (USER question below).

**Expected to change:** R13__Merfolk__EE__00 seq 73 (Wave becomes a Grove target; whether the search takes it is its
call) and S9__EE__Merfolk__02 seq 59 (Wave #2 offered beside Opalescence + Presence; the review judged no line survives
there). Any EE game whose Wave fades with a tutor available.

**Tests** (test/unit/test_s9fix_deck.cpp): the slot and default; seq 73 (0 counters lists the Wave; with Opalescence in
hand the list is EE, Wave; lever off EE only); 1 counter on our turn yes, on the opponent's turn no, 2 counters no; a Wave
in hand or a live second Wave still holds; an opponent's Wave is not ours. test_enchanted_evening_grove_prune.cpp: the
three B5/B7 boards that put a Wave on our battlefield now give it 5 fade counters (a default-constructed Permanent has 0,
which is now "fading").

**Repro the build must confirm.** R13__Merfolk__EE__00 (gi 9742 deal as in set9's manifest) with
`MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=6 MTG_DUEL_STOP_AFTER_ROUND=6`: at r6 EE's root options include
`Sterling Grove>Parallax Wave`. (The game diverges from set9 earlier under int13d2's KEEPCOND_SORTED sampling, so the
exact seq 73 board may not recur; the unit test pins the rule.)

## Item 2: Stompy's blocks give away its mana creatures

**Mechanism** (DuelChannel.cpp `DefenderLeaf`, `ChumpAwareTurns`). The block search scores each declaration with a STATIC
race: both boards fixed, no draws, no development. S9__Merfolk__Stompy__02 seq 21 (`[duel-block] ... chosen=1 tier=1
clock=18 plan=Elvish Archdruid (opp)>Kumena's Speaker`), Stompy at 17:
- block: Archdruid and the attacking Speaker die; Merfolk's lone Speaker is a 1/1 (no other Merfolk, no Island), Stompy
  keeps a 1/1 Fyndhorn: their clock 18.
- no block: Stompy at 15 with Archdruid + a 2/2 Fyndhorn against two 2/2 Speakers: their clock 5.
The keys are tier, clock, ...; 18 > 5 takes the block. The real cost (the T3 mana: 5 instead of 3, and a smaller T5
Craterhoof alpha) is invisible to a race in which Stompy never casts anything. The USER-owned
`MTG_DUEL_LEAF_CLOCK_HORIZON` (s8fix-stompy) does not flip this one: at N = 6 the no-block clock 5 is inside the
horizon (block 7 > 5); even at N = 4 the clocks tie at 5 and then the board (0 vs 0) and life (-3 > -5) keep the block.
`MTG_DUEL_LEAF_BURN` makes life weigh MORE. So the missing term is the creature MANA, and it must outrank the clocks while
nothing is threatening the defender.

**Fix: the calm-board mana key, `MTG_DUEL_LEAF_MANA` (heurarm `DUEL_LEAF_MANA`, DEFAULT OFF).** `LeafScore` gains `calm`
and `mana`, ranked right after `tier`. While SearchBlocks scores its declarations with the lever on (`t_leaf_mana`, set
for that loop only: the real block and the lookahead's notional blocks; fetch timing, pitch, gifts and the forecast leaf
keep their score), a race that is not won (tier 1) reads `calm = 1` when THEIR clock against the defender exceeds
`MTG_DUEL_LEAF_MANA_CALM` turns (default 4), and then `mana = LeafCreatureMana(s, def)`: one tap of each surviving mana
creature (a fixed dork its amount; Archdruid / Priest their Elf count over the SURVIVORS, since a dead blocker is still on
the probe's battlefield). So: a calm line beats a pressured one (as the clocks would say), two calm lines are decided by
the mana kept, then by the clocks; two pressured lines keep the old order. Both keys are 0 with the lever off, so every
comparison is byte-identical. FovScore::Add sums them (monotone).

**Kind.** A valuation (a new leaf key ahead of the clocks): DEFAULT OFF, the USER's call after an A/B. Interactions: with
`MTG_DUEL_LEAF_CLOCK_HORIZON = N` the capped clock N + 1 is calm whenever N + 1 > CALM; with `MTG_DUEL_LEAF_BURN` the
clocks shorten, so fewer boards read calm against burn (the intended direction: against burn, life matters).

**What it should change (set9):** S9__Merfolk__Stompy__02 seq 21 (no block: clocks 5 and 18 both calm, mana 3 vs 1);
S9__Merfolk__Stompy__00 seq 45 (the Mystic + Llanowar double block of Master at 18); MBurn-Stompy's elf chumps:
R13__MBurn__Stompy__02 seq 69 (Priest at 10: clock 10 vs about 8, both calm), the Priest chump at 17 (seq 57) and the
Llanowar chump at 13 (seq 25, block clock 7, the no-block clock about 5-6: calm only if it exceeds 4). And the s8fix-vote
item b lookahead site (the notional T2 combat trading Llanowar + Priest for a lord at 18) through the same SearchBlocks.

**Tests** (test_s9fix_deck.cpp): `LeafCreatureMana` (Fyndhorn + Archdruid + Priest = 7; a lethally damaged Fyndhorn
neither taps nor counts as an Elf: 4); seq 21 off (block clock 18 > no-block 5, keys 0) and on (both calm, mana 1 vs 3,
no block wins); at 6 life (no block 4 life, dead in 3: not calm) the block still wins.

**Repro the build must confirm.** S9__Merfolk__Stompy__02 with the job flag `MTG_DUEL_LEAF_MANA=1` on Stompy (or the env):
`[duel-block] job=S9__Merfolk__Stompy__02 ... attacker=A round=2 ... chosen=0` (no block). Then an A/B (both sides,
small set) before the USER decides.

## Item 3: Merfolk holds back a free attacker (S9__Merfolk__MBurn__01 seq 18-20)

**Replay r1** (set9 binary, `MTG_DUEL_STOP_AFTER_ROUND=2 MTG_DUEL_AH_TRACE=1 MTG_NCK_TRACE=1 MTG_DUEL_LA_TRACE=1
MTG_DUEL_LA_TRACE_K=1`; `build/scratch/s9fix-deck/r1/err.txt`). It reproduced set9 exactly (r2 A 18/20, B 20/15; the
same vote line `T2 K=8 agree0=5 proposed=3 cands=5 ... pick=1`).

**Verdict: not a defect -- the attacking variant WAS enumerated and scored; it lost on life in the burn-heavy worlds, and
the attack was not free.**
- The hold fan (`MTG_DUEL_ATTACK_HOLD`) only ADDS hold variants; the base (attacking) plan stays. Worlds 1 and 4 list
  both: `win T4 ... Lord of Atlantis` (the hold, `#refl-1073741824,-805306383`) and `no win ... Lord of Atlantis` (the
  attack). The other six worlds proposed Silvergill lines (win T4-T6). The NC-K vote scores the worlds' PROPOSALS, so
  "Lord + attack" (nobody's best) was never a vote candidate. The vote: cand 1 `Lord #refl` reads `6 4 5 5 4 5 5 6`
  (8/8 wins), cand 2 `Silvergill #refl` `5 5 5 4 5 5 5 6` (8/8), cand 0 `Silvergill` (no hold) `5 nw 5 4 5 5 5 6`.
- Why the attack reads no-win in world 1 (la-trace k=1): an attacking Speaker stays TAPPED through Burn's turn (no
  vigilance), and the review's "free 3 damage" overlooked that. World 1's forecast has Burn deal 6 noncombat damage on
  each of its T2 and T3 (`fc_k=1 ft=1 burn=6`, `fc_k=2 ft=1 burn=6`).
  - Attack: `T2 enter us=18 them=17 | ours: Kumena's Speaker(3){T} Lord(2)`, so Swiftspear (3 with prowess) attacks,
    and `exit us=9`. On T3 the same 6 burn + Swiftspear is lethal before Merfolk's T4 kill.
  - Hold: `T2 enter us=18 them=20 | ours: Kumena's Speaker(3) Lord(2)`, and the opponent model holds Swiftspear back
    against the untapped 3/3 (`opp holds 1 of 1`, s8fix-leaf `MTG_DUEL_LA_OPP_HOLDBACK`, ON). `exit us=12`: Merfolk
    survives T3 at 6 and kills on T4.
- So in the worlds that sampled a heavy burn hand, the 3 life the blocker saves decides the race, and the hold is the
  win-probability pick (8/8 against at most 7/8 for any attacking line). The real Burn dealt 3 on r2 and 9 on r3, which
  is in the range those worlds modelled. "Burn finished at exactly 3" is hindsight on the real cards.

No change. (The set8 "Merfolk holding back safe attackers" item and this one share the same reading: a hold scored by the
search on life, not a missing candidate.)

## Item 4: Burn's mana against EE's visible lock

**4a. S9__EE__MBurn__01 seq 54: Fireblast (sacrificing both Mountains) on the attacking Parallax Wave.** Burn held
Chandra, Fireblast, Searing Blaze x2 and Skewer with two Mountains; EE attacked with Presence and a 4/4 Wave (2 counters,
holding two Swiftspears) under Opalescence. The window (`[duel-resp] ... after-attackers: Fireblast (sacrificing two
Mountains) -> Parallax Wave [options=4 leaves=40 keys 7/0/10/1004/-5995/-72/-5->8/0/9/18/-5013/-77/9]`) is decided on
the FIRST key: outcome summed over the 8 determinisations, 7 for pass (one det where Burn dies inside the forecast) vs 8
for Fireblast (none). Every later key favours pass (tier 10 vs 9, clock 1004 vs 18). The cost of Fireblast -- no land
left, so Chandra, the Blazes and Skewer are dead cards -- lies past the window's forecast horizon, and FovScore has no key
for the responder's mana or uncastable hand (its keys are the race, the board and life; `res` is the pitch resources key,
last and only when pitch_res is on). Verdict: not a single clear defect. It is the window-leaf horizon plus "one det
decides on the first key" (the s8fix-wwh item 3 / set9 Cyclone-Stompy G3 seq 32 shape). A fix would be a leaf term for
the responder's castable hand (cards it can still pay for), a valuation (the USER's call) -- not built; noted for the
window-valuation owner. The contrast game (S9__MBurn__EE__01 seq 57, pass) had a different det split.

**4b. S9__EE__MBurn__02 seq 38: held Chain Lightning + Rift Bolt with its last two lands before the land wipe.**
Replays r2 (`MTG_NCK_TRACE=1 MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=4 MTG_DUEL_LA_TRACE_CAND=Chain`) and r3 (the same
with `CAND=<pass>`), `MTG_DUEL_STOP_AFTER_ROUND=3`; both reproduced set9 (r3 B 19/9, A 9/13). The vote: every
Chain-now candidate reads `4 4 4 4 nw ...`; `<pass>`, and every Rift-suspend-only candidate, read `4 4 4 4 8 4 4 8`. On
world 4 the Chain cells score `win=16 got {<none>}` (no winning line; not an absent plan), the pass cell `win=8`.
World 4's forecast has EE cast Opalescence on its T3 (`end=[ Exploration Enchanted Evening Opalescence ]`): Burn's lands
die, EE's Enchanted Evening is a 5/5 attacker, and Burn rebuilds one land a turn.
- Chain-now lines put EE at 5 (2 with the Rift), but Burn goes 19 -> 14 -> 9 -> 4 -> dead on EE's T7 (`T7 exit
  alive=0 us=-1/-2`). Its Swiftspear has died blocking on EE's T4, or is tapped, so nothing chumps the 5/5 on T7. A
  Rift Bolt suspended on T7 would land on T8, after that death.
- The pass line keeps Swiftspear home on T7 to chump (`T7 ... died=[ Monastery Swiftspear ] exit alive=1 us=3
  them=4`), and Chain Lightning ({R}, castable from a single post-wipe land) is the finisher on T8.
Verdict: no clear defect. In this world the hold is a coherent plan: keep the one-mana burn for after the wipe, and keep
the chump blocker. The world's model played it to the end, and the cost is one world's no-win cell deciding the vote on
win count (7/8 for Chain against 8/8 for pass). That is the known "lone world decides" shape (s8fix-vote; the
`MTG_NCK_RESCORE_OWN` family, USER lever). The cell was not re-scored ("complete at d5"), and its later turns are past the
depth where the rollout policy plays. Several Chain cells on world 4 used only 18-80 units (memo hits), so they are not
independent evidence. No change.

## Item 5: Craterhoof onto the battlefield, copied by Phantasmal Image (R13__Stompy__Merfolk__02 seq 55)

**Answer: the opponent model cannot let an Image copy a creature we add this turn, so whether a world sampled an Image
does not matter.** Mechanism (code read):
- Merfolk's next turn in Stompy's lookahead is its FORECAST (`DuelRunner.cpp MakeForecast`): a game Merfolk plays from
  the board at the start of Stompy's turn (with the world's sampled Merfolk hand), recorded as `ForecastTurn`s
  (`PublicView` boards at its combat and end, `burn`, `attackers`; DuelChannel.h). The lookahead replays those boards
  (`DevelopTo`) onto the line's state.
- A line-dependent re-play exists only for REMOVALS (`RemovalCounterfactual`, DuelLandForecast.cpp: starting lands, mana
  creatures, noncreature permanents, hand edits; `ForecastRemoval::dest` 0-7). A creature the line ADDS (Ghalta,
  Craterhoof via Natural Order) is never in the forecast game, so a sampled Image copies something that was on the
  pre-turn board (or is not cast), and the copied-Craterhoof crack-back cannot appear in any world.
- Consistent with the record: all 8 worlds' root lists at seq 55 are identical (`win T5 ... Natural Order` first), and
  Merfolk's own window scored Stompy lost in all 8 forecasts.

**Not fixed here:** an ADDITION counterfactual (re-play the forecast with the line's new creatures projected onto the
forecast side's opponent) is a substantial forecast-model change: a new `ForecastRemoval`-like entry carrying the added
permanent, its projection numbering, and a cost bound (each distinct added set is one forecast game; a cap or a trigger,
e.g. only when the forecast side's decklist holds a copy / steal / creature-removal card, would be a heuristic and needs
its own A/B). Revealed-card tracking and keep-conditioned sampling (the other half of the question) are USER rulings and
untouched. Recommended as a design item for the forecast owner (`duel-forecast`), with this game as its repro:
R13__Stompy__Merfolk__02 r4, `MTG_NCK_TRACE=1 MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=0 MTG_DUEL_STOP_AFTER_ROUND=4`.

## Item 6: Cyclone's cycler rule and the Remand hold (analysis only, no code)

**6a. The Street Wraith cycler rule kept the Wraith while land-screwed** (S9__Stompy__Cyclone__00 seq 17 and 28, r2-r3).
Cyclone had ONE Island, no land in hand, Street Wraith, Unpredictable Cyclone, Remand, Brainsurge and Long-Term Plans in
hand; the r2 root had a single option (pass) on every world. The rule (`CycloneCyclerRuleApply`, USER 2026-10-28: *"I
like to keep Street Wraith for Cyclone when that is an option"*) drops the free creature cycler from every plan's cycle
seed while a Cyclone is in hand and none is out. The duel override (`CycloneDuel::CycleSeedAdmissionSets`,
`MTG_DUEL_DELUGE_CYCLE`, USER Q13) re-admits it only for a KNOWN Toxic Deluge on top. Numbers: the Cyclone needs 5 mana;
with 1 land and no Song castable it was at least 4 land drops away. About 21 lands in the 50-card library is a 42% land
per draw, so cycling the Wraith (2 life) on r2 is about a 42% chance of a second land a turn earlier, and the Wraith's
value as a Cyclone trigger is zero until the Cyclone can be cast. The second land came on r4, the Remand mana on r4, the
fifth land never; Stompy won on r6. This is a USER-owned rule: a USER question (below), no change.

**6b. Curator of Mysteries cycled as a blind dig with a Cyclone in hand** (R13__Cyclone__Stompy__02 r1,
R13__Stompy__Cyclone__02 r2 seq 17-21: Island + Ponder + a Curator cycle that drew the Ponder's known top card, tapped
out with Remand in hand; set8 held Remand there and Remanded the Archdruid). The cycler rule protects only the FREE cycler
(the Wraith); Curator's {U} cycling is unprotected by design (the rule's Cyclone-out choice between Curator and Wraith is
about mana). Whether Curator should also be kept for the Cyclone is the USER's to say (a USER question below); the
"cycle to draw a known card" half is s8fix-cyc item 4 (OPEN).

**6c. Remand mana not held (three games) -- what set9 adds to `docs/design/duel-counter-hold-value.md`.** That design is
about the RESPONDER WINDOW (a counter held inside the window's forecast leaf can never be cast). Set9 adds:
- the OWN-TURN face, which the design does not cover (it points at `duel-hold-vs-deploy.md`, WP-C6): S9__Cyclone__Stompy__02
  G5 seq 28-30 (tapped Lounge + Curator cycle with Cascade Bluffs in hand; no vote candidate held Remand; a WWH-freed
  Craterhoof hit for 9), R13__Stompy__Cyclone__02 r2-r4 (Ponder + Curator cycle instead of holding; Cyclone lost r4,
  set8 r5), G6 r3, and S9__Stompy__Cyclone__00 seq 55 (Brainsurge tapped out with Craterhoof PUBLICLY in Stompy's hand
  after the r4 Remand). In each, the own-turn worlds score any cantrip above unused open mana, because their lookahead
  never casts a held counter in the opponent's turn either.
- a WINDOW instance on a game-deciding spell: S9__Cyclone__Stompy__01 seq 32, Remand on a 7-mana Turntimber Symbiosis
  (Stompy tapped out) scored alive 3/8 vs pass 4/8 (`keys 4/0/11/17/... best-alt 3/0/11/20/...`); the Symbiosis put
  Craterhoof in for 10. A one-det margin on the first key (s8fix-wwh item 3's shape after its pairing fix).
- the payoff when it WAS held: every held Remand paid (Archdruid x2, Craterhoof x2 across the pairing). So the counter-hold
  model is now the main lever for Cyclone vs Stompy (Stompy won 9/9, set8 4/6).
Suggested addition to the design's staged plan: the census (step 1) should also log own-turn roots where a counter is
held with its mana and the vote picks a cantrip that taps the mana, since that is where set9's losses came from.

## USER questions (defaults taken; nothing blocked)

1. **EE tutor rule B, fading Wave (item 1).** Your rule B lists a Parallax Wave only when none is held. I count a Wave
   with 0 fade counters (dies at the next upkeep, no exile left), or 1 counter on EE's own turn, as NOT held when no other
   Wave is in hand or out, so the Grove / Idyllic Tutor may also fetch a second Wave there. Nothing is removed; the list
   just gains the Wave. Set9: R13__Merfolk__EE__00 seq 73 (EE at 1, Opalescence in hand, the only offer was Enchanted
   Evening; the Wave line was the deck's out), S9__EE__Merfolk__02 seq 59. Default taken: `MTG_EE_TUTOR_FADING_WAVE` ON.
   Do you agree, and should 1 counter on the OPPONENT's turn also count (it has one exile left and dies at our upkeep
   after it is used)?
2. **Cyclone's Street Wraith cycler rule while land-screwed (item 6a).** S9__Stompy__Cyclone__00 r2-r3: one Island, no
   land in hand, Cyclone (5 mana) in hand; the rule kept the Wraith, so r2's root had only "pass". Cycling it (2 life) is
   about a 42% land draw (~21 lands in 50) a turn earlier; the second land came r4, the fifth never; Stompy won r6.
   Should the duel admit the Wraith cycle while the Cyclone is uncastable for, say, 2+ more land drops (a widening: the
   search still decides)? Default: no change.
3. **Curator of Mysteries with a Cyclone in hand (item 6b).** The rule protects only the free Wraith. R13__Cyclone__
   Stompy__02 r1 and R13__Stompy__Cyclone__02 r2 cycled Curator ({U}) as a blind dig (the second to draw the Ponder's
   known top card) and tapped out with Remand in hand. Should Curator be kept for the Cyclone too, like the Wraith?
   Default: no change.

Status (not questions): `MTG_DUEL_LEAF_MANA` (item 2) is DEFAULT OFF and needs its A/B (Stompy and Merfolk on the small
set, both sides) before it becomes a USER decision.
