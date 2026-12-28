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

### 1b. Picks (phase 2; staged on `wip/ctl-int11b` off 0eba93017 while burst int11c built ctl-int11, then fast-forwarded)

| order | source branch | source commit(s) | int11 commit(s) | notes |
|---|---|---|---|---|
| 5 | wip/ctl-cards4 | 6d0122c28 | 34edae9fc | clean (Dig Through Time, Jaya, Embereth // Battle Display alias) |
| 6 | wip/ctl-delver | 57321c29e f28979901 3dd28d510 f47e61ed8 ea590c2aa | a2e424a06 747fdcce4 f14920b10 1818f9f6f ea8da0265 | clean; DelverCounterspell routed before Counterspells |
| 7 | wip/ctl-indestructible | f48f67e02 3b9fee6a2 49540ba73 cd2ad4f8e 235cd1535 | f3ea71424 f6b02d1f5 855b5a736 d4e170d72 cf14c1808 | CONFLICTS Tezzeret vs CARDS4 (2.4); Spell Pierce kept ONCE (2.5) |
| 8 | wip/ctl-discardld | bdb2e67e3 08786c660 bcc3fb803 c4ffbf364 94447221d b693e4c89 1b8393dab c25127a2c ce3520a89 51c22194d | 6307be4db 728852894 ed3189f65 7bc5c2c85 b18a170a0 afa2cec24 c46da25ea 7262aa405 cc0592b05 4916e6123 | CONFLICTS vs 8rack / hiddenhand (2.6-2.9) |
| 8a | (int11) | -- | ae20ecf8a | ONE real-hand scope for a targeted random discard (2.9) |
| 9 | wip/ctl-gorgons | 4dc3105b8 aed21b27d 44f21ee5e d2396e9be 52fc54826 7115f5f85 e2fd269f9 24bec0fa0 9e1bc73b8 002860158 5e85563ad | a428b37a9 88120dcd8 5b5726ed0 902be1d4f c7c41202b 729154cde f838d10ad 9db3d1932 b23579387 e46915227 ff35f2176 | CONFLICTS (2.10-2.13) |
| 9a | (parent decision (b)) | -- | eff719b8a | MTG_DUEL_NC_KEEPCOND default ON; bit-field CHECKs in int() |
| 9b | (int11, 2nd integrator) | -- | 1a89b4635 fba917540 b4130dcbe | Delver bit-field binds + USER self-prune ruling (2.14); Dig Through Time 'Delve' keyword (another session); phase-2 unit-test fixes (sec. 5) |
| 9c | wip/duel-basics-order | 0fabdfc48 | b870662de | clean (2.15) |

### 1c. Picks (phase 3, third integrator)

| order | source branch | source commit(s) | int11 commit(s) | notes |
|---|---|---|---|---|
| 10 | (int11) | -- | bb1f8c7b5 | Reaper of the Wilds is a duel cross-side card (2.16) |
| 11 | wip/duel-slowfix (off 8ec5b278d) | 26d31849c 45f74827d a161dfa58 100866461 ba185404d | 689db3881 6eb25634a 5c9a174a7 bad158150 40e6adeb6 | clean (2.18) |
| 12 | wip/duel-fetchfix (off fba917540) | 24c65653b | 10851367a | clean (2.18) |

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

### 2.4 Tezzeret (indestructible) vs CARDS4 Jaya: the same Player pad byte
Both branches claimed the last pad byte of `Player` after `nc_landmiss` (`emblem_artifact_tap_draw`,
`emblem_copy_red_is`). They now SHARE it as two 4-bit fields (`: 4`), saturating at 15 (SpellEffects.h `< 15` /
`std::min(15, ...)`); sizeof(Player) 256 unchanged. Every other Tezzeret / Jaya conflict (Dominance.h folds, BuildSimKey,
loyalty descriptions, the put-in-hand effect list) kept both sides. The two tests reading the counts wrap them in `int()`
(doctest cannot bind a bit-field).

### 2.5 Spell Pierce (delver and indestructible)
Both branches added the identical data-only entry (`counter_target_spell_types`, no code). ONE entry kept (cards.json
conflict at 855b5a736 took indestructible's Force Spike block and merged the two Spell Pierce entries into one).

### 2.6 discardld vs 8rack: CardDatabase / TurnSolver unions
* `destroy_target_non_subtype` is now discardld's `std::vector<std::string>` parser; 8rack's
  `spell_target_minus_power/tough` kept beside it; every user reads `.empty()` or iterates.
* TurnSolver sweep predicates: the union (Rancid Earth threshold + P2 destroy-all + Austere Command's modal destroy-all
  + later Gorgons' Gaze of Granite).
* CardDatabase.cpp kWatch / kInert duel cross-side lists merged into single lists; params unioned.

### 2.7 ONE owner-choice discard body (Liliana Vess +1 vs 8rack's R8-B), per the discardld ledger sec. 9
* Kept 8rack's `oppdiscard::OwnerChoiceDiscard(state, controller, who, n, bool unless_artifact, pin, src)` as THE body
  (Wrench Mind's artifact alternative, the H6 chooser hold, `g_record_owner_discard`).
* Deleted discardld's duplicate `OwnerChoiceDiscardNames` and its second body. Its API
  `OwnerChoiceDiscard(state, controller, who, n, src, self_pin = "")` survives as a thin overload: the OPPONENT branch
  calls 8rack's body; only the SELF target keeps discardld's activation semantics (the Action::discard_name pin via
  PinnedDiscardIndex, else ChooseActivationDiscardIndex; madness through the activation's MadnessPin), which a loyalty
  activation needs and a cast's OwnerPickPin does not carry.
* Syphon Mind (`ResolveEachOtherPlayerDiscards`) keeps hiddenhand's H6 loop (discardld had refactored it onto its Names
  helper).
* `IsTargetedDiscard` keeps 8rack's `IsOwnerChoice`; discardld's `LoyaltyDiscardsOpponent` added for
  `IsOpponentDiscardCard` (the union: P20 spells, owner choice, both Lilianas' loyalty discards, Specter, Tourach), so
  Liliana Vess also gets the hidden-hand `kZoneHand` read bit (DuelZoneWire.cpp keeps both the P20 line and Vess -8's
  graveyard bit).
* Test port: DLD-c's "passive opponent, no library dealt -> the first card" now accepts the owner model's card (8rack's
  body ranks with ChooseNonCleanupDiscardIndex, as hiddenhand H6 requires).

### 2.8 The shared edict body and the self-target hook (Consuming Vapors vs 8rack's Liliana -2)
* ONE `SacrificeCreaturesChosenBy(state, controller, victim, n, self_pin, source_name)` (discardld's, factored out of
  Portal, returns the last-known toughness Vapors gains). 8rack's `ResolveEachOpponentSacrificesCreaturesEtb(..., const
  char* src = "Portal to Phyrexia")` is a wrapper over it with the source name (Liliana -2 at the opponent).
* `DecisionProvider::OffersEdictSelfTarget`: the PERMISSIVE default (parent decision (a)): returns true unless
  `MTG_EDICT_SELF_PRUNE=1`. Under the prune, discardld's out-of-line logic still admits the self target where the
  prune's premise fails (life gain from the victim with our life live; a death payoff), so the prune arm is never more
  restrictive than discardld wrote. `ReboundDefaultRank` kept. Test DLD Vapors enumeration reads the lever.

### 2.9 ONE real-hand scope (discardld's Hymn scope vs hiddenhand H5)
discardld's `ResolveTriggeredRandomDiscard` opens a `CoreRealHandScope`; `ResolveTargetedDiscard` (hiddenhand H5)
already holds one around the random half. The shared body gained `open_scope` (default true: Hypnotic Specter's trigger
and Tourach's kicked ETB still open their own); the targeted resolver passes false. No nesting. With
`MTG_DUEL_HIDDEN_HAND=0` the targeted random half opens no scope (the pre-route resolver exactly).

### 2.10 Routing rows (delver, indestructible, discardld, gorgons)
Every conflict was an append beside another branch's row: both kept (provider classes, globals, the provider list,
CMake sources, DuelProviders includes / typeid table, test_ctl_routing mainboards and signature rows). Order in
ControlDeckProvider: Delver before Counterspells, Indestructible before Red LD, Discard LD after Red LD, Gorgons in its
own term; test_ctl_routing holds a row per deck.

### 2.11 Gorgons vs Tezzeret / Helldozer: Permanent bit-field run, PermAbilityMode, ActKey
* Both made `storage_hold_this_turn` a 1-bit field to fit their new bit (`tez_animated_44`, `monstrous`); with Xathrid's
  `petrified` + `petrification_counters : 2` the run is 38 bits in the 5 bytes (sizeof(Permanent) 344, the
  Dominance.h static_assert decides at build).
* PermAbilityMode appended in order TapDestroyLand (Helldozer), Monstrosity, TapPetrify; the name table matches.
  ActKeys 186 (Helldozer) and 190 (Monstrosity) distinct.
* Every fold / equality / payment-parity / sim-key line kept both fields.

### 2.12 Gorgons vs 8rack / Austere Command: tap_discard rows, destroy-all predicates, cards.json
* tap_discard_abilities rows: both `no_tap` (Pack Rat) and `discard` / `src_colors` (Visara) kept. Gorgons' closed
  effect whitelist (a load-time throw on an unknown effect) was missing 8rack's `token_copy_self`: added, otherwise
  Pack Rat would fail the whole database load.
* Austere Command `modal_destroy_all` and Gaze of Granite `destroy_each_nonland_mv_le_x` unioned in every predicate
  (DuelProviders, OpponentResponses, RevelationPackages, main.cpp viewer tag, TurnSolver pre-float axis: both the gaze
  doomed-source test and the modal `mdall` branch kept); EE duel destroy targets keep both blocks.
* Combat.cpp keeps both connector hooks (Hypnotic Specter's random discard, Vraska's Assassin lose-the-game).
* Loyalty: Vess / Tezzeret / Jaya / Vraska descriptions, Tezzeret -2 and Vraska -3 mandatory-target checks all kept.
* cards.json appends (8rack's block vs Keepsake Gorgon / Hythonia): both, JSON validated (1208 cards, no duplicate name).

### 2.13 Gorgons Reaper vs CARDS4/Tezzeret: a THIRD claimant of Player's last pad byte
`pending_death_scry` also wanted the byte after `nc_landmiss` (already shared by Jaya + Tezzeret, 2.4). Freed two bytes
by narrowing `Player::named_recast_casts` from `int` to `std::int16_t` (Approach of the Second Sun's per-game cast
count, one card name: never near 32767; every reader reads it by value). sizeof(Player) 256 unchanged.
FcDiagMembers.inc: Gorgons' list plus HEAD's `deck_has_attack_statics`.
* Duel wire version: only Gorgons bumps it (7 Petrify, 8 Sisters' Steal sub-kind 6, 9 DeathScry): monotonic 9;
  test_w3_cc / test_w3_zn already read `>= 6`. MsgKind order: ... ShuffleDraw, Petrify, DeathScry.
* Reaper of the Wilds death watcher: NOT deck-gated (noted, not changed). A sound gate needs a flag on BOTH duel sides
  (the non-Reaper side counts the opponent's projected Reaper's triggers, `duel_reaper_scries`), but the
  `deck_has_*` pattern (deck_has_tap_ping) is stamped from the side's OWN deck in GoldFishRunner, so a small gate would
  drop the projection count. Cost today: one LookupCached per permanent per creature death. Follow-up: a union flag
  stamped from both decks by the duel setup.

### 2.14 USER ruling 2026-12-28: the self-target prunes default ON (supersedes 2.3 and parent decision (a))
USER, verbatim: "I don't think we need to target outselves in any of those decks, so we probably should prune them."
It covers Liliana of the Veil -2/-6 (`MTG_EDICT_SELF_PRUNE`), Liliana Vess +1 (`MTG_VESS_SELF_PRUNE`) and Consuming
Vapors' self target (the same `OffersEdictSelfTarget` hook, so also `MTG_EDICT_SELF_PRUNE`, rebound menu included). Both
flags now default ON (`EnvOn(..., true)`); `=0` re-opens the self target (and `MTG_UNPRUNED` / human play still do). The
premise exceptions stay (discardld's edict check: Vapors' life gain while our own life is a loss axis, or a death payoff
of ours; Vess: a madness card in hand). NOT covered, left OFFERED: 8 Rack's self-target DISCARD (8R-4,
`EightRackProvider::OffersDiscardSelfTarget` = true). Tests updated: `test_8rack_cards.cpp` (the default case now
expects the self target only under `=0`), `test_ctl_discardld_c.cpp` / `test_ctl_discardld_d.cpp` (env-read default
flipped to true); cards.json Liliana of the Veil bracket and the TurnSolver / DecisionProvider comments updated.

### 2.15 wip/duel-basics-order (0fabdfc48 -> b870662de, clean cherry-pick)
The duel basics-vs-Price-of-Progress rule (`MTG_DUEL_BASICS_VS_PUNISHER`) becomes ORDER-ONLY: the land-drop prune is
deleted, and the fetch target is ordered, not restricted. `KeepBestBasic` was renamed `BestBasicFirst`; `FrontBasicLeads` /
`BasicDominatesLandDrop` were deleted. No caller of the old names remains in the merged tree (grep of src/ and test/).
Design note: `logs/duel/duel-basics-order.md`.

### 2.16 Reaper of the Wilds: a duel cross-side card (bb1f8c7b5; fixes the last two int11e failures)
The death watcher (`ResolveDeathScryWatchers`) and the co-dying look-back (`DeathScryLkiScope::Note`) both look the
definition up BY NAME, and a def-less duel projection is renamed `"<name> (opp)"` (the 2nd integrator's debug harness:
`def_absent=1 def=0 name="Reaper of the Wilds (opp)"`), so the projected Reaper never counted a death in the other
state and `MsgKind::DeathScry` never crossed (test_gorgons_reaper :424-439 and :465). Fix: `any_other_creature_dies_scry`
joins `DuelCrossSideFromJson`'s kWatch, `activate_self_deathtouch_cost` / `activate_self_hexproof_cost` join kInert, so
the projection keeps its real name and definition (the WP6 route). The activations cannot run on a projection: every
offer site (OffTurnResponses' AfterBlockers / AfterCast rows, `ReaperActiveWindows` / `ReaperActiveOptions`,
`ReaperHexproofAnswerOptions`) reads controller 0's own permanents, and a projection is controller 1 in the other state.
`DecisionProviders.cpp`'s duplicate-legend stand-down (`DuplicateEntryOrDeathHasUpside`) reads only the controller's own
permanents, so a def-bearing opposing projection does not move it. test_duel_wp6's positive list gained Reaper.

### 2.17 Verdict: the Gorgons Project drop vs Parallax Wave's linked exile (test_duel.cpp ~1376 / ~1458)
VERDICT: accept the test-side change; the engine rule stays as b23579387 wrote it. The drop runs only inside
`duel::Project` (the once-per-turn projection at a side's turn start, DuelRunner ~7045, and the WP9 end-step sync ~6705;
the other callers are forecast / scratch states), and only for a projection card parked in OUR exile linked to one of OUR
sources whose same number the other side's CURRENT view shows on its battlefield. Every real view is taken after the other
side applied the exile: an active side's own Wave exile crosses in the end-of-turn batch that the other side applies before
any later Snapshot of it (the end-step sync runs after that Apply + bounce), and a responder's Wave park (ApplyResponses)
is matched by the active side's FadeExilePermanent in its own state at the response. So the view shows the card on the
battlefield only when the exile really did nothing (CR 608.2b: Reaper hexproof, a pro-white target) or the card has since
left exile in its owner's state (a new object, CR 400.7: the link is dead). It cannot lose a card a real Wave exiled (the
real card is visibly on its owner's battlefield) and it removes, never creates, a second copy. Test 9's old input (a
snapshot taken before the attacker's side applied the exile) does not occur in the real runner. All the other EE Wave
attack / park tests are unchanged and green in int11g.

### 2.18 Phase 3 picks: wip/duel-slowfix and wip/duel-fetchfix (inference-only branches, first built here)
Both cherry-picked cleanly (no conflict). slowfix: MTG_NCK_BOUND (a sound bound on the K vote's cross-evaluation, ON),
P1 MTG_DUEL_CTR_REPLAY_CHARGE (counter replays charge their true game units at a finite budget, inert at b0, ON), P2
MTG_DUEL_CTR_RESUME (counter replays resume from the forecast's turn-start snapshot, OFF) + MTG_DUEL_CTR_RESUME_VERIFY
(diagnostic). Design + data: `logs/duel/slow-cases.md`. fetchfix: WP21's fetch rule (c)/(b), when the kept most-colours
target cannot enter untapped, also offers every non-dominated untapped-capable target (a strict superset of the old
menu; no lever). Write-up `logs/duel/fetch-target-fix.md`.
P2 identity check (`MTG_DUEL_CTR_RESUME=1 MTG_DUEL_CTR_RESUME_VERIFY=1`, Cyclone-vs-EE repro, round 1):
**10 `[ctr-resume] verify` lines, 10 `same=1`, 0 `same=0`** (8 at resume_at=1, 2 at resume_at=2; every one equal in turns
fingerprint AND units, e.g. 70819/70819). int11g binary, `build/scratch/int11/run1_p2.sh` (run1.sh pointed at the int11
binary + tree), job CEN__EE__Cyclone__00 gi7020, MTG_DUEL_STOP_AFTER_ROUND=1, box_lane 2 slots, 528 s wall; output
`build/scratch/int11/p2v/batch.err`. Replays resumed at turn 0 are not verified (from-start by construction). P2's
default stays OFF (not flipped here); the slow-cases plan's next step is the flag's A/B with P1.

## 3. Lever table (every lever the integrated branches add or move; defaults unchanged except 2.3 and the parent decisions (a) / (b))

| lever | source | default | meaning of =0 / the other arm |
|---|---|---|---|
| MTG_DUEL_FETCH_HOLD_ALL | fetchhold | ON | Tarn/Delta/Misty keep the goldfish immediate-fetch shim on a duel side |
| MTG_DUEL_EOT_HOLD_TIES | fetchhold | ON | EOT crack wins exact ties (old order) |
| MTG_DUEL_NODROP_TIMING_FOLD | fetchhold | ON | no DuelLandTimingFold on the no-drop path |
| MTG_NCK_KEY_AXES | rootkey | ON | old RootKey + old WP table (byte-identical) |
| MTG_DUEL_HIDDEN_HAND | hiddenhand | ON | pre-route duel: no opponent hand for P20 lists, pick-keyed root key, no whiff |
| MTG_DUEL_HAND_CF | hiddenhand | ON | no hand counterfactual of the forecast |
| MTG_DUEL_DISCARD_RESOLVE | hiddenhand | ON | real resolution takes the pin / provider front (no searched re-pick) |
| MTG_EDICT_SELF_PRUNE | 8rack + discardld; default set by USER ruling 2026-12-28 (sec. 2.14) | **ON** (self target PRUNED; was OFF under decision (a)) | ON: Liliana of the Veil -2/-6 and Consuming Vapors (incl. its rebound menu) self targets pruned except where discardld's premise check admits them (own life a loss axis + Vapors' life gain, or a death payoff of ours). =0 re-offers them |
| MTG_VESS_SELF_PRUNE | int11; default set by USER ruling 2026-12-28 (sec. 2.14) | **ON** (self target PRUNED; was OFF under decision (a)) | ON: Liliana Vess +1 at ourselves only when the provider admits it (OffersDiscardSelfTarget: a madness card in hand). =0 re-offers it unconditionally |
| MTG_NCK_BOUND | duel-slowfix | ON | =0: every candidate scored on every sample (the old cross-evaluation; sound bound, identity of the vote) |
| MTG_DUEL_CTR_REPLAY_CHARGE | duel-slowfix (P1) | ON | =0: a counter replay costs the old 2-unit reaction price (re-price only, inert at b0) |
| MTG_DUEL_CTR_RESUME | duel-slowfix (P2) | **OFF** | =1: resume each counter replay from the forecast's turn-start snapshot (identity claimed; see 2.18 for the verify counts) |
| MTG_DUEL_CTR_RESUME_VERIFY | duel-slowfix (P2) | OFF | diagnostic: also play each resumed replay from the start, use that one, print `[ctr-resume] verify ... same=0/1` |
| MTG_DUEL_NC_KEEPCOND | duel NC (base), int11 decision (b) | **ON** (was OFF) | =0: uniform hidden-hand samples, a defect-check arm only. USER 2026-12-28, verbatim: "Mulligans must be taken into account when modelling the opponent's hand; revealed cards must be tracked." |

Phase 2 added no other `MTG_*` lever (grep of every added `EnvOn/EnvInt` in 0eba93017..HEAD). 8 Rack's discard
self target was already offered. Parent decisions recorded verbatim:
* (a) "Self-target prunes default to OFFERED until the USER agrees: Liliana of the Veil -2/-6; Liliana Vess +1 at
  ourselves (DLD-2); Consuming Vapors at our own creature (DLD-5); 8 Rack's discard self-target (already offered). When
  the two branches' hook defaults disagree, take the permissive one. Keep each prune switchable."
* (b) "MTG_DUEL_NC_KEEPCOND defaults ON (was OFF)." 4x-nckeep becomes a defect check only.

## 4. Builds and unit results

| build | tree | result | notes |
|---|---|---|---|
| int11a (burst4, full) | 973e1e29f | build=0 (75 min, 658 steps, NO compile error in any of the four branches) | the burst's own test run was useless: cards.json failed to load ("Unknown keyword: Dredge"), so 471 cases threw; killed it (my run) and re-ran the suite through box_lane on the same binary with the fixed cards.json (`build/scratch/int11/t1.out`) |
| int11b (burst4, incremental) | 825f0fb8f minus the TurnSolver edit | build=0 (3 min: test TU + link) | diagnostic INFO in the 8 Rack tests; `-tc="8RACK*"`: 21/22 pass, Pack Rat K = 2 plan absent (root-caused, fixed in 825f0fb8f) |
| int11c (burst4) | 3de00cadc | build=0 test=0, 5991/5991 | phase 1 green (never copied to `build/scratch/land1228/bin/`; that directory did not exist before int11g) |
| int11d (burst4) | bc4a6ba88 | build=1 | the Delver bit-field CHECK bind (the only compile error), fixed in 1a89b4635 |
| int11e (burst4) | 8ec5b278d | build=0; own test run void (cards.json "Unknown keyword: Delve", fixed in fba917540) | rerun on the same binary (box_lane): 6169 cases, 6158 pass, 11 fail (20 assertions); `build/scratch/int11/t_int11e.out`; the 11 are sec. 5 |
| int11f (burst4) | 10851367a | build=1 (256/659) | test_w3_hold.cpp:530: its scripted H5 replay lambda returned `vector<ForecastTurn>`; duel-slowfix P1 changed `ForecastCounterAlts::make` to return `Made` (turns + units). Fixed in 8717f760e; the 21 other unbuilt TUs depending on the changed duel headers syntax-checked clean first |
| int11g (burst4) | 8717f760e | **build=0 test=0: 6173/6173 cases, 3971629 assertions** | binary `build/scratch/land1228/bin/mtg` (src_tree 17498fdd9; no older binary was there) |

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
6. **DeclareAttackers chain** (3de00cadc, src/ai/AIEngine.cpp): 8rack's Ensnaring Bridge erase block sat between
   `if (CantAttackThisTurn(...)) { attackers.clear(); }` and its `else if` (the human duel declaration), capturing the
   chain (test_duel_sweep2_fix 275 / 296-297). Moved before the lock test.

### wip/ctl-cards4 (6d0122c28)
1. Player pad-byte collision with Tezzeret (2.4): `emblem_copy_red_is` is now a 4-bit field (saturates at 15); its
   test CHECK wrapped in `int()`.

### wip/ctl-indestructible (235cd1535)
1. Same collision (2.4): `emblem_artifact_tap_draw` 4-bit; test CHECK in `int()`.
2. Spell Pierce entry merged with delver's (2.5).

### wip/ctl-delver (ea590c2aa)
None needed at merge time (build results in sec. 4).

### wip/ctl-discardld (51c22194d)
1. Owner-choice body unified onto 8rack's (2.7); DLD-c owner-choice test ported.
2. Edict body / self-target hook unified (2.8); DLD Vapors enumeration test reads MTG_EDICT_SELF_PRUNE.
3. Liliana Vess +1 self target offered by default (MTG_VESS_SELF_PRUNE, decision (a)); DLD-c target-axis test updated.
4. One real-hand scope (2.9).

### wip/ctl-gorgons (5e85563ad)
1. tap_discard effect whitelist + `token_copy_self` (2.12) -- would otherwise break the card database load.
2. Third pad-byte claimant (2.13): `named_recast_casts` narrowed to int16 to make room.
3. Permanent bit-field run with Tezzeret (2.11).
4. Reaper watcher left ungated, reason in 2.13.
5. (int11e failures, test edits in b4130dcbe) Gorgons keys monstrous / petrified / deterrent bit: the tests compared
   `DomSnap::exact`, but per-permanent fields fold into the MATCH key; now `CHECK_FALSE(Covers(a,b))` both ways.
6. Hythonia: the test board's Keepsake Gorgon adds its own Monstrosity rows; the reads filter `sac_source_id == 5`.
7. Sisters {G}: the "broke" state also taps our Llanowar Elves (it still made {G}).
8. Reaper duel crossing (:424-439, :465): ENGINE fix bb1f8c7b5 (2.16), Reaper is a duel cross-side card.
9. Parallax Wave linked-exile tests (test_duel.cpp ~1376 / ~1458) updated to b23579387's Project drop; verdict 2.17.

### wip/ctl-discardld / delver / indestructible / cards4 (int11e failures)
* discardld: `kicker: inert for every card without a kicker` census 8 -> 9 (Tourach, Dread Cantor). DLD-c deck traits:
  `ZoneReadsOf(Liliana Vess)` now graveyard | hand (hiddenhand's hidden-hand read covers its +1); the test checks the
  graveyard bit and hand == `DuelHiddenHandOn()`. (test edits)
* delver: the bit-field CHECK binds (1a89b4635). indestructible / cards4: none.

### wip/duel-slowfix, wip/duel-fetchfix
None needed at merge time (int11f result in sec. 4).

## 6. Deferred validation (one pooled batch for the parent)

Every item below was written by a feature agent that could not run CPU work (USER 2026-12-28). All of it should run on
the int11 binary (`build/scratch/land1228/bin/mtg`, the ctl-int11 tree for `env -C` / `--cards-json`), ideally pooled
into ONE batch (small games through the lane; the A/Bs through bigq). Sources: each branch's ledger.

### 6.1 Goldfish identity (expected byte-identical except the named movers)
* **fetchhold** (`logs/duel/duel-fetchhold.md`): Cyclone + Stompy goldfish, 12 games each, d3 b10, manifest
  `build/scratch/landchoice/gf/manifest.json`; reference digests gf_stompy 3cc665ab88867a2b / 59324 units, gf_cyclone
  1699d8e942a6440d / 753515 units (the fetchhold fh2 binary; int11 should match unless another branch moves them).
* **hiddenhand** (`logs/duel/duel-hiddenhand.md` 3.2): Swamps / RCS / Esper Curse Control / Crucible / Stompy d3 b10,
  manifest `build/scratch/hiddenhand/gf/manifest.json` + `run_gf.sh`, base `build/scratch/hiddenhand/mtg.base` (= int10);
  base digests already in: Crucible 18774ec540b7aee0, Esper e08eeb2f3fb9ca4b. Note: RCS goldfish at d3 b10 ran one game
  > 2 h on the BASE binary (pre-existing, unrelated).
* **rootkey**: goldfish unaffected by construction (RootKey only runs on duel K > 1 paths); not spot-checked.
* **8rack** (`logs/control-decks/8rack-handoff.md`): Hinata + one Mutavault/dredge-free deck byte-identical;
  **expected GT mover: Treasure Hunt** (Throes of Chaos retrace: the discarded land is now a searched axis, `#RL` key).
* **int11 Liliana correction**: no shipped deck but 8 Rack holds Liliana -> goldfish identity unaffected.

### 6.2 Duel replays / sanity games (inference verdict per changed decision, USER X-3b)
* **rootkey** (`logs/duel/duel-rootkey.md`, end): `build/scratch/rootkey/run_arm.sh <arm> <bin> <tree> [env] -- <jobs>`,
  `--threads 2`, jobs `CEN__MBurn__Cyclone__01 CEN__MBurn__Cyclone__00 CEN__Cyclone__MBurn__00 CEN__Cyclone__MBurn__01
  CEN__Cyclone__Merfolk__01 CEN__MBurn__EE__00`; arms `wp1_ax0` (`MTG_NCK_TRACE=1 MTG_DUEL_WINPROB_TRACE=1
  MTG_DUEL_WINPROB=1 MTG_NCK_KEY_AXES=0`), `wp1_ax1` (same, axes on: expect census r2 `played dig=0`, no Wraith cycles,
  Cyclone stays at 13), `wp0_ax0` / `wp0_ax1` (WP off; `[nc-k] cand ... dig=` shows where the K vote splits). These
  six are also the fetchhold re-run games (fetchhold's 16-game landchoice replay set is in its ledger).
* **hiddenhand**: the 5 sanity duels `build/scratch/hiddenhand/run_arm.sh hh_new <bin>` (Swamps vs Stompy / EE /
  Cyclone, Crucible vs Merfolk / Midrange Burn; `MTG_DUEL_NC_KEEPCOND=1`, `MTG_BLIND_TRACE=1` for `[blind-outcome] ...
  duel_discard_pick`), read decision by decision (discard cast, pick, re-solve at resolution, revealed cards tracked);
  report H3/H5 cost. Base arm partly done: `build/scratch/hiddenhand/hh_base/` (4 of 5). Swamps / Crucible have no
  profile (manifest omits it; untested that the runner accepts that).
* **8rack**: 8 Rack vs Enchanted Evening / Stompy / Merfolk / Cyclone / Midrange Burn, a few games each, logs read (Rack
  damage at the opponent's upkeep, Bridge holding attackers, Liliana +1/-2 lines incl. the now-offered self targets,
  Pack Rat end-step copies, owner-choice discard now LIVE in duel via hiddenhand + the int11 owner record).

### 6.3 Held-out A/Bs (bigq)
* **fetchhold**: `2047-fetchhold_off.job` / `2048-fetchhold_on.job` -- ALREADY QUEUED (renamed from .pending) on the
  fetchhold-only fh2 binary. The ledger's open question 1: a second pair on a WP-integrated binary is the better
  measurement; int11 is such a tree (WP is in the base, default off).
* **rootkey**: `2049a-rootkey_off.job.pending` / `2049b-rootkey_on.job.pending` (WP on both arms; off arm
  `MTG_NCK_KEY_AXES=0`); swap in the int11 binary as noted in the job headers.
* **hiddenhand**: `2050-hiddenhand_{off,on}.job.pending` (off arm `MTG_DUEL_HIDDEN_HAND=0`, both `MTG_DUEL_NC_KEEPCOND=1`);
  copy the int11 binary to `build/scratch/bigq/hiddenhand_{off,on}/mtg.kab` and repoint `env -C` / `--cards-json`.
* **int11 Liliana correction**: if the USER wants data for 8R-L1, an 8 Rack duel pair `MTG_EDICT_SELF_PRUNE=0/1`.

### 6.4 Phase 2 (cards4, delver, indestructible, discardld, gorgons; parent decisions (a) / (b))
* **Full unit suite** (`mtg-test`), in particular: the CARDS4 cases (test_ctl_cards4), Delver (its ledger's cases),
  Indestructible's 26 (test_tezzeret_betrayer_of_flesh and siblings), test_ctl_discardld_{a,b,c,d}, the seven Gorgons
  files (74 cases: test_gorgons_*), test_ctl_routing, test_duel_provider, test_duel_wp22, test_ctl_w1_3 (its Rend Flesh
  assertion changed), test_duel_nckeep (KEEPCOND now ON by default; the test sets t_keepcond itself).
* **Gorgons audits**: `python3 scripts/audit_card_costs.py`; `python3 scripts/audit_card_fields.py --update` (commit the
  snapshot); `python3 scripts/audit_viewer_decisions.py "decks/Gorgons" --no-sweep`.
* **Goldfish identity vs `build/wt/ctl-int10/Release/mtg`**: Swamps; Red Land Destruction or Crucible; a Portal to
  Phyrexia deck (the edict body is now shared); a Rift Bolt deck; Accomplished Alchemist; Prevent Damage; Madness;
  Artifact Destruction; Stompy Surprise. Decks not in the suite as single games.
  **Expected goldfish GT movers**: Treasure Hunt (Throes retrace, 8rack) and the Lord of Lineage back-face reset.
  Anything else that moves needs a cause. (Liliana Vess / Vapors / Liliana of the Veil self targets: no shipped
  goldfish deck holds them.)
* **Duel sanity**, a few games each vs EE / Stompy / Merfolk / Cyclone / Midrange Burn: 8 Rack, Delver Counterspell,
  Indestructible Control, Discard Land Destruction, Gorgons (Delver's own brief: `build/scratch/delver/REVIEW-BRIEF.md`,
  10 duel games).
* **Expected duel-only movers**: protection in combat (Auriok Champion, Goblin Piledriver, Progenitus); O-Ring / Wave
  untargetable on pro-white (FadeExileTargetLegal, c25127a2c: Tourach, Progenitus); Wave / burn target re-checks
  (Reaper hexproof answer, CR 608.2b); Strip Mine / Wasteland off-turn; the alt-win scoring change (Vraska's Assassins,
  `won_by_effect`); discard counted as hand disruption (EE's land-drop exception); MTG_DUEL_NC_KEEPCOND ON moves every
  NC duel's opponent-hand samples (decision (b)): expect broad duel movement, the 4x-nckeep pair is now a defect check.
* **Self-target levers** (only if the USER wants data for DLD-2 / DLD-5 / 8R-L1): duel pairs
  `MTG_VESS_SELF_PRUNE=0/1` (Discard LD) and `MTG_EDICT_SELF_PRUNE=0/1` (8 Rack, Discard LD).
