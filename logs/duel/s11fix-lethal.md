# s11fix-lethal: the lookahead reads survival where the opponent's forecast holds lethal (set11 review round 11)

Agent s11fix-lethal, 2026-12-31. Branch `wip/s11fix-lethal` off `origin/wip/ctl-int13j` (1488e2f33e = d84df32520 + the
int13j record). Inference first: no build, no unit-test run. Every changed translation unit passes `g++ -fsyntax-only`
with ctl-int13j's flags (`logs/duel/s11fix-lethal-syntax.sh`: DuelChannel.cpp, DuelHold.cpp, DuelProviders.cpp,
test_s11fix_lethal.cpp; SpellEffects.h is reached through them). Replays ran on the int13j binary
(`build/scratch/int13j/mtg-int13j` == `build/scratch/duel/set11/mtg.s11`) through the small-job lane, scratch under
`build/scratch/s11fix-lethal/r{1,2,3}`.

## Summary

| item | verdict | fix |
|---|---|---|
| 1 S11__Merfolk__Stompy__01 seq 39-40 (GAME-DECIDING) | CONFIRMED by replay r1: the notional combat's mirror state lost the Island Tide Shaper made of our Turntimber, so lord-granted islandwalk lapsed there and the forecast side's attack hold-back kept EVERY islandwalker home ("opp holds 3 of 3") | `LaMirrorRelink` (DuelChannel.cpp) + `Walk::MirrorActive` links (DuelHold.cpp). Model correction, no lever, always on |
| 2 S10__Stompy__Merfolk__01 T2 Image | NOT item 1's cause (no land-type link exists on that board). Replay r2: world 3's Image survival is s10fix-forecast item 2's mechanism. In OUR turn the opponent's block rule trades Stompy's Llanowar Elves with the attacking 1/1 Tide Shaper; the mana-creature removal counterfactual then reads a Stompy that cannot cast Natural Order -> Craterhoof. The Master line's 2/2 Shaper is no even trade, so Stompy keeps the elf there and kills | none (the OTHER side's block heuristic: s10fix-forecast USER question 4, still open) |
| 3 Terastodon own targets | the own victim ORDER put Forests first and the menu prune admitted K = 0 only (own_kmin = own_kmax = 0: no spare mana for the 4-drop need, not desperate) | `TeraOwnVictimClass`: an own land that enables an opposing landwalk is class 0 (others +1, only while one exists); `TeraMenuPrune` admits that count. Provider order + prune widening; K stays searched |
| 4 Elderscale floor in Merfolk's lookahead | NOT a floor defect (replay r3): the floor IS applied (every line that keeps the Wurm holds Stompy at 7). The "win T5" lines are ones where Stompy's NOTIONAL attack sends Elderscale into Merfolk's lethal double block: the forecast side's hold-back clock says "pays", so everything attacks. Stompy then falls below 7 on Merfolk's T5 | none (the shared attack hold-back ignores the crack-back; USER question 2) |
| 5 empty forecast after the lone attacker is bounced | NOT a defect: the notional combat re-declares every untapped forecast-side creature (only `la_held` / `la_sick` stay home); the all-no-win tie at v=100 is that combat killing Merfolk with Archdruid + Priest | none |
| parent (b) S11__Merfolk__MBurn__00 r7 seq 103 | same mechanism as item 1 (a Spreading Seas on Burn's Mountain: its aura and Island links named Burn's land in Burn's numbering, which the mirror renumbers) | covered by item 1's fix |
| parent (a) S11__Merfolk__MBurn__00 r5 seq 75 | NOT this mechanism: Merfolk's own attack is judged in its own state, where its Seas' Island holds; the attack lines' lost worlds come from elsewhere (not replayed) | none |

Commits: 0962dc0ac0 (items 1 + 3 code and tests), b61bcca6ae (relink only non-zero links: no per-permanent FindBf on the
notional-combat hot path), and the record commits after them. Three lane replays (r1-r3), one build-free syntax check.

---

## Item 1 (GAME-DECIDING): islandwalk lapsed in the notional combat's mirror state

**Replay r1** (`S11__Merfolk__Stompy__01`, `stop_after_round=3`, `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=0
MTG_NCK_TRACE=1`; byte-identical to set11 through seq 41, the end of B's r3 (trace steps compared; the stopped game's
digests a=b711d98405359804 b=19cf18641faf34f3, batch 5304e11a7ba5afe6); B's r3 section extracted to
`build/scratch/s11fix-lethal/r1/b3.txt`).

- Sample 0's forecast of Merfolk's T4 casts a second Lord of Atlantis and attacks with Speaker, Tide Shaper and Lord
  (`fc_k=1 ... atk=[ Kumena's Speaker (opp) Tide Shaper (opp) Lord of Atlantis (opp) ]`, 2653 reads). With two lords
  that is 4 + 4 + 3 = 11 islandwalk damage against Stompy's 9.
- Lines that leave Stompy only mana elves die to it (`combat atk=3 ... us=-5`).
- **Every line that puts a big creature on Stompy's board** (Ghalta + Terastodon, or Craterhoof) reads
  `opp holds 3 of 3: Kumena's Speaker (opp) Tide Shaper (opp) Lord of Atlantis (opp)` and exits `alive=1 us=9`: the
  forecast side's own attack hold-back (`ctrlblock::TeamHeldAmong`, s8fix-leaf item 1) keeps every islandwalker home,
  because on the board it judges the Ghalta / Terastodon / Hoof CAN block them.

**Mechanism (code).** The notional combat and its hold-back run on a MIRRORED scratch state (`LaCombatMirror`,
DuelChannel.cpp): the forecast side's permanents are copied in as player 0 with the numbers they have in our state
(`kProjBase + n`), and our board is `Snapshot` + `Project`ed in as player 1, renumbered `CrossNumber(n) + kLaMirror`.
Links that name a permanent were not renumbered:

- the opponent's kicked Tide Shaper carries `islandize_target = 50` (our Turntimber's number in OUR state); in the mirror
  our Turntimber is `kProjBase + 50 + 100000`. `LandTypeChangedToIsland` found no match, our land was no Island there,
  and `Blocking.cpp UnblockableEv` (landwalk needs the defender's Island) answered "blockable";
- a Spreading Seas the opponent put on our land (`aura_attached_to` + `islandize_target`) lapsed the same way;
- our own projections' links (Snapshot writes them in the receiving side's numbering) were off by kLaMirror too.

On our real board the rule held (`[duel-block] cands=1`: no legal block), which is why only the lookahead was wrong.

**Fix.** `LaMirrorRelink(s, t, mine)` after `Project`: every `islandize_target` / `aura_attached_to` / `equipped_to`
of the forecast side's copies and of our projections is mapped to the named permanent's number in the mirror (ours
-> `CrossNumber(x) + kLaMirror`, theirs unchanged, a dangling link stays). `hold::Walk::MirrorActive` (the forecast
side's state at a reaction window) had the same defect in its own numbering: its copies' links are now `CrossNumber`ed.
A model correction (a rules fact the combat reads), always on, no lever (brief: rules/modeling bug -> default ON).

**Kind:** play change. It moves any game where a land-type link crosses the mirror: Merfolk's Tide Shaper / Spreading
Seas against any opponent; a Seas on Burn's Mountain (parent case b). Every game with no such link is byte-identical
(the relink touches only non-zero links).

**Unit test** (`test/unit/test_s11fix_lethal.cpp`, "the notional combat honours islandwalk through a land the opponent
made an Island"): two Silvergill Adepts + a Lord of Atlantis attack; a kicked Tide Shaper made our Forest #50 an Island;
we have a 9/9 Terastodon and 7 life, `Blocks::Rule`. Checks our own board's rule first (`LandTypeChangedToIsland`, and
`CanBlock` false), then expects the lookahead to leave us at 1 (both 3/2 islandwalkers connect). The old code gives 4
(blocked) or 7 (held).

**Set11 seqs it should change:** S11__Merfolk__Stompy__01 seq 39-40 (Stompy r3): the Ghalta / Terastodon / Hoof lines
no longer read "T5 x8"; the worlds whose forecast holds a second lord or Master read death unless the line breaks the
Island. Also S11__Merfolk__MBurn__00 seq 103 (Burn r7, parent case b) and S11__Stompy__Merfolk__00 / __01 wherever a
Seas'd or Shaper'd Stompy land meets lords.

**Repro for the build:** S11__Merfolk__Stompy__01, `stop_after_round=3`, `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=0`.
In B's r3 section no `opp holds 3 of 3` line may follow an `enter` whose ours-board holds Ghalta / Terastodon; those
turns should show `combat atk=3 ... us=-2` (11 into 9). The vote should move off "Natural Order, Terastodon destroys
nothing": with item 3, the Ghalta -> Terastodon put now offers K = 1 on Turntimber #50 (islandwalk off, Tide Shaper
2/2, an Elephant for us).

---

## Item 2: S10__Stompy__Merfolk__01 T2 (Merfolk's Phantasmal Image vote): not item 1's cause

**By inference first.** Item 1's defect needs a land-type link (a kicked Tide Shaper's Island, a Spreading Seas) to cross
the mirror. On Merfolk's T2 there is none: its T1 Tide Shaper was cast unkicked (`manaPaid {U}` on one Island, int13j
trace seq 10), no Seas was cast, and neither the Image nor the Master line makes one.

**Replay r2** (set10 job `S10__Stompy__Merfolk__01` on int13j, `stop_after_round=2`, `MTG_DUEL_LA_TRACE=1
MTG_DUEL_LA_TRACE_K=3 MTG_NCK_TRACE=1`, no candidate filter; B's r2 section in `build/scratch/s11fix-lethal/r2/b2.txt`).
Digests a=03745c23cdd4ad8a b=75fa4a2a2038..., batch 6592f0d63b57481c: identical to int13j (the s11fix-repro r1).
World 3's own search again reads `own k=3 depth=5 win=8 {land=Island + 0:Phantasmal Image@47}`, as in int13j.

Of sample 3's notional T2 turns (Stompy's turn after Merfolk's T2):

| Stompy's board at that turn | turns | Merfolk survives |
|---|---|---|
| Llanowar Elves still there | 310 | 16 (the Master line at 1 life) |
| Llanowar Elves GONE | 305 | 305 |

The Llanowar-less turns read the forecast WITHOUT Stompy's mana elf (`fc_k=1 ... atk=[ Fyndhorn Elves (opp) Priest of
Titania (opp) ]`, the removal counterfactual): no Natural Order, no Craterhoof, and Merfolk ends at 15-16. On them
Merfolk's board is the lone Image-Tide Shaper (or nothing): **its own Tide Shaper attacked on T2 and Stompy's
Llanowar blocked it, a 1/1-for-1/1 trade.** That block is the opponent's block rule in OUR turn
(`ctrlblock::RulePlan` step 2, "a trade when it is even or better"). It is the exact shape of s10fix-forecast item 2
(R14__Merfolk__Stompy__02__leafmana), where the rule traded the mana creatures Stompy's lethal turn needed.

Why the weaker line reads better: in the Master line Tide Shaper attacks as a 2/2 (Master's +1/+1), so Llanowar's block
would only be a chump. The rule does not block, Stompy keeps the elf, and its Craterhoof turn kills Merfolk
(`combat atk=4 ... us=-4`). The Image line's Shaper attacks as a 1/1, the rule trades, and the counterfactual hands Merfolk
a Hoof-less Stompy. The real Stompy did not block (int13j seq 23, `blocks: []`).

**Verdict:** the Image pick's 5-vs-4 lead rests on the other side's block heuristic, not on any islandwalk or mirror defect.
**No fix here.** It is a heuristic in the OTHER side's model, and the s10fix-forecast record already asks the USER about it
(its question 4). Related lever: `MTG_DUEL_LEAF_MANA` (the block leaf prices mana creatures; default OFF, A/B pending) does
not touch `RulePlan`'s trade step.

---

## Item 3: Terastodon's own victims (USER item 9)

**Mechanism.** Two provider rules hid the defensive line:

- the own victim ORDER (`TeraOwnVictimClass` on `DefaultEtbDestroyVictimClass`: Forests 0, other lands 1, valuable lands
  2, rocks, other, Call of the Wild last) cannot say "the land the opponent made an Island";
- `TeraMenuPrune` admits own counts in `[own_kmin, own_kmax]`. Here Stompy had too little mana for its 4-mana follow-up
  floor (own_kmin = 0) and was not "desperate" (9 life is above the opposing power as the prune reads it: the
  projections' card power, without the lord bonus), so own_kmax = 0. Only K = 0
  and opposing target sets reached the search. (Consistent with the review: only `#refl` opposing variants.)

**Fix (USER item 9, "we need a good ranking here of the opponents and our permanents").**

- `duelprov::TeraLandwalkEnabler` / `TeraOwnVictimClass`: an own land whose land type lets an opposing creature landwalk
  (an Island, printed or made one via `LandTypeChangedToIsland`, under opposing islandwalk read through
  `ctrlblock::EvasionOf` so a lord's grant counts; a Swamp under swampwalk; a Mountain under mountainwalk) is class 0,
  and every other victim moves one class back. Only while such a land AND such a walker exist, so every other board keeps
  its exact classes (the existing terastodon tests' class values are unchanged).
- `kEtbVictimClassMax = 5` (SpellEffects.h): the five victim loops (resolution, drain dry run, human pick order,
  `TeraOwnVictims`) run to it. The default provider never returns 5, so goldfish play is byte-identical.
- `TeraMenuPrune`: the leading enablers in that order are admitted (`own_kmax >= their count`). `own_kmin` is
  untouched, so K = 0 stays a searched choice: the search decides whether the land is worth losing.

**Kind:** provider ordering + a prune widening (restores searched lines; removes none). DEFAULT ON, no lever (an order
the USER asked for; a widening cannot lose a line).

**Unit test** ("Terastodon eats an own land that lets the opponent landwalk first, and the menu searches it"): three
Forests and a Mountain that an opposing Tide Shaper made an Island, an opposing Lord + Adept, Craterhoof in hand.
Mountain class 0, Forest 1, `TeraOwnVictims(1) == {Mountain}`, prune `kmin 0 / kmax >= 1`; with the Lord gone the
classes and the prune (kmax 0) are the default ones again.

---

## Item 4: Elderscale Wurm in Merfolk's lookahead (S11__Stompy__Merfolk__00 seq 44): the floor works; the attack model throws the Wurm away

**Replay r3** (`S11__Stompy__Merfolk__00`, `stop_after_round=4`, `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=0
MTG_NCK_TRACE=1`; the whole game replayed, digests a=3353af7f3b8a1551 b=2b690df8761447fc = set11's; B's r4 section in
`build/scratch/s11fix-lethal/r3/b4.txt`).

**The floor is modelled** (s8fix-floor's `core/LifeFloor.h`, `MTG_DUEL_LIFE_FLOOR_PROJ` default ON, in Combat.cpp's
combat damage to a player). Every world-0 turn that reaches Merfolk's T5 with the Wurm still on Stompy's board enters at
`them=7`. Examples: after Merfolk's 6-point swing, `T5 enter us=3 them=7 ... theirs: ... Elderscale Wurm (opp)` and then
`combat ... us=-17 them=7`: Stompy floored, Merfolk dead.

**Where "win T5" comes from.** Sample 0's forecast of Stompy's T4 attacks with Llanowar, Ghalta and Elderscale
(`fc_k=1 ... atk=[ Llanowar Elves (opp) Ghalta, Stampede Tyrant (opp) Elderscale Wurm (opp) ]`). The notional combat
re-declares every untapped creature minus what the hold-back keeps home. No `opp holds` line appears, so the Wurm
attacks. Merfolk's rule blocks then double-block it (Speaker 4/4 + Master 3/3 = 7 damage):

```
[la-trace] k=0 T4 enter us=19 them=13 | ours: Aether Vial Kumena's Speaker(4) Master of the Pearl Trident(3) Lord of Atlantis(3) | theirs: Llanowar Elves (opp)(1) Ghalta, Stampede Tyrant (opp)(12) Elderscale Wurm (opp)(7)
[la-trace]   combat atk=3 wave_left=0 us=7 them=13 died=[ Kumena's Speaker Master of the Pearl Trident ]
[la-trace] k=0 T4 exit alive=1 us=7 them=13 | ours: Aether Vial Lord of Atlantis(2) | theirs: Ghalta, Stampede Tyrant (opp)(12){T} Llanowar Elves (opp)(1)
```

(`died=` lists only our creatures; the Wurm is gone from the exit board.) About 600 world-0 T4 exits lose the Wurm this
way. The ones that reach Merfolk's T5 enter with Stompy below 7 (`T5 enter us=6 them=2 ... theirs: Ghalta ... Llanowar`),
and those lines are the "win T5" reads. So the 5-of-8 vote is not impossible under the model. It rests on Stompy
attacking with its only defence.

**Whose defect.** It is in the forecast side's notional attack: `ctrlblock::TeamHeldAmong` -> `TeamHeldCore`. Its
rule declaration kills the Wurm (it is "threatened"), but the clock projection says the whole attack "pays" (Merfolk at
13-19 dies within `MTG_CTRL_CLOCK_SWINGS` = 3 swings to 20 trample power), and then nothing is held (inferred from the
code and the absent `opp holds` line; `MTG_CTRL_HOLD_TRACE` prints only in a real game). The clock never asks whether
losing an attacker loses the race: here the Wurm's floor is the only thing that stops Merfolk's islandwalk crack-back. The
real Stompy's attack uses the same rule (`HoldBackAttacker` -> `TeamHeld`), so the model agrees with how Stompy would
really play that board, and that play would be a misplay. This is a heuristic in the shared attack rule (both sides,
goldfish control mode included), so the USER decides it (question 2). Not changed.

**A stale note:** the Elderscale Wurm entry in `cards.json` still says the floor is "NOT modelled in a search's own
projection of our life". That has been false since s8fix-floor (6cc8d1cc4d). It misled this review and set10's. I did not
edit `cards.json` from a fix branch, because its content can feed the artifact fingerprints. The parent should correct
the note in a data commit.

---

## Item 5: "empty forecast after the lone lethal attacker is removed" (S11__Stompy__Merfolk__01 seq 87): not a defect

The forecast-side attack in the lookahead is NOT the forecast's attacker list. `one_turn` declares every untapped
creature of the forecast side with power (`LaMirrorAttackers`), minus what its hold-back keeps home (`la_held`) and the
forecast's new non-attackers (`la_sick`, s10fix-forecast A). Archdruid and Priest were on the board before the forecast
(in `prev`), so they are neither. A creature removal needs no `ForecastAlt` for this: its "own attacks already leave
with it" (DuelChannel.h), and the rest still attack. The review's own evidence agrees: if the bounce line had read an
attacker-less turn it would have read survival, not the all-8-worlds `no win` with Sink's targets tied at v=100. Merfolk
at 2 life with no blockers dies to Archdruid + Priest in that line, as it did in the game. No change.

---

## Parent cases from the MBurn-Merfolk review

- **(b) S11__Merfolk__MBurn__00 r7 seq 103** (Burn at 11 reads "win T8" in all 8 worlds while facing 16 islandwalk
  damage). The Island is Merfolk's Spreading Seas on Burn's Mountain. In Burn's lookahead mirror the Seas copy's
  `aura_attached_to` / `islandize_target` named Burn's Mountain in Burn's numbering, so the Mountain was no Island,
  islandwalk lapsed, and Burn's Lavamancer / Incinerator blocked (or the hold-back held the Merfolk). `[duel-dev]
  round=7 by=B turns=1 [atk=4 hit=1]` is the forecast holding the lethal turn. Item 1's fix covers it. Not replayed.
- **(a) S11__Merfolk__MBurn__00 r5 seq 75** (Merfolk holds 10 unblockable damage on an 8/8-vs-7/8 vote). Not this
  mechanism: Merfolk's attack and its next own turn are searched in Merfolk's own state, where its Seas makes Burn's land
  an Island correctly; Burn's notional turn in between has no landwalk. The attack lines' no-win worlds (0 / 4 / 5 of
  cand 1) need their own trace (`MTG_NCK_TRACE=1 MTG_DUEL_LA_TRACE=1`, A's r5); not run here (lane budget spent on items
  1, 2, 4). The review's suspicion that they are artifacts stays open.


---

## USER questions (defaults taken; nothing blocks on them)

1. **The other side's block rule trades away a mana creature its lethal turn needs** (item 2; this is s10fix-forecast's
   question 4, still open). In our own turn, `ctrlblock::RulePlan` has the opponent take "a trade when even or better".
   S10__Stompy__Merfolk__01: Stompy's Llanowar trades with a 1/1 Tide Shaper, the removal counterfactual then denies
   Stompy its Craterhoof turn, and Merfolk's weaker Image line outvotes Master 5-4.
   Options: (a) leave it; (b) the opponent never trades a mana-producing creature in that rule; (c) price the mana
   creature in the rule (the `MTG_DUEL_LEAF_MANA` idea, applied to `RulePlan`). **Default: (a), unchanged.**
2. **The attack hold-back's clock ignores the crack-back** (item 4). `TeamHeldCore` holds nothing once the attack kills
   within 3 swings. It never checks that an attacker the blocks would kill is what keeps us alive next turn, such as the
   damage floor of Stompy's Elderscale Wurm against islandwalkers. It is the shared attack rule, used by the real side and
   by the forecast side's notional attack.
   Options: (a) leave it; (b) with the clock "paying", still hold a threatened attacker whose loss makes the opponent's
   next attack lethal (or whose loss drops a damage floor we are at). **Default: (a), unchanged.** This is a play change
   for every deck in control mode, and it would need its own A/B.
