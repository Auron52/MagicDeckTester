# s12fix-tiefix: set 11 fix queue items 17 and 15

Branch `wip/s12fix-tiefix`, based on `wip/ctl-int13kc` 72048bd8c3. Inference plus one replay. Nothing was built, and the
unit tests were not run. Syntax check: `g++ -fsyntax-only` with the int13k Release compile commands, rewritten to this
tree, run through the lane on 5 TUs (AIEngine.cpp, StompyDuel.cpp, test_s12fix_tiefix.cpp, test_duel_lifetwin.cpp,
test_s11fix_burn.cpp). Result: **5 OK, 0 errors.** Script and logs: `build/scratch/s12fix-tiefix/{syntax.py,logs/syntax/}`.

| item | change | flag | default | unit test |
|---|---|---|---|---|
| 17 | `StompyDuel::ThreatTier` (ST1): Stompy's own threat tiers, read by the opponent's removal ORDER | `MTG_DUEL_STOMPY_THREAT` | ON (an order only) | `test_s12fix_tiefix.cpp`, two "item 17" cases |
| 15 | the land-swap twin's search moved unchanged from the AIEngine NC-K vote into `lifetwin::LandSwapTwins` (`src/ai/LifeTwin.h`), plus a fixture of the S11__MBurn__EE__00 seq 31 board | `MTG_NCK_LAND_SWAP` (existing) | ON (unchanged) | `test_s12fix_tiefix.cpp`, "item 15" case |

---

## #17: O-Ring on a T2 mana elf (S11__EE__Stompy__00 seq 23)

### Finding: the search did NOT tie Priest and the elves

The queue entry says the choice "ties exactly". That is true only for **Llanowar Elves vs Fyndhorn Elves**, which are
the same card (`{G}`, 1/1, `{T}: Add {G}`). An exact tie between them is correct, and either pick plays the same.
**Priest of Titania scored strictly worse, and the sound bound dropped it.** From the set-11 trace (seq 21's `why`), reproduced exactly by
the replay below:

```
cand 1  {Forest + Wild Growth@20 + Oblivion Ring>OR700034 (Llanowar)}  T13 T8 nw T7 T15 T6 T9 nw   <= PLAYED (6/8)
cand 11 {... Oblivion Ring>OR700030 (Fyndhorn)}                        T13 T8 nw T7 T15 T6 T9 nw   (exact tie with cand 1)
cand 7  {... Oblivion Ring>OR700042 (Priest)}                          T13 nw nw T7 nw  -  -  -    (dropped by the sound bound)
```

After worlds 1 and 4, the Priest line could win at most 2 + 3 = 5 of 8 worlds, against the leader's 6, so the bound cut
it. A threat tie-break cannot change this outcome. Priest already led the generic removal order before this change
(RemovalValue: mana value 2 against 1), and it leads the new ST1 order too. The O-Ring target enumeration at seq 23 is
the same under both orders, so the seq-23 play is unchanged.

### Why worlds 1 and 4 differ: the evaluation is not blind, and the horizon is not the cause here

The vote is not blind to mana denial. A line that removes a starting **mana creature** reads the forecast replayed
without it (`RemovalCounterfactual`, `src/duel/DuelLandForecast.cpp:610`: "A starting mana creature gone from the line
counts as a land gone", `Forecast::start_mana`). So each O-Ring target gets its own counterfactual Stompy game, played by
Stompy's own engine at Stompy's settings. The difference comes from how Stompy plays those counterfactual games.
Replay traces (`MTG_DUEL_LA_TRACE`, `MTG_DUEL_FC_TRACE`; forecast horizon 3 Stompy turns in both worlds; the deciding
plays fall inside it):

* **World 4** (Stompy's sampled hand: Worldly Tutor + Forest).
  * With Priest gone: Sol Ring, then Worldly Tutor puts **Elderscale Wurm** on top, cast the next turn, then Natural
    Order into Craterhoof. Elderscale's floor ("damage that would reduce your life total to less than 7 reduces it to 7")
    blanks EE's only win, combat damage. EE reads **no win**.
  * With Fyndhorn gone (Priest stays): Sol Ring, then Turntimber Symbiosis finds a second Priest, and Worldly Tutor puts
    **Craterhoof** on top. The Craterhoof swing comes on forecast turn 3. EE's Wave lines survive it, and EE reads **win T15**.
* **World 1.**
  * With Priest gone: Natural Order into Craterhoof on forecast turn 1. EE reads **no win**.
  * With Priest present: Stompy ramps (a second Llanowar, attacks with 1/1s) and casts Ghalta + Craterhoof a turn later.
    EE reads **win T8**.

So in 2 of the 8 worlds, Stompy's own engine answers "Priest gone" with a faster line, or one worse for EE (Elderscale),
than it plays with Priest on board. The vote reads that as a real difference, and that reading is legitimate: the
forecast is Stompy's real decision-maker on one determinised hand, not a stand-in. It is a small sample, though (one
hand per world, 2 worlds). Stompy's World-1 choice to ramp with Priest on board instead of Natural Order into
Craterhoof is judgement, not a clear misplay (with Priest present the swing is 19 against EE's 20). I found no engine or
model defect to fix here.

Side observation, not acted on: the forecast horizon's static tail (nothing develops after the last forecast turn) can
hide a threat tutored to the top on the last turn. In world 4 the 2-round add-set games (`MTG_DUEL_FC_ADD_TRUNC`) end
right after Worldly Tutor. Their rounds past the addition's round are never read (that fold's stated invariant), and the
k=3 reads above do show the Craterhoof turn. So this is not what decided seq 23.

### The change: ST1, Stompy's threat tiers (order only)

The queue asked for a Stompy ranking used only to break ties (Priest, Archdruid, Craterhoof above the one-drop elves).
The repository mechanism is `DecisionProvider::ThreatTier`, declared by the OWNER and read by the remover's
`DuelBase::OrderByThreat` / `ThreatKey` behind `MTG_DUEL_THREAT_ORDER` (USER Q4, 2026-12-22). Merfolk and EE already
declare one. It is an ORDER: every target is still searched, the search's exact ties go to the first target, and the
beyond-horizon unpinned pick (a permitted playout greedy) takes the first. It removes nothing.

`src/ai/duel/StompyDuel.{h,cpp}`: `StompyDuel::ThreatTier`, following `docs/design/duel-threat-tiers-draft.md` section 7
(ST1), with two amendments (below):

* **T0:** Elderscale Wurm while the remover races (Stompy's life <= 7 + the remover's on-board power).
* **T1:**
  * the fatties, ranked by power: Ghalta, Worldspine Wurm, Apex Altisaur, Terastodon, Vaultborn Tyrant, and Elderscale otherwise;
  * Elvish Archdruid (+20) and Priest of Titania (+15), while no fatty or Craterhoof is out and Stompy has 4 or fewer
    mana sources, or it is turn 1-3;
  * Call of the Wild with 4+ sources;
  * the one-drop mana (Llanowar, Fyndhorn, Elvish Mystic, Sol Ring: +5) on turns 1-3 with no fatty out. This keeps them
    **below** Priest and Archdruid.
* **T2:** Craterhoof's resolved body (+90), Hornet Queen (+70), Archdruid / Priest / Call of the Wild outside their T1
  condition (+60 / +55 / +30), World War Hulk (+40), the dorks later (+20), and any other creature by power.
* **T3:** lands.

Amendments to the draft, both for you to confirm:

* (a) The draft put Craterhoof's body at T3 (below the dorks). I put it at the top of T2, above every dork, per the
  queue's "Craterhoof above the one-drop mana elves". A resolved Craterhoof is a 5/5 haste trampler.
* (b) The draft's "T1 on turns 1-3" for the dorks would put them level with Priest and Archdruid. Priest and Archdruid
  are also T1 on turns 1-3, with higher sub-scores, so a dork never outranks them.

Non-order reads of a declared tier exist only behind default-OFF levers (`deckprune::OwnerDeclaresKeyThreat`: Terastodon's
"clearly hit" under `MTG_DUEL_PERM_RANK`, and the Stompy tutor shortlist's Breaker condition under
`MTG_DUEL_STOMPY_TUTOR_SHORTLIST`). With the defaults, ST1 is a pure order.

**Where play moves** (against the generic RemovalValue order):
* Vaultborn / Elderscale / Ghalta now lead a resolved Craterhoof, where mana value used to put the Craterhoof first.
* Elderscale goes first while the remover races.
* Sol Ring drops to the dork level when not early.
* Call of the Wild rises with 4+ sources.

This affects every deck's removal aimed at Stompy (EE's O-Ring, Wave and Force of Vigor sets, Burn's creature burn, and
so on). It is an order, so the regression tier GT moves only where a search tie or an unpinned pick lands differently.

**Flag:** `MTG_DUEL_STOMPY_THREAT`, default ON (the fix brief: "Flag ON if it is a pure tie-break"). `=0` returns 0 for
every Stompy permanent, which restores the generic RemovalValue order.

**Unit tests** (`test/unit/test_s12fix_tiefix.cpp`):
* "item 17: ... seq 23":
  * early tiers: Priest 315 > Llanowar = Fyndhorn 305 > Forest 100;
  * EE's `EtbExileNonlandTargets` orders Priest, Llanowar (untapped), Fyndhorn (tapped);
  * Archdruid > Priest;
  * at turn 6 with 7 sources: Archdruid 260, Priest 255, Llanowar 220.
* "item 17: a fatty leads ...":
  * EE's O-Ring order is Vaultborn, Craterhoof, Llanowar (generic: Craterhoof first);
  * Ghalta > Elderscale at Stompy 20 life; Elderscale = 420 (T0) and first at Stompy 13 life against a 6-power EE board.

**Repro:**
* Job `S11__EE__Stompy__00` (from `build/scratch/duel/set11/manifest.json`), `"stop_after_round": 2`.
* Manifest and run script: `build/scratch/s12fix-tiefix/r17/{m.json,run.sh}` (set `BIN`).
* **Expected with int13k-d:** seq 23 is unchanged: O-Ring on Llanowar (cand 1). cand 7 (Priest) reads
  `T13 nw nw T7 nw` and is bound-dropped, as in set 11.
* This is the check that ST1 does NOT move this decision; the unit tests cover where it does.

The replay on int13k-a (`build/scratch/int13k/mtg-int13k-a`) reproduced the set-11 play through A's T2 exactly (EE T1
Forest + Sprawl; Stompy T2 Forest + Llanowar + Priest; the same 19-candidate vote and per-world rows). Wall time was
about 25 min on one thread with the traces. It was stopped after the vote (my own experiment). Its log is
`build/scratch/s12fix-tiefix/r17/batch.err.gz`.

---

## #15: a direct check for the land-swap twin (NCK_LAND_SWAP, int13k-a validation v4)

**Problem.** v4's repro (S11__MBurn__EE__00 round 3) no longer reaches seq 31's board: on int13k-a the game diverges
at EE's T1 (a basic Forest, where set 11 played Temple Garden; `build/scratch/int13k/record_tail.md` row v4). So the fold
was untested in play, and only its pure pieces (`nck::LandSwapGroup` / `LandSwapOrder`) had unit tests.

**Change.**
* The swap's search moved **unchanged** from the AIEngine NC-K vote (`src/ai/AIEngine.cpp`, the LAND-SWAP TWIN block)
  into `lifetwin::LandSwapTwins(wv, P, p_life, is_pre_combat)` in `src/ai/LifeTwin.h`. The search enumerates the world
  view's root plans and keeps those that make the same plays (`SpellsKey`) on another land group. It skips a fetch
  costing at least `p_life`, and a land from the library top or the graveyard. It returns the candidates in
  `LandSwapOrder` (basics first).
* `lifetwin::LandSwapOn()` reads `MTG_NCK_LAND_SWAP` on each call, not cached, so a test can set it. It is read once per
  vote, so the cost is nil.
* The vote now calls the helper, under the same gate, cap, leader selection and `p_life`. Behaviour is identical (the
  leader's group is computed once instead of once per enumerated plan).

**Unit test** ("s12fix-tiefix item 15" in `test/unit/test_s12fix_tiefix.cpp`). The fixture is seq 31's board:
* EE at 11 life, with Temple Garden and Forest out.
* EE's hand: Oblivion Ring, Enchantress's Presence, Forest x2, Wooded Foothills, Utopia Sprawl, Windswept Heath.
* EE's library: Forest, Plains, Temple Garden, Forest.
* Burn's two Mountains and two Swiftspears.

Every enumerated Wooded Foothills plan that casts something is a leader shape. The test checks:
* With the lever ON:
  * at least one leader gets a swap whose first entry is the basic **Forest** (rank 0), with the same `SpellsKey`;
  * only one Forest (the two in hand are one group);
  * never the Windswept Heath (same 1 life) and never another Foothills variant;
  * if a Utopia Sprawl leader exists, one of them gets the Forest.
* With `MTG_NCK_LAND_SWAP=0`, set in the test through a scoped environment variable: **no swap for any leader**, which is
  set 11's seq 31 shape (all candidates were Foothills lines).
* `p_life = 0`: no swap.

The test is written against the generic provider (EE's duel class is not attached), which enumerates the same
fetch-crack plans as the set-11 keys show (`Wooded Foothills(x1) #sacsrc`). Because it is unbuilt, the parent's unit
run is its first execution.

**Repro:** the unit test (`mtg-test -tc="s12fix-tiefix*"`, 3 cases). No game repro: the game no longer reaches the board.

---

## USER questions (defaults taken; nothing blocks)

**Q1. Stompy's threat tiers (ST1), shipped ON.** Your Q-D ruling (2026-12-19) was *"Let's approve deck by deck"* for
opponent-side rules. The fix brief asked for the Stompy ranking ON as a pure order. So ST1 is ON
(`MTG_DUEL_STOMPY_THREAT=1`), built from the section-7 draft with two amendments:
* (a) Craterhoof's resolved body goes at the top of T2, above every dork. The draft had it at T3, below the dorks.
* (b) Priest and Archdruid are also T1 on turns 1-3, so the one-drop dorks never outrank them.

It changes no decision at seq 23 (see above). It does move removal orders where a fatty and a resolved Craterhoof, or
Elderscale during a race, compete. There is no A/B yet (inference-only round). **Keep it ON, or hold it OFF until an
EE-vs-Stompy A/B?** Default: ON.

---

## Commits

* 5510058de4: the code, the test and the CMakeLists line (syntax checked).
* this record (next commit).
