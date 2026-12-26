# Duel: searched main 2 and the as-late-as-possible (ALAP) main-1 prune

Branch `wip/duel-m2-alap` (base `wip/ctl-integrated` e01ddc579). Status: **built into the branch; measurements pending
(the paired A/B below is the parent's big job).** `MTG_DUEL_SECOND_MAIN` is default ON, as a completeness change.
`MTG_DUEL_ALAP_M1` is default OFF until both failure modes are verified and the USER agrees.

## The USER rulings (verbatim)

* 2026-12-26 (X-1): *"For searched main 2 actually in 1v1 you kind of want to cast only stuff in the first main when it
  actually impacts combat. That is what makes this a little tricky and unfortunately needs significant tweaks. The
  reason is that you want to force the opponent to decide how to handle your combat before giving them any other
  information. If we can do this in a way that doesn't mess up the goldfish play that would be ideal, but it may be
  better to have them both play this way at the end. This is basically an extension of my cast as late as possible
  rule."*
* 2026-12-22 (ALAP; full text in `duel-open-questions-2026-12-22.md`): *"later is always better if it has no negative
  effects both because we get more information and because it is usually easier to cast them off guard ... You do it as
  late as possible while still casting it where you are allowed to and not missing out on any benefits."* and *"I don't
  think we need to do greedy to prune this. We can prune the earlier timings after verifying that they are worse. This
  is not actually a greedy decision, just a provider heuristic that we can test ... where this can go south is if we
  miss a benefit for the opponent or a detriment for us from waiting or on the other end overcorrect for a perceived
  benefit/detriment and cast too early."* The same day's additions: mana lost across phases is a reason to cast early;
  cantrips go first; instant-heavy decks hold instant draws to the opponent's end step.
* 2026-12-22 (prunes): *"Prunes can definitely remove lines if the data shows them to be safe and I agree with the
  ruling."* A non-clairvoyant loss is a defect to fix (a bug, or a prune that is wrong as written). Confirm it on a
  second seed set. The defect may be on the opponent's side.

## 1. Searched main 2 for every duel side (`MTG_DUEL_SECOND_MAIN`, default ON)

**Before:** a duel side searched its post-combat main only when its deck's goldfish play did
(`GoldFishRunner::DeckUsesSecondMain`). Every other deck cast everything in main 1, in front of the opponent's blocks.
That was a completeness gap: "attack first, then cast" could not be found.

**Two switches decide main 2, and both must agree:**
* `AIEngine::SetSearchPostCombat` gates the executor's `play_this_phase` and is passed as `second_main` to every
  TurnSolver call. The rollout and the executor read the same switch, so they stay in lockstep.
* `GameState::uses_second_main` is the structural gate of `MainPhaseFilterActive` and of the providers' phase filters.

**Where it switches on:**
* `DuelChannel.cpp PrepareDuelState` sets `uses_second_main` on every duel state. This covers the in-process runner, the
  split/viewer path and the scratch states.
* `DuelRunner.cpp ApplyDuelSecondMain` sets both switches in the duel's `begin` (and in the DPE lever replay).
* `DuelSplit.inc` covers the split path: SplitBegin, the model AI and FreshXAi.
* `main.cpp` sets `auto_second_main` for the duel-human path.

**Timing:** it switches on **after the mulligan**. The mulligan keeps the goldfish answer, so every arm of an A/B keeps
the same hand and the arms pair per game.

**Goldfish play is untouched:** no goldfish path reads the lever, and the new card field, heurarm slots and census hook
are inert outside a duel. The goldfish identity check below confirms this.

**Cost:** the cost is unmeasured. Goldfish main 2 cost 1.6-4x in some decks. The A/B reports CPU per deck per arm.

**Pre-existing defects fixed on the way (BatchRunner):**
* Side B's `second_main` was computed before its `b_flags` were parsed and under no arm, so a side-B main-2 lever was
  ignored. It is now computed under B's arm.
* A job-level `"b_flags"` (or `"a_flags"`) was silently ignored, so a treatment arm ran as the control. It is now refused
  with an error naming the right place: side A uses `"flags"`, side B uses `"duel": {"b_flags": ...}`. Earlier manifests
  that used a top-level `b_flags` (for example `build/scratch/duel/stage3_stack/manifest.json`, the AH/DR arms) measured
  their side-B lever as OFF.

## 2. The ALAP main-1 prune (`MTG_DUEL_ALAP_M1`, default OFF)

**Mechanism:** a provider prune, never a pick. `DuelBase<Base>` (src/ai/duel/DuelBase.h) overrides
`ClassifiesMainPhases` / `MainPhaseOverride`, and answers `Main2` for a hand cast whose premise check finds no main-1
benefit. The engine's existing pre-combat phase filter (`TurnSolver::CollectActions`, `MainPhaseFilterActive`) then
drops that cast's main-1 timing for the search, the rollout and the executor alike.

**Why the phase classification route, and not `CollectedActionAllowed`:**
* The engine's order-condemnation stamp condemns only Main1-classified cards, and the post-combat half filter drops only
  Main1 overrides. So an ALAP-moved cast can never be deleted, only moved.
* The filter already stands down at d0, in human play, and while a prowess attacker is available.

**What it guarantees:**
* Main 2 always offers the cast.
* "Do nothing more" is never pruned (the filter removes casts only).
* Every other option stays searched.

**Override order:**
1. A deck's own `Main1` or `Main2` answer stands.
2. Only a `Both` answer, or no answer, is open to the prune.
3. A side whose provider is not a `DuelBase` (no duel class) is untouched.

**The premise check** is `duelprov::AlapM1KeepReason` (src/ai/duel/AlapM1.cpp). It is per card and side-agnostic: it reads
the ACTIVE player's view, so either duel side asks the same question. The card's own bits are computed at load time
(`CardDefinition::alap_m1`, src/cards/CardDatabase.cpp) from audited raw-key whitelists, following the precedent of
`walk_bound_audited` / `fodder_inert`. A card with any key, template or keyword outside the whitelists is **Unlisted and
keeps main 1** (fail-safe). The census counts these, so the list can grow.

### The premise list (keep the main-1 timing when ANY holds)

| item | keeps main 1 when |
|---|---|
| unlisted | the card has a template, parameter key or keyword not yet audited (fail-safe) |
| dig | it draws / looks / tutors / scries (USER: cantrips go first, to settle the plan) |
| activate | its own ability is usable the turn it arrives (planeswalker loyalty, a costed noncreature activation) |
| protect | it protects our permanents from a response during this combat |
| watch | it is a cast-draw or cast-pump engine (every later cast this turn benefits) |
| board-watch | our battlefield holds such a watcher (this cast triggers it before combat) |
| mana-now | floating mana would empty at the end of the phase (USER: mana lost across phases) |
| haste | the creature or its token can attack this turn (own haste, a lord's or equipment's haste grant) |
| attack | a pump / lord / anthem / evasion or walk enabler / equipment / aura, while one of our creatures can attack this turn (a creature that can attack, or a haste creature in hand) |
| animate | it makes non-creatures creatures while we hold one that could attack |
| interact | removal / bounce / tap / fight / steal / can't-block / discard, while one of ours can attack and the opponent has a nonland permanent |
| removal | a noncreature spell that can target a creature or permanent, under interact's condition (face-only burn waits: X-1, the opponent decides combat first) |
| mana | it makes mana now (rock, ritual, land aura, extra land, cost reducer) while another nonland card waits in hand |
| deck-rule | the deck's provider would refuse this cast in main 2 (`RestrictsMain2Casts`, or a main-2-only `CollectedActionAllowed` refusal): pruning main 1 would delete it |

**Not modelled** (the verification looks for these):
* A cast that changes what the opponent may do during this combat, beyond the items above.
* Hand-size readers in combat.
* Combat damage triggers that read a permanent count.
* The deck-rule item is judged on the main-1 state.
* Discard counts as interact only when the opponent has a nonland permanent (imperfect).

**Small-set examples:**
* Pruned to main 2 when no combat is affected: Kumena's Speaker and Aether Vial (Merfolk), Emrakul (Cyclone), and
  face-only burn without a creature target.
* Kept in main 1:
  * Merfolk lords (attack), Silvergill Adept (dig), Brainstorm / Ponder / Light Up the Stage (dig), Seething Song and
    Utopia Sprawl (mana).
  * Swiftspear and Craterhoof (haste), Chandra (activate), Parallax Wave and Toxic Deluge (interact).
  * Opalescence / Enchanted Evening (animate), Enchantress's Presence (watch), Sterling Grove (protect + tutor = dig).

## 3. Verification of both failure modes

### (a) Missed benefit: the prune removes a main-1 line that was better

1. **Paired A/B** (`scripts/duel_m2alap_manifest.py`): arms **M2 -> ALAP** (both sides) and **M2 -> ALAPA** (seat A only,
   against the M2 control). Every lost deal is a candidate.
2. **DPE on the M2 vs ALAPA pairs**:
   * Only side A's levers differ, so DPE's decider is side A. It finds the first divergent half-turn and values each
     arm's decision there over M re-draws.
   * A negative mean on a half-turn where ALAP moved a cast to main 2 is a missed benefit. Name the mechanism and add a
     premise item, or fix the bug.
   * Then run `recovery` (the worse arm at d8 b0 for that half-turn) for the adoption bar.
3. **Confirm** on seed set 2 before treating any loss as real (USER: variance).
4. **Check the opponent's side** (USER): look for the opponent mis-responding to a main-2 cast (its model, forecast or
   card handling), not only the searching side.

### (b) Overcorrection: the premise keeps main-1 casts it should not

1. Run the A/B with `MTG_DUEL_ALAP_CENSUS=1`, and use `=2` for a per-cast sample.
   * Every real cast is counted by phase and verdict: `m1_keep` by reason, `m1_prune` (should be 0 under the lever), and
     `m2_keep` / `m2_prune`.
2. Sample the `m1_keep` casts per reason (`[alap-cast]` lines plus the game logs) and judge whether the early timing
   bought anything. A reason that keeps a large share with no visible benefit is too broad: narrow its condition.
   * `unlisted` counts are the audit to-do list.
3. Compare per-deck M2 vs ALAP results. A deck that does no better under ALAP, while its `m1_keep` share stays high, is an
   overcorrection candidate.

### Commands (for the parent; one big job at a time)

```
W=/workspaces/MagicDeckTester/.claude/worktrees/duel-m2-alap
python3 $W/scripts/duel_m2alap_manifest.py <dir>/ab1.json --deals 10 --set 1      # 200 deals x 4 arms = 800 jobs
MTG_DUEL_ALAP_CENSUS=1 MTG_PGO=0 <bin> --batch <dir>/ab1.json --threads $(nproc) 2> <dir>/batch.err
python3 $W/scripts/duel_m2alap_report.py <dir>/batch.err
# DPE on the seat-A ALAP pairs (failure mode a):
python3 $W/scripts/duel_dpe.py locate <dir>/ab1.json <dir>/dpe --arms M2,ALAPA
python3 $W/scripts/duel_dpe.py run <dir>/dpe locate --bin <bin> --tree $W
python3 $W/scripts/duel_dpe.py plan <dir>/dpe --m 8 --decider a
python3 $W/scripts/duel_dpe.py run <dir>/dpe cont --bin <bin> --tree $W
python3 $W/scripts/duel_dpe.py report <dir>/dpe --worst 10
python3 $W/scripts/duel_dpe.py recovery <dir>/dpe --pairs <worst rests> --m 8 --worse y
# confirmation set: --set 2
```

## 4. Measurements

Pending: the parent runs the A/B.
* Unit tests (burst m2alap1, 2026-12-26): 5848 / 5849 pass, including all seven cases of
  `test/unit/test_duel_main2_alap.cpp` (card bits, each premise item, flag readers, PrepareDuelState, provider hook,
  engine filter, whole duels). The one failure was the census-traits source guard, which matched the new
  `Side::census` member. It was renamed `alap_census` (b4223e577) and that case now passes.
* Goldfish identity (2026-12-26): **IDENTICAL**. The check used 20 smoke-derived jobs: Merfolk, Stompy, Midrange
  Burn, Cyclone, Auras and Fungus at d0/d3/d5, plus Hinata at d0/d3, with 1504 games in all. It compared the branch
  binary against the base binary, both run from this tree, by per-job digest
  (`build/scratch/duel/m2alap/post_build.sh`, `gfid_*.cmp`).
* A job-level `b_flags` is refused (exit code 1, with the error message naming the right place).
* Census sanity (8 duels, arms M2 and ALAP, `MTG_DUEL_ALAP_CENSUS=2`): under ALAP almost every main-1 cast carried a
  keep reason (dig, attack, haste, removal, mana-now). Main-2 casts in the ALAP arm include Fyndhorn/Llanowar Elves,
  Priest of Titania, Tide Shaper, Cosi's Trickster, Phantasmal Image, Price of Progress and Skewer the Critics. Two
  main-1 "prune" verdicts appeared under the lever:
  * Kumena's Speaker was put in by Aether Vial, which `LogCastSpell` reports as a cast paid "Vial".
  * Terastodon is unexplained so far; Call of the Wild's put is the suspect.
  * Fix (census only): Vial, free and flashback reports now count as `other`, and `[alap-cast]` prints `paid=` so
    any remaining case can be read.
  * The set-1 A/B binary (frozen at 03:16) predates the fix, so its census counts a Vial or free put in the main-1 or
    main-2 tallies.
  * The census verdict is computed when the cast is logged (after payment, card off the hand), so it can differ from
    the filter's verdict at enumeration for `mana-now` and `mana`.

## 5. Goldfish option (not adopted; the USER's call)

X-1 allows *"it may be better to have them both play this way at the end"*. The same premise check could run in a
goldfish provider. With no opponent, the "interact" and "removal" items lose their condition, and the remaining value of
waiting would be information only (the next draw does not come before main 2), so the goldfish effect is expected to be
small and mostly a search-cost saving. **To do:** measure the same rule on goldfish on a held-out sample and report it to
the USER. Do not adopt it.

## 6. Known limits

* **Split-path scratch:** `ScratchX` (DuelSplit.inc) imports X's scratch on Y's thread, so with ASYMMETRIC per-side
  `MTG_DUEL_SECOND_MAIN` arms in the viewer split it reads Y's arm. The symmetric default is unaffected.
* **Census scope:** the census runs in-process (RunDuel) only, not in the split/viewer path.
* **Deck coverage:** a deck with no duel provider class plays its goldfish provider, and ALAP is inert there.
