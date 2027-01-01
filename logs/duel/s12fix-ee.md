# s12fix-ee: set-11 review fixes, Enchanted Evening topic

Branch `wip/s12fix-ee`, cut from `wip/ctl-int13kb` (888bbf2175). Items from
`logs/duel/set11-review/FIX-QUEUE.md`: #8, #1, #10, #3, and the O-Ring-on-T2-Llanowar part of #5.
Reviews: `logs/duel/set11-review/EE-Stompy.md`, `EE-Merfolk.md`.

Inference only, per FIX-BRIEF: the tree was NOT built and NO replay was run. Every change was checked with
`g++ -fsyntax-only` through `scripts/box_lane.sh --slots 1` (all OK, see the end). The unit
tests compile but have not been RUN. The combined-branch build runs them.

Flags added (all read with `EnvOn`; `=0` restores the int13kb behaviour exactly):

| flag | default | kind |
|---|---|---|
| `MTG_DUEL_EE_WAVE_ETB` | ON | completeness: a missing searched response (sound fix) |
| `MTG_DUEL_EE_PITCH_BUCKET` | ON | provider restriction built on the USER-ruled discard buckets. USER question Q1 |
| `MTG_DUEL_KNOWN_TOP_MAIN` | ON | fold extension that implements the USER known-top ruling |
| `MTG_DUEL_EE_AURA_SPREAD` | ON | ORDER only (no option removed) |

---

## #8 Force of Vigor: wrong pitch card, and the 2-for-1 on 0-counter Vials

### 8a: the pitch card (FIXED)

**Mechanism.** The pitch is chosen by `SearchPitch` (`src/duel/DuelRunner.cpp:6503`). It plays EE's next two
turns once per candidate and ranks them by alive / won / `DefenderLeaf` / resources. `DefenderLeaf` prices the
race and the creatures, not EE's engine. So every green card that does not change the next two turns ties, and
the tie goes to whatever the resources key favours. In S11__Merfolk__EE__01 (seq 34) it pitched **Presence of
Gond** rather than **Calming Verse**, which is EE's least valuable green card against Merfolk. (`pitch=0` at
seq 34 is the per-turn pitch memo reusing the declare-attackers search, `pitch=16600` µs. That reuse is
legitimate and was not the cause.)

**Fix.** A new provider hook, `DecisionProvider::DuelPitchRestrict` (`src/ai/DecisionProvider.h`, default no-op),
is called by `SearchPitch` before it searches (`DuelRunner.cpp:6506`). EE's override
(`src/ai/duel/EnchantedEveningDuel.cpp:2100`) computes each candidate's **removal loss**. That is the drop in the
USER-ruled 1v1 discard-bucket hand value (`eehand::StaticSum` with `TermsNow` against the opponent's board) when
the card leaves the hand. The new function is `eehand::RemovalLoss` (`src/ai/duel/EeHandEval.cpp`). The override
keeps only the candidates tied for the minimum loss. If one candidate is left, it is pitched with no search. If
several are left, they are still SEARCHED (no greedy pick among them). The hook is off in human play, under
`DecisionUnpruned()`, when `MTG_DUEL_EE_HANDEVAL=0`, and when there are fewer than two candidates. If the
restriction would empty the list, the full list is restored.

**Flag:** `MTG_DUEL_EE_PITCH_BUCKET`, default ON. Rationale: it extends the USER's 1v1 discard-bucketing ruling
(*"We already should be using our discard bucketing, but modify it to work in 1v1 ..."*) to the pitch, which is
a discard. This is a prune default, so it goes to the USER as Q1.

**Unit test:** `test/unit/test_s12fix_ee.cpp`, "s12fix-ee item 8". Hand Presence / Calming Verse / Opalescence
with candidates {Presence, Verse} keeps {Verse}, and `RemovalLoss(Verse) < RemovalLoss(Presence)`. A second
hand (FoV / Wild Growth / Presence) drops Presence. A single candidate passes through unchanged.

**Repro:** job `S11__Merfolk__EE__01` from `build/scratch/duel/set11/manifest.json` with
`"stop_after_round": 3`, run by the FIX-BRIEF recipe. **Expected:** the round-2/3 FoV pitches Calming Verse, not
Presence of Gond. The `batch.err` pitch line shows `pitch=0` for a one-candidate restriction.

Caveat: in game r1 the targeted Vial is still on Y's board at pay time, so `TermsNow` raises the FoV term to 1.
There the bucket can keep the second FoV and pitch Presence or Wild Growth, which is correct by the buckets.

### 8b: the 2-for-1 on 0-counter Vials (NOT changed: USER question Q2)

**Mechanism.** The cast/pass choice in the FoV window is a SUM of `FovScore` over the K=8 determinisations
(`DuelRunner.cpp:1443-1459`, `Leaf` sums per key). The forecast horizon is the rest of X's turn plus
`fov_window_turns` Y turns (`:6030`), which does not price the two cards spent. From the `batch.err` keys
(outcome/won/tier/clock/clock2/board/life):

* S11__Merfolk__EE__01, r3 end step: pass `8/0/8/9/-8000/-237/-81`, cast `8/0/9/2/-5005/-174/-80`. Cast won on the
  tier sum moving 8 -> 9, i.e. **one of the eight determinisations** reached a better leaf tier. The other seven
  were equal or worse on clock.
* r1 (`batch.err` line 1908): pass `8/0/8/46/-8000/-57/-10`, cast `8/0/8/79/-8000/-35/3`.

So a single determinisation decides a 2-card spend on a 0-counter Vial. `docs/design/duel-fov-audit.md` §10.4
already recommends a tally or cap aggregate.

**No code change:** the aggregate is a design fork with a cost trade, and the USER owns it (Q2).

---

## #1 Parallax Wave cannot respond to Craterhoof's enters trigger (FIXED)

**Mechanism.** `DuelResponseMenu` returned nothing at `Window::EtbTrigger` unless a Wave loop was live (int13kb
`EnchantedEveningDuel.cpp:1160`: `if (c.window == Window::EtbTrigger) { return; }`), and `DuelResponseWindows`
only named that window when a loop was live. In S11__EE__Stompy__01, Craterhoof came in through **Natural
Order**. A put opens no EtbTrigger window at all, so the one chance was the `AfterCast` window on Natural Order,
and the `AfterCast` case returned nothing for a non-creature spell (`if (d == nullptr) { return; }` ... no Wave
options). EE died to a trigger it could have blunted by fading the team.

**Fix** (`src/ai/duel/EnchantedEveningDuel.cpp`):
* `WaveEtbOn()` / `EtbBenefitsOthers()` / `PutsCreatureFromLibrary()` / `DangerOrder()` / `WaveEtbOptions()`
  (`:1129-1300`).
  * `EtbBenefitsOthers` is the class of enters triggers that help the OTHER creatures:
    `etb_team_pump_per_creature`, `etb_other_creatures_pump_*`, `grant_vigilance`, `grant_evasion`. This follows
    the USER prune ruling (*"... the only case where you might want to remove earlier is say if the opponents
    creature provides some benefit to other creatures via ETB ..."*).
  * For each live Wave, `WaveEtbOptions` offers exiling the top k (k = counters .. 1) of the opponent's active
    creatures, ordered by danger (can attack, power, MV). It also offers the same with the entering creature
    added, through an `after_resolve` that exiles the entrant after it lands. That path undoes its
    per-creature team pump and parks it as a linked Wave exile in the owner's state.
* `DuelResponseWindows`: EtbTrigger is now named whenever a Wave is in play (`:1318`).
* `DuelResponseMenu` EtbTrigger: offers `WaveEtbOptions` for a team-benefit entrant (`:1340-1345`). Any other
  entrant (e.g. Kitchen Finks) still gets an empty menu, so no search runs.
* `AfterCast`: a spell that puts a creature from the library (Natural Order) gets the Wave options without the
  entrant, since it is not on the battlefield yet (`:1604-1607`).
* Every option has `Counter::None`, so the spell or trigger still resolves. "Do nothing" stays in the menu
  (the host always offers the pass).

**Flag:** `MTG_DUEL_EE_WAVE_ETB`, default ON. It adds a searched response that was missing, a completeness
fix, not a prune.

**Unit tests:** `test/unit/test_s12fix_ee.cpp`, "item 1".
* Craterhoof with Wave at 4 counters against HQ / Llanowar / Mystic / sick Priest gives 8 options, 3 of which
  include the Hoof. The first option exiles all four. The HQ+Hoof option's `after_resolve` drops the temp bonus
  4 -> 3 and counters to 2 in both states.
* Kitchen Finks gives an empty menu.
* Natural Order at AfterCast gives 2 options with no `after_resolve`.

`test/unit/test_duel_wp10e.cpp`'s no-loop assertion was updated: EtbTrigger is now named and Finks stays empty.

**Repro:** `S11__EE__Stompy__01`, `"stop_after_round": 5`. **Expected:** the trace shows Wave options at the
Natural Order AfterCast window and EE survives round 5. Whether it takes them is the search's call.

**Caveat (pre-existing, not changed):** the AfterCast scorer sees Natural Order's pinned target in the probe,
so the forecast knows the Hoof is coming. That is the same visibility every AfterCast window already has.

---

## #10 A main-1 fetch shuffles away a tutored known top card (FIXED)

**Mechanism.** S11__EE__Merfolk__00 (round 6, EE turn 6, main 1, trace seq 97-104; review EE-Merfolk.md row 97-103):
1. The line cast Presence and activated Sterling Grove #37 (which drew Windswept Heath at 99).
2. Sacrificing Grove #37 tutored **Enchanted Evening to the top** (100-101).
3. The re-solve chose `land=Windswept Heath: Windswept Heath(x1) + Sterling Grove>Enchanted Evening`, cracking
   the Heath to pay {1} for Grove #36's sac re-tutor.
4. The fetch shuffled EE away and fetched Temple Garden TAPPED (life 4 -> 3). So Grove #36's sac went unpaid
   (Grove #36 attacked at 104) and the known top was lost.

`DuelLandTimingFold` (`src/ai/TurnSolver.cpp:121199`) keeps a crack plan whenever the crack's mana pays an
action. It has no idea that the crack costs a known top card the deck wants.

**Fix** (`TurnSolver.cpp:~121485`). When the active library's known top card is one the provider says is worth
holding (`DecisionProvider::KnownTopWorthHolding`, the same hook as `MTG_FETCH_HOLD_KNOWN_TOP`), a crack plan,
or a plan whose land actions matter, is dropped if a non-crack twin exists with the same land field and the
same **casts** (`key_casts`: only `CastFromHand` actions). So a crack that only buys an activation (here the
Grove re-tutor, which is worth nothing with EE already on top) folds into its no-crack twin. A crack that
enables a CAST the no-crack line cannot make stays searched. This implements the USER ruling: *"A top that we
know and care about should also have an exception, but we should use heuristics as much as possible to mitigate
any costs from that."*

**Flag:** `MTG_DUEL_KNOWN_TOP_MAIN`, default ON. It applies on duel sides only and not in human play, the same
scope as the fold.

**Unit test:** `test_s12fix_ee.cpp`, "item 10 premise": `KnownTopWorthHolding(Enchanted Evening)` is true for
EE's provider. The fold itself has no unit harness in this tree, so the repro below is its test.

**Repro:** `S11__EE__Merfolk__00`, `"stop_after_round": 6`. **Expected:** after Grove puts EE on top, no Heath
crack that turn. EE is drawn on the next turn.

---

## #3 All land auras stacked on one land (FIXED, order only)

**Mechanism.** Land-aura host enumeration (`TurnSolver.cpp:~51317`) gives one variant per host. After
`FoldInterchangeableAuraHosts`, the survivors tie on the search's keys, and ties go to battlefield order, so
every Wild Growth and Utopia Sprawl went on the oldest land. That exposes the whole ramp to one land removal or
Spreading Seas (set-10 item 3, S10r__EE__Stompy__01).

**Fix.** A new provider hook, `DecisionProvider::LandAuraHostOrder` (default no-op), is called after
`IslandizeHostOrder` for any non-Islandize land aura with more than one host. EE's override
(`EnchantedEveningDuel.cpp:2132`) stable-sorts the hosts by how many of our land auras each already carries,
fewest first. When the aura names a host subtype (Sprawl: Forest), basics go before nonbasics (Temple Garden).
This is an ORDER only: every host stays searched.

**Flag:** `MTG_DUEL_EE_AURA_SPREAD`, default ON. An order removes nothing.

**Unit test:** `test_s12fix_ee.cpp`, "item 3". Forest#20 already enchanted, Temple Garden#21, Forest#22:
Wild Growth orders {21,22,20} and Utopia Sprawl orders {22,21,20}.

**Repro:** `S10r__EE__Stompy__01`, `"stop_after_round": 4`. **Expected:** the second land aura goes on a
different land from the first.

---

## #5 (part) O-Ring on Stompy's T2 Llanowar Elves (NOT changed: USER question Q3)

**Mechanism** (S11__EE__Stompy__00 seq 21-23). The searched vote had `Oblivion Ring > Llanowar Elves` and
`> Fyndhorn Elves` **exactly tied** across the 8 worlds (T13 T8 nw T7 T15 T6 T9 nw). `> Priest` was
bound-dropped after the no-win worlds 1-2. The tie went to battlefield order. Stompy's provider declares no
`ThreatTier` (`StompyDuel` has none), so nothing told EE that a 1-drop dork is a poor O-Ring target next to what
Stompy plays on T3. The existing `MTG_EE_ORING_HOLD` covers only targets that are inert to EE itself.

**No code change:** both remedies are USER-owned (an opponent-classification order, or a lossy hold prune).

---

## USER questions (default taken in each case; nothing is blocked)

**Q1. Pitch-bucket default (`MTG_DUEL_EE_PITCH_BUCKET`).** The bucket restriction removes pitch candidates
before the 2-turn pitch search runs. I set it ON because it applies your 1v1 discard-bucketing ruling to the
FoV pitch (a discard), and the search's 2-turn `DefenderLeaf` cannot see EE's engine value, which is the defect.
There is no A/B yet (inference-only brief). Measurement owed: an EE-vs-small-set A/B at K=8, arm `=0` vs `=1`.
**Default taken: ON. Keep it, or hold it OFF until that A/B?**

**Q2. The FoV cast/pass aggregate (#8b).** Today the K=8 determinisations are SUMMED per key, so one
determinisation reaching a better leaf tier outweighs seven that are equal or worse on clock. Numbers:
* r3 end step: pass `8/0/8/9/-8000/-237/-81` vs cast `8/0/9/2/-5005/-174/-80`. The tier moved 8 -> 9 from one
  det, and cast spent FoV plus a pitch on a 0-counter Vial.
* r1: `8/0/8/46/-8000/-57/-10` -> `8/0/8/79/-8000/-35/3`.

Options:
* (a) a tally aggregate (the option that wins more of the K worlds), per fov-audit §10.4;
* (b) a longer horizon (`fov_window_turns` 3), which costs roughly 1.5x per FoV window;
* (c) a reliability threshold for a pitched cast (cast only if it is at least as good in a majority of worlds).

**Default taken: no change (the SUM stays) until you pick.** My recommendation is (c), which is the narrowest.

**Q3. O-Ring target vs a 1-drop dork (#5).** Options:
* (a) give `StompyDuel` a `ThreatTier` ORDER (Priest / Archdruid / Hoof above the 1-drop dorks). This is an
  order only, and it matches your "classify all cards" prune ruling.
* (b) an EE O-Ring hold-for-threat prune (lossy, OFF until data plus your agreement).

**Default taken: neither. (a) is my recommendation.** It belongs to the Stompy topic owner or a follow-up,
since it changes the opponent's provider.

---

## Syntax check

`g++ -std=gnu++20 -fsyntax-only` (int13k compile_commands, this tree's `src/`), run through `box_lane.sh --slots 1`,
2027-01-01 18:32-18:40 UTC. **All OK, 0 errors:** `src/ai/duel/EnchantedEveningDuel.cpp`, `src/ai/duel/EeHandEval.cpp`,
`src/duel/DuelRunner.cpp`, `src/ai/TurnSolver.cpp`, `test/unit/test_s12fix_ee.cpp`, `test/unit/test_duel_wp10e.cpp`.
The only warning was the int13k PCH's `-Winvalid-pch` settings note. Headers `DecisionProvider.h`,
`EnchantedEveningDuel.h` and `EeHandEval.h` are covered through those includes. NOT built, unit tests NOT run,
no replay run: the combined branch does those.
