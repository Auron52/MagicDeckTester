# int11 integration record (wip/ctl-int11)

Integrator: int11 agent, 2026-12-28. Base: origin/feature/control-mode 964e04b20 (= int10 landed). Worktree
`.claude/worktrees/ctl-int11`, branch `wip/ctl-int11` (pushed after each consistent step).

USER direction (2026-12-28, verbatim): "Ideally if we do some CPU work it would be on a combined branch. (at the end)"
and "there is little to no reason to handle these separately when it comes to the CPU. Inference yes, we want to do as
much as we can in parallel, but we only have one CPU." So every feature branch below arrived UNBUILT; this branch is
where they are compiled and unit-tested, in as few builds as possible.

## 1. Picks (phase 1)

| order | source branch | source commit(s) | int11 commit(s) | notes |
|---|---|---|---|---|
| 1 | wip/duel-fetchhold | 722c8b7c4 (+ docs 88bd19a28 633f73d57 df35f7638) | f59386584 (+ 36922deb1 175df1df7 79391da57) | clean |
| 2 | wip/duel-rootkey | ed0e622d9 (+ docs 51e1f875e) | 4000cbb89 (+ 14782697d) | clean |
| 3 | wip/duel-hiddenhand | 22cb14ad1, b9683ab3a (+ docs 46fa2dd50) | 8d1586edb, f0a6222b7 (+ 158ed81ba) | CONFLICT nck::RootKey (sec. 2.1) |
| 4 | wip/ctl-8rack | f2eb6caa0 | 31c6c5394 | CONFLICT OpponentDiscard.h (sec. 2.2); deck file identical to origin/wip/new-decks-20261228 |
| 4a | (parent correction) | -- | 973e1e29f | Liliana -2/-6 self-target prune default OFF (sec. 2.3) |

## 2. Conflicts and resolutions

### 2.1 `src/ai/NcK.h` (rootkey vs hiddenhand)
* Includes: both kept (`EnvFlags.h` for MTG_NCK_KEY_AXES, `OpponentDiscard.h` for the H4 key).
* `RootKey`'s per-action tutor token: hiddenhand's H4 rule replaces the plain `">" + tutor_target` (a reveal-and-pick pin
  at the opponent, and the unpinned whiff, both emit ONE `>@hand` token), then rootkey's `AppendActionAxes` follows
  under `axes`. Both the pick variants and the whiff carry the same `player_target`, so the `#pt1` axis token does not
  split them. b9683ab3a's `ActionCastDef(a)` whiff test applied on top cleanly.

### 2.2 `src/core/OpponentDiscard.h` (hiddenhand vs 8rack, `ResolveTargetedDiscard`)
Per the parent's merge note, 8rack's owner-choice block (Raven's Crime, Wrench Mind) runs FIRST and returns, i.e.
OUTSIDE hiddenhand's `RealHandScope`. Two integration edits inside `OwnerChoiceDiscard` (they also cover Liliana's +1
opponent half, which reaches it through `g_owner_choice_discard_fn`):
* the opponent's model choice holds off `g_play_discard_chooser` (as Syphon Mind's H6 path does), so a human caster is
  never asked to pick from the opponent's sampled hand;
* after discarding at the opponent (`who != controller`, `who == 1`) on a receiver state (`DuelRecvHand`), it calls
  `duelhook::g_record_owner_discard(state, n)` so the REAL owner discards in its own process (a no-op off the duel
  driver's real state). GAP wrench_mind_owner_alt stays: the wire has no "an artifact" field, the owner discards N.

### 2.3 Parent correction: Liliana of the Veil -2/-6 self targets
`DeckProvider::OffersEdictSelfTarget` (base class, DecisionProvider.h) now returns true unless
`MTG_EDICT_SELF_PRUNE=1` (default OFF): the self targets are OFFERED. A new lossy prune needs data + USER agreement
(USER 2026-12-22: "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling.").
Changed in the base class rather than only in EightRackProvider so no provider inherits an unagreed prune. Tests: the
two 8 Rack cases that read the opponent-only menu pin a pruning provider; a new case checks the default offers both.
cards.json oracle bracket + TurnSolver comment updated.

## 3. Lever table (every lever the integrated branches add; defaults unchanged except 2.3)

| lever | source | default | meaning of =0 / the other arm |
|---|---|---|---|
| MTG_DUEL_FETCH_HOLD_ALL | fetchhold | ON | Tarn/Delta/Misty keep the goldfish immediate-fetch shim on a duel side |
| MTG_DUEL_EOT_HOLD_TIES | fetchhold | ON | EOT crack wins exact ties (old order) |
| MTG_DUEL_NODROP_TIMING_FOLD | fetchhold | ON | no DuelLandTimingFold on the no-drop path |
| MTG_NCK_KEY_AXES | rootkey | ON | old RootKey + old WP table (byte-identical) |
| MTG_DUEL_HIDDEN_HAND | hiddenhand | ON | pre-route duel: no opponent hand for P20 lists, pick-keyed root key, no whiff |
| MTG_DUEL_HAND_CF | hiddenhand | ON | no hand counterfactual of the forecast |
| MTG_DUEL_DISCARD_RESOLVE | hiddenhand | ON | real resolution takes the pin / provider front (no searched re-pick) |
| MTG_EDICT_SELF_PRUNE | 8rack + int11 correction | OFF | =1: Liliana -2/-6 self targets pruned (USER question 8R-L1) |

## 4. Builds and unit results

| build | tree | result | notes |
|---|---|---|---|
| int11a (burst4, full) | 973e1e29f | build=0 (75 min, 658 steps, NO compile error in any of the four branches) | the burst's own test run was useless: cards.json failed to load ("Unknown keyword: Dredge"), so 471 cases threw; killed it (my run) and re-ran the suite through box_lane on the same binary with the fixed cards.json (`build/scratch/int11/t1.out`) |
| int11b (burst4, incremental) | 825f0fb8f minus the TurnSolver edit | build=0 (3 min: test TU + link) | diagnostic INFO in the 8 Rack tests; `-tc="8RACK*"`: 21/22 pass, Pack Rat K = 2 plan absent (root-caused, fixed in 825f0fb8f) |

## 5. Fixes per source branch

### wip/ctl-8rack (f2eb6caa0)
1. **cards.json keywords** (131b134b7): Dakmor Salvage `"Dredge"` and Raven's Crime `"Retrace"` are not loader keywords
   (`KeywordFromString` throws), so the whole card database failed to load. Both are param-modelled; keywords now `[]`
   (as Golgari Grave-Troll / Throes of Chaos).
2. **Pack Rat K >= 2 plans refused** (825f0fb8f, src/ai/TurnSolver.cpp): the subset filter's rule 1
   (`SubsetVampOutletInvalid`, armed by every TapDiscardAbility) counted a K-block's joined multiset pin as ONE hand
   name with 0 copies, so no K >= 2 Pack Rat plan survived enumeration. The slow rule now splits the pin
   (`SplitMultiDiscardPin`); `BuildVampRulePre` leaves the fast summary unbuilt when a candidate has a multiset pin, so
   fast and slow agree. Rule 8 (hand count of discard outlets) still counts one card per TapDiscard action: an
   under-count, i.e. permissive (never refuses a real line), left as is.
3. **Test expectations** (825f0fb8f): the Pack Rat emission check skips K blocks above the six Swamps (the optimistic
   emission bound credits a land drop already made: 6 + 3 = 9, so a K = 3 block is emitted and later unaffordable);
   Liliana -6 from loyalty 6 puts the walker in the graveyard (CR 704.5i, ApplyLoyaltyAbility's tail), not at 0.
4. **Blood Sun inventory** (a06eeb53f): the land param `dredge` classified as a non-battlefield ability (kept under
   Blood Sun, ruling 2) in src/cards/LandAbilityClasses.h.
5. Merge edits listed in 2.2 (owner choice outside RealHandScope + owner record + viewer prompt held off).

## 6. Deferred validation (one pooled batch for the parent)

(filled in at the end)
