# Analysis ledger — Flicker

Per-deck ledger for the `analyze-deck` run on `decks/Flicker/Flicker.cod` (Bant ETB/blink value:
Soulherder, Panharmonicon, Teleportation Circle, Thassa, Venser, Reflector Mage, Acidic Slime,
Aether Channeler, Thragtusk, Walls). Started 2026-12-18.

## Working state

- Worktree `.claude/worktrees/flicker`, branch `flicker-analysis` (LOCAL), based on `28951079b`.
- The decklist was dropped by the USER untracked into the primary checkout (`decks/Flicker/`); a copy
  lives in the worktree. Not yet committed anywhere.
- CPU cap (USER 2026-12-18): **8 threads** for normal work, **12** for landing.

## Stage 1 — coverage (2026-12-18)

Missing (8): Venser, the Sojourner; Aether Channeler; Reflector Mage; Panharmonicon; Teleportation
Circle; Thassa, Deep-Dwelling; Soulherder; Hinterland Harbor. Every other main-deck card is `full`.

Sideboard: no wish, `reachable: false` — not scanned (correct).

Fetch-hold review (required): Windswept Heath, Misty Rainforest — both `hold_modelled: true`.
Open: does a battlefield hold help this deck (landfall: none in list; shuffle: Wall draws)?

Goldfish notes that shape this deck:
- CORRECTED 2026-12-18: the opponent is dealt a real list from the 50-deck pool and plays a land
  each turn (`play_opponent_lands`, USER 2026-11-17), so Acidic Slime's mandatory ETB has opponent
  land targets. The Acidic Slime oracle bracket in cards.json ("the goldfish opponent controls no
  artifact, enchantment or land") predates that model and is STALE — refresh it in Stage 2.
  Venser +2 / Panharmonicon / end-step blinks on Slime strip opponent lands (free-turn lock is
  MTG_FREE_TURNS-gated).
- Opponent creatures spawn in 8/10 game slots (never block/attack): Reflector Mage's bounce is a
  legal but goldfish-inert target.

## Stage 2 — per-card implementation

| card | tier | status | viewer bucket | notes |
|---|---|---|---|---|
| Hinterland Harbor | 1 | implemented (int#1) | none | checkland Forest/Island (checkland_subtypes) |
| Reflector Mage | 2 | implemented (int#1) | A (target, once per instance) | etb_bounce_opp_creature -> ResolveEtbBounceOppCreature; provisional: identity-fold pick, cast-lock rider |
| Panharmonicon | 3 | implemented (int#1) | none (doubled choices A, per instance) | enter_trigger_doubler_types -> EnterTriggerCount; instance loop in FireOwnEtbTriggers + FireCreatureEnterWatchers; Slime/Reflector pick-all-first |
| Teleportation Circle | 3 | implemented (int#2) | A (`flicker`, optional:true) | shared end-step blink resolver PerformEndStepBlinks + searched pin Plan::endstep_blink_choice |
| Soulherder | 3 | implemented (int#2) | A (`flicker`) | + exile watcher NoteCreatureExiledFromBattlefield at every battlefield->exile route |
| Thassa, Deep-Dwelling | 3 | implemented (int#2) | A (`flicker`) | devotion gate (Heliod path); provisional: {3}{U} tap ability inert |
| Venser, the Sojourner | 3 | implemented (int#3) | A (target; land_entry on a returning shock) | +2 searched per target class, delayed end-step return through the shared blink return half; -1 no-op (human only); -8 emblem = searched per-instance cast-trigger target |
| Aether Channeler | 3 | drafted | A (attack_mode etb + target) | per-instance searched modal ETB incl. non-cast entries |
| Acidic Slime (existing) | - | revisited (int#1) | A (target, once per instance) | multi-instance pick (EtbDestroyTargetPicks), own-indestructible tier, oracle bracket refreshed (opponent lands exist) |

Drafts: `logs/flicker/draft-*.md` (gitignored scratch).
Pre-existing bug found: `ApplyBlink` returns a blinked TOKEN as a non-token (must cease to exist) —
play change for blink decks that blink tokens.

## Provisional deferrals (need USER sign-off)

Integrator #1 (Hinterland Harbor, Reflector Mage, Panharmonicon, Acidic Slime multi-instance), 2026-12-18:

1. **Reflector Mage target pick = identity fold** (`DecisionProvider::EtbBounceOppCreatureOrder`, largest power
   first, distinct creatures per instance first). Every opponent creature is outcome-identical for us (spawns
   never attack/block; nothing in the deck reads opponent creatures). Human play picks from the full set.
2. **Reflector Mage cast-lock rider not modelled** (`[PARTIAL]`): the goldfish opponent never casts a spell.
3. **Acidic Slime own-victim ranking is not searched** (pre-existing; now NARROWER): it only decides anything when
   no opponent permanent and no own indestructible permanent (Thassa) is legal. The tiers above it (opponent
   permanent > own indestructible no-op > own victim; distinct opponent targets per instance; at most ONE own
   permanent lost across instances) are dominance folds, sound for a deck with no own-permanent death payoff.
4. **Panharmonicon not yet doubling** (none reachable in the Flicker 60; `GoldFishRunner` prints a
   `[panharmonicon] WARNING` when a deck pairs one with a doubler): the inline watchers in `FireEtbWatchers`
   (Dragon Tempest, Scourge, Lathliss, Puresteel, soulbond, Risen Reef look-top, gy-enter team counters,
   Breaching Dragonstorm self-bounce), own-ETBs resolved outside the wrapper (etb_dig, Tourach kicked discard,
   kicked land-to-Island), and imprint triggers (Lens/Scepter/Anvil: instance 0 only).
5. **Panharmonicon: an entrant that leaves between its own instances drops the later ones** (real triggers
   resolve without their source). Unreachable in the Flicker 60.
6. **Panharmonicon: a cast-pinned ETB choice (a modal mode / tutor name pin) is read by every instance alike.**
   No such pin in my slice; Aether Channeler (integrator #4) must read `g_etb_instance` for a per-instance pin.

### Integrator #1 validation (2026-12-18)

- Build: `MTG_BUILD_JOBS=8 ./build.sh` rc=0. `audit_card_costs.py` rc=0 (844/844 match).
- `test/scenarios.sh`: 798/798 pass. Seven Flicker fixtures (`test/scenarios/flicker_panharmonicon_*`). Three
  first-draft fixtures were wrong; the engine was right in each case:
  - `slime_one_opp_land` / `slime_two_opp_lands`: the Slime did destroy the Plains (the log shows the opponent's
    battlefield empty after main 1). The opponent's end-of-turn land drop from its dealt list then put a new
    Plains down before the count was taken. Fixed by staging `opponent_library_size`.
  - `wall_draws_two`: the draws were worthless (an uncastable filler), so the search correctly saw casting
    Wall of Blossoms as a no-op and did not cast it. The fixture was redesigned so the draws matter: a library of
    Bolts with the opponent at 9 makes the turn-3 kill need both doubled draws. A `_control` without
    Panharmonicon reaches 6 damage and does not win.
- Flicker 40 games (seed 9001, d3 b20, 8 threads): avg 8.10. The logs show the doubled triggers working.
  Wall of Blossoms draws 2 (3 with two Panharmonicons). Thragtusk gains 10. One Slime under one Panharmonicon
  destroyed 2 opponent lands; under two it destroyed both opponent lands, and the third instance did nothing
  with no own loss. Reflector Mage under two Panharmonicons returned both opponent creature tokens.
  `MTG_FD_ORACLE=1` reported 0 `[fd-diverge]`.
- Byte-identity, base (`mtg.base`, the pre-slice src) vs new, 100 games each (seed 5101, d3 b20, 8 threads,
  deck profile, `--ignore-play-profile` where the profile pins a depth): Prevent Damage, Sea Creatures and
  Angels match on every per-game win turn (`MTG_DUMP_WINS`) and on the full game-log JSON. Prevent Damage never
  wished for Slime or Shriekmaw in those games, so the single-instance `ResolveEtbDestroyMandatory` path was
  also checked with PD-deck scenarios (Shriekmaw vs two opponent creatures; Slime vs own-only and vs opponent
  lands; Slime with an own indestructible permanent). All matched base byte for byte. PD's provider overrides
  the pick, so the new own-indestructible tier only moves decks on the BASE provider. Checked on the Flicker
  deck: Slime targets Nylea and no Forest is lost.

Integrator #2 (Teleportation Circle, Soulherder, Thassa, the shared end-step blink, ApplyBlink fixes), 2026-12-18:

7. **Thassa's `{3}{U}: Tap another target creature` is not modelled** (`[PARTIAL]`): the opponent never blocks, and
   tapping one of our own creatures has no payoff in this list.
8. **End-step blink default order** (the playout's front beyond the horizon, and branch order): clean nontokens by mana
   value (descending), then decline, then tokens / permanents with counters or attachments. Order only: every class
   and decline is a searched rank in the window.
9. **End-step blink folds (sound, default ON, reported for visibility):** identical permanents fold to one class
   (SacReadinessBaseKey); a plain noncreature artifact whose every JSON key is on a reviewed static whitelist
   (`CardDefinition::blink_noop`, today only Panharmonicon's `enter_trigger_doubler_types`) folds into decline.
10. **Fixed trigger order:** the end-step blinks resolve after Pyrohemia's no-creature check and before Manabond /
    Abiding Grace, in battlefield order (all ours, CR 603.3b; per-ordinal ranks make every ordered outcome reachable).
11. **Plan-fan headroom is an upper bound** (creature / artifact casts of the plan + 1 slack for a token); a board with
    more new targets than that before the end step is covered by the crossing's BoundaryFan digit, not the plan fan.
12. **Known residuals:** `ApplyBlink` keeps m_number, so an Aura / Equipment on a blinked permanent stays attached
    (real Magic drops it; no blink deck attaches to a blinked object today). The Extraplanar Lens imprint of an animated
    land creature does not call the exile watcher (no deck pairs them). The game-log JSON records no END-step action
    (the blinks show in the viewer's play events and in the next phase's board).
13. **Human prompt timing:** the viewer asks each end-step trigger's target as that trigger RESOLVES (in battlefield
    order), so a person choosing the second target has seen the first blink's result (e.g. a Wall draw); in real Magic
    every target is chosen as the triggers go on the stack. The autonomous search is unaffected (its per-ordinal ranks
    are fixed before the step).

Integrator #3 (Venser, the Sojourner), 2026-12-18:

14. **Venser -1 "Creatures can't be blocked this turn" is a no-op** (`[PARTIAL]`): the goldfish opponent never blocks.
    The autonomous search never enumerates it (it only spends loyalty: dominated by not activating, the Serra -6
    precedent); a human still sees it (fixture `flicker_venser_human_land_returns_tapped`: the menu offers +2 and -1).
15. **Fixed end-step order: Venser's delayed returns resolve FIRST**, before the Circle / Soulherder / Thassa blinks
    (after their snapshot, so a returned permanent is never their target, CR 603.3d), and several returns resolve in
    exile order. CR 603.3b lets the controller order them; returns-first weakly dominates in this list (a returned
    Panharmonicon doubles a later blink's ETB). Not offered to a human either.
16. **A returning SHOCK land enters TAPPED autonomously** (no 2 life): at the end step an untapped land buys nothing
    (no instant / flash / end-step sink in the list) and untaps next turn. A human is asked (EnterLand's land-entry
    chooser).
17. **Not built: "attack, then +2 the attacker post-combat"** (a searched second main). The +2, like every loyalty
    activation, trails the FIRST main's plan. Building it = a provider `RestrictedSecondMainLive` that is true while we
    control a Venser with loyalty, not activated this turn, and an own creature that could attack; main 2 admits only
    that Venser's ActivateLoyalty actions plus the idle pass. Expected cost: a searched main 2 on every turn Venser is
    out, each main-1 leaf fanned by (1 + +2 classes) (~6-12 on a typical board), i.e. roughly another 1.5-3x on top of
    the numbers below on Venser turns. USER question.
18. **Not reachable: "+2 a permanent cast EARLIER IN THE SAME MAIN PHASE while Venser is already out"** (e.g. cast Wall
    of Omens, +2 it, draw again at the end step). The loyalty enumeration reads the plan-start board, and breakpoint
    site 9's delta rule keys new ABILITIES, not new TARGETS of an existing one (the same shape as Oko's Elk / any
    targeted loyalty ability). Casting Venser in the same plan IS covered (his entry opens site 9 and the continuation
    sees everything cast before him). A fix = a site-9 key per new own permanent while an unactivated Venser is out;
    cost: a continuation re-plan on every plan that casts a permanent with Venser on the battlefield. USER question.
19. **Venser exiling a permanent with an Athreos coin counter** does not run ResolveAthreosExile (the ApplyBlink shape;
    no list holds both).

### Integrator #2 implementation notes (2026-12-18)

- **Shared resolver** `PerformEndStepBlinks(state, snapshot)` (SpellEffects.h, after ApplyBlink): snapshot
  `SnapshotEndStepBlinks` taken beside Abiding Grace's at the top of `GameEngine::EndStep` and of the rollout twin
  `SimulateEndAndStartNextTurn`; resolution after `PerformEndStepNoCreatureSacrifice` in both. Options
  `EndStepBlinkOptions` (classes + decline, `DecisionProvider::EndStepBlinkOptions` may reorder/restrict).
- **Pin** `GameState::scripted_endstep_blink` (int64, 5 bits x 12 ordinals, -1 = front) <- `Plan::endstep_blink_choice`.
  Searched by (a) the post-dedup plan fan beside Grace/Athreos (`EnumerateEndStepBlinkCodes`, idle plan included),
  (b) a BoundaryFan odometer digit (`eb_`, widths learned via `t_endstep_blink_probe`), (c) the executor's crossing node
  (`ChooseRealCrossingReanimate`, now also returns the blink pin; AIEngine::DecideCrossingFetch). Overflow (a 13th
  ordinal or a list wider than 32) is reported to the census and to stderr once -- never a silent front.
- **Census** `MTG_ENDSTEP_BLINK_STATS=1` (blinkcensus, TurnSolver.cpp).
- **Exile watcher** `NoteCreatureExiledFromBattlefield(state, departed_copy)` (SpellEffects.h beside PutPlusCounters):
  called at every battlefield->exile route (ApplyBlink, the Athreos-hooked sites, UnearthedLeftBattlefield (unearth +
  champion), PermanentsLeftBattlefieldTogether (Worldfire), Merfolk champion, Skyclave, linked "until leaves" exile,
  Archdruid's Charm, end-of-combat token exile, the end-step exile_at_end sweeps in both worlds).
- **ApplyBlink** -> `ApplyBlinkFiltered(..., BlinkFilter)`: target filter (Creature / Permanent / ArtifactOrCreature /
  AnyCreature); a blinked TOKEN ceases to exist (CR 111.7); a LAND returns through `EnterLand` (enters-tapped rules,
  landfall); a planeswalker returns with its starting loyalty; devotion refreshed on the exile.
- **Thassa / the "Nylea fought as a creature" observation:** the scenario harness stamps deck constants from the
  fixture's DECK (`StampDeckTraits`), so a god staged on a fixture board whose deck holds no devotion card has
  `deck_has_devotion_creature` false and is never retyped -- a harness partial-state artifact, not a runner bug. In real
  games only our own deck's gods reach the battlefield (the opponent only plays lands), and the Flicker deck now stamps
  the bit through Thassa. Fixtures `thassa_devotion_off/on` pin both sides.
- **Hooks for integrator #3 (Venser):** `g_endstep_pre_blink_returns` (a function pointer run inside
  PerformEndStepBlinks after the snapshot, before the blinks -- install the delayed "return at the next end step" there
  so a returned permanent is a new object no blink can target); `NoteCreatureExiledFromBattlefield` for the +2 exile and
  any emblem exile; the pin plumbing pattern = every site that mentions `endstep_blink_choice` /
  `scripted_endstep_blink` / `EndStepBlinkPin` (mirrors `crossing_land_choice` site by site, plus the Grace-shaped plan fan).

### Integrator #2 validation (2026-12-18)

- Build `MTG_BUILD_JOBS=8 ./build.sh` rc=0 (GameState 1920 -> 1928, Plan 848 -> 856, both folded).
- `test/scenarios.sh`: 807/807 pass, 9 new `test/scenarios/flicker_endstep_*`: Circle blinks Thragtusk (LTB Beast +
  ETB 5), the SEARCHED non-front pick (Circle blinks the MV-2 Wall of Omens over the MV-5 Slime for the T6 kill),
  Soulherder's counter from its blink, a blinked token ceases to exist (and the search picks the after-decline rank),
  the Circle DECLINES on a lone lethal token, Thassa devotion off (no attack) / on (6/5 kill), Thassa blinks Wall while
  not a creature, and a creature blinked at our end step attacks next turn (CR 302.6).
- Flicker 40 games (seed 9001, d3 b20, 8 threads), `MTG_FD_ORACLE=1`: 0 `[fd-diverge]`; avg 6.55 (7.95 on the
  pre-slice binary, where the three cards were inert). Census: searched-frame 0, overflow 0, real 0.
- **Search cost:** the same 40 games, no oracle: pre-slice 69.6 s wall / 288 CPU-s (7.2 CPU-s/game) -> 207.8 s wall /
  1098 CPU-s (27.5 CPU-s/game), 3.8x; the slowest game 208 s (gi 0). Known shape: at a node with depth left an
  unfanned base plan's crossing fans the blink digit again while its plan variants cover the same codes (the Abiding
  Grace precedent has the same duplication).
- Byte-identity, pre-slice binary vs new, 100 games each (seed 5101, d3 b20, 8 threads, `--ignore-play-profile`):
  Prevent Damage, Sea Creatures, Angels, Eldrazi Displacer Flicker identical in full game-log JSON. Melira Pod: every
  win turn identical; 2 game logs differ, both from the ApplyBlink LAND fix -- Felidar Guardian blinks a fast land
  (Razorverge Thicket / Blooming Marsh) beside three other lands, which now correctly returns TAPPED (gi 75), and in
  gi 69 Felidar's searched cast variant therefore blinks a Darkbore Pathway instead. The token fix moved no game in
  this sample (no blink of a token occurred).

### Perf pass on the end-step blink axis (2026-12-18)

Profile first (40 games, seed 9001, d3 b20; `units` = the deterministic work meter, ms = per-game wall, shared box):

| binary | avg | units | sum game ms | note |
|---|---|---|---|---|
| pre-slice (int#1, blinkers inert) | 7.95 | 6.35M | 219 s | reference |
| int#2 (791a34186) | 6.55 | 37.20M | 1,076 s | 26.9 s/game |
| int#2, plan fan OFF (experiment) | 6.575 | 9.94M | 460 s | census searched-frame 0 |
| int#2, crossing fan OFF (experiment) | 6.55 | 34.46M | 1,003 s | 139,991 searched-frame greedy picks: not allowed |
| this pass | 6.575 | 9.06M | 414-561 s | load-dependent wall; CPU = c1 run |

- `perf` is flat (no hot function): the cost was BRANCHING. The plan fan (`AppendSubdecisionAxes`) emitted **26.9M
  variants for 2.09M base plans (~13 per plan)**, against 2.35M real crossings in 117K crossing fans. Its codes add
  `headroom` ranks per ordinal (bodies the plan casts + 1 slack), multiplied across ordinals, and most clamp into the
  same lists. Each variant was the same post-apply state and the same crossing as one rank tuple of its base plan's
  own crossing fan, which enumerates the real end-step widths. So the duplication was variant-vs-crossing (73% of
  the units), not the base plan re-fanning work its variants needed.
- Legitimate new branching: 9.06M vs 6.35M units pre-slice (+43%). The crossing fans average ~11.5 crossings, ~4.3
  distinct. Panharmonicon's doubled draw breakpoints are inside the 6.35M reference (int#1).

Collapses (all sound, no flags, every budget):
1. **Plan fan only under an inherited pin** (`state.scripted_endstep_blink >= 0`, the executor's breakpoint re-solve or
   a main 2 under the committed pin, where the crossing digit cannot fan). With no pin, every plan (idle plan
   included) crosses with the blink digit live and that digit searches every rank of every ordinal at the real board.
   The group-wave tranche host (`BoundaryChooseCrossingLandsByRollout`) now arms the blink digit too, so no host
   depends on the variants.
2. **The returned object keeps its battlefield slot** (`ApplyEndStepBlinkChoice`, both worlds + the code walk). With
   the slot kept, a blink that re-fires nothing, and either order of two commuting blinks, cross to the SAME state as
   decline / the other order in the order-exact keys. Measured: 66% of crossings were battlefield permutations of an
   earlier crossing in the same fan; with the slot kept they are exact duplicates and the TT answers them.
3. **Repeat-crossing fold** (`BoundaryFan::RepeatCrossing`, blink digit only): a crossing whose post-crossing state
   (`BuildDedupKey`) repeats an earlier one in the same fan skips its rollout (hosts keep a strict best; the cutoff
   only tightens). CPU-neutral on its own (one key per crossing against the TT-hit path it saves).

Exactness: census `MTG_ENDSTEP_BLINK_STATS` searched-frame 0 / overflow 0 at d3 b20 and d5 b40. At d3 `--budget-ms 0`,
10 games (gi 0-4, 6-9, 16) have every win turn identical between int#2 and this pass. Example: gi 1 at b0 took 17.7M
units / 783 s on int#2 and 245K units / 8.9 s here. gi 5 at b0 was still running on int#2 after 40 minutes (this pass:
15 s, wt 5 = its b20 result), so that probe was stopped.
Per game at d3 b20 vs int#2: gi 0 8 -> 7; gi 1 6 -> 7 and gi 16 6 -> 7. Both slower games diverge at a decision with
no win inside the d3 window (gi 16 T2: Wall of Omens vs hold; gi 1 T3: Wall of Blossoms + Birds vs Reflector Mage),
which the budgeted leaf decides. Both play 6 at d3 b0.
d5 b40 (same 40 games, 7 threads): int#2 avg 6.575, 84.3M units, 3,642 s of game wall (91 s/game); this pass avg
6.525, 14.6M units (5.8x fewer), 810 s (20.3 s/game). Per game: gi 0 8 -> 7 and gi 16 7 -> 6, none slower. Three games
spend MORE units with identical play: gi 12 +48%, gi 24 +62%, gi 38 +24%. On gi 24 the extra is at T1-T2 (FS path:
5.6K -> 29.8K, 5.9K -> 122K). It comes from the plan-fan gating alone (the slot and repeat folds leave it unchanged).
Likely cause (not proven): exploration order. In the FS line search, the int#2 variants reached a good blink line
before the base plan's crossing-fan odometer did, which tightened the cutoffs.
Validation: scenarios 807/807; `MTG_FD_ORACLE=1` 0 `[fd-diverge]` (40 games d3 b20); spot-check vs the int#2 binary (100 games each, seed 5101, d3 b20, `--ignore-play-profile`): Melira Pod, Eldrazi Displacer Flicker, Gods (Thassa + Athreos), Martyr Lifegain and Lifegain Heliod Combo (Grace) identical in full game-log JSON.
Still above the suite gate (~14.5 s/game worst searched case). Remaining hot spots: crossings themselves (63% are
repeats the TT answers but the crossing is still simulated), the option-list string keys (`SacReadinessBaseKey` in
`EndStepBlinkOptions`, ~8% of the profile with `to_string` / `strlen`), and the crossing fan's code ORDER in FS.

**The same fix for Abiding Grace (NOT applied; it would move Martyr Lifegain / Lifegain Heliod Combo GT -- for the
USER).** The Grace shape is identical. `AppendSubdecisionAxes` "SEARCHED ABIDING GRACE END-STEP MODE + TARGET" clones
every base plan once per `EnumerateReanimateCodes` code, headroom ranks included, and skips only the base's own code
(`inherited >= 0 ? packed == inherited : packed == 0`). Meanwhile `BoundaryFan::InitReanim` arms `grace_` whenever
`scripted_grace_choice < 0` and a Grace is on the post-apply board (same exclusions: human play, narrowed playout, bp
derivation, the echo edge fold), and the crossing enumerates the real resolution-time ranks. So every unpinned base
plan is searched twice, and its variants are duplicates whenever the digit is live. The fix has three parts. (1) Gate
the Grace block on `state.scripted_grace_choice >= 0` and keep it for an inherited pin. (2) Arm the Grace digit in the
group-wave tranche host `BoundaryChooseCrossingLandsByRollout`, which today fans only crossing lands, so its unpinned
tranche plans would otherwise lose the Grace search. (3) Optionally the repeat-crossing fold for that digit. The
exactness argument is the same, and the validation would be the same: the Grace census at 0 plus d3 b0 per-game
equality. It re-prices finite-budget play, so it needs the usual held-out A/B on the two Grace decks and a GT accept.
Athreos needs nothing: its coin-target fan has no crossing digit (BoundaryFan has none), so it is searched once.

### Integrator #3: Venser, the Sojourner (2026-12-18)

**Implementation.**
- `cards.json`: `{3}{W}{U}` (Scryfall), loyalty 3, `blink_own_permanent_until_end_step` (+2),
  `creatures_unblockable_this_turn` (-1), `emblem_spell_cast_exile_target` (-8).
- **+2 exile half** `ExileOwnPermanentUntilEndStep` (SpellEffects.h): LTB fires (Thragtusk's Beast), the Soulherder exile
  watcher (`NoteCreatureExiledFromBattlefield`), attachments fall off (`SweepOrphanedAuras`), devotion / type statics /
  reconfigure refreshed; a TOKEN ceases to exist; any other card waits in `GameState::exiled_until_end_step`.
- **Return half**: the int#2 hook pointer `g_endstep_pre_blink_returns` was replaced by a direct call
  `PerformEndStepVenserReturns` at the top of `PerformEndStepBlinks` (after the snapshot, before the blinks), so it is in
  lockstep in both worlds by construction. The returns go through `ReturnExiledCardToBattlefield`, the RETURN HALF split
  out of `ApplyBlinkFiltered` unchanged (byte-identical for the blinks), so Venser's returns and the blinks share ONE
  entry route: EnterLand for a land, the shared ETB cascades (FireEtbWatchers + FireOwnEtbTriggers -> Panharmonicon's
  `g_etb_instance` loop) and the legend rule for anything else. Aether Channeler (int#4) inherits it: a returned
  Channeler's mode is chosen exactly where a blinked one's is, at the crossing whose end step returns it.
- **Search**: one `ActivateLoyalty` per target CLASS (TurnSolver loyalty enumeration). Class key = LandfallTargetFoldKey
  ("identical in all state") with the tap state, the mana-tap mark and entered-this-turn cleared; within a class only the
  maximally RESTRICTED members (tapped / summoning-sick-creature bits) are representatives, and the activation (which
  trails the plan's casts) resolves to the most restricted member dominating its representative
  (`VenserBlinkTargetIndex`). Sound weak dominance: both cards return identically, and the board keeping the less
  restricted twin reaches the other by tapping it. Venser himself, lands, tokens, untapped attackers are all offered (no
  value gate). Human play: one representative action, the full own-permanent set asked at resolution (`human_target`).
- **-8 emblem**: `Player::emblem_spell_cast_exile` (bitfield beside `swamp_bbbb_emblem`, sizeof(Player) unchanged);
  each emblem fires a MANDATORY cast trigger in `FireOnCastTriggers` (every cast site, both worlds) through the shared
  Ulamog/Raggadragga chooser; its target is SEARCHED per trigger instance (a `Plan::cast_trigger_target_choice` digit;
  `VenserEmblemAxisWidth` in AppendSubdecisionAxes, merged with the Raggadragga / bounce instance digits). Fixture
  `flicker_venser_emblem_exiles_on_cast` shows the search taking rank 1 (the opponent's token) over the front (its
  Plains). The emblem marks the deck lock-capable (`DeckMayLockOpponent`).
- State: `GameState` 1928 -> 1952 (`exiled_until_end_step`), folded value-gated in dominance::Build, BuildSimKeyBase
  (covers the TT / dedup / breakpoint keys), RouteSig and Progress.
- Viewer: the exiled card shows in the exile zone with reason `venser_return` (badge ↺); DECISIONS.md row; the viewer
  audit's loyalty-effect target set.
- Fixtures (all pass): `flicker_venser_plus2_returned_attacks_next_turn` (+2 a sick Thragtusk: Beast now, gain 5 at the
  end step, both attack T6 = the kill, life 25), `..._plus2_panharmonicon_doubles_return` (the returned Thragtusk's
  gain doubled: life 30), `..._plus2_token_ceases` (the exiled Plant never returns; Soulherder's counter before combat),
  `..._emblem_exiles_on_cast` (above), `..._human_land_returns_tapped` (human menu = +2 and -1; the exiled Breeding Pool
  returns at the end step tapped with no life paid).

**Validation.** Build clean; `audit_card_costs.py` rc 0 (848/848); scenarios 812/812; `MTG_FD_ORACLE=1`
0 `[fd-diverge]` (40 games d3 b20 and d5 b40); census `MTG_ENDSTEP_BLINK_STATS` searched-frame 0 / overflow 0 at d3 b20 and
d5 b40. Spot-check vs the pre-slice binary (100 games each, seed 5101, d3 b20, `--ignore-play-profile`, full game-log JSON
+ per-game win turns): Melira Pod, Eldrazi Displacer Flicker, Black Drain (Liliana of the Dark Realms, 20 games with a
loyalty activation) and Hydras (Nissa / Garruk, 19) identical -- the ApplyBlink split moved nothing.

**Cost (40 games, seed 9001, 8 threads; units = the deterministic work meter, ms = per-game wall, shared box).**

| cell | binary | avg | units | ms/game | per-game win turns |
|---|---|---|---|---|---|
| d3 b20 | pre-slice (3c9f82902, Venser inert) | 6.575 | 9.09M | 13.1 s | |
| d3 b20 | int#3 | 6.550 | 18.22M (2.00x) | 23.4 s | gi 16: 7 -> 6, none slower |
| d5 b40 | pre-slice | 6.525 | 14.66M | 18.8 s | |
| d5 b40 | int#3 | 6.525 | 33.74M (2.30x) | 41.0-46.3 s (two runs, load) | identical in all 40 |

The cost is concentrated in a few games where Venser is DRAWN IN THE SEARCH'S ROLLOUTS on a wide board (gi 6: never in
our real hand, 0.35M -> 7.3M units at d5; gi 16 and gi 32 similar). Attribution at d3 b20 (temporary experiment flag, not
shipped): offering +2 on nonland targets only = 16.30M units, on creatures only = 16.75M, against 18.2M with every class.
So the +2 target WIDTH is ~10% of the added work; the rest is Venser being a castable 5-drop at all (his cast lines,
the site-9 continuation on his entry, the end-step returns' crossings). The restricted-twin fold above saved 0.5%. No
further SOUND fold was found: folding "tapped ETB-less lands" into one class is the lossy fold the brief excludes, and
"+2 on Venser himself is dominated by not activating" holds only while no watcher reads a planeswalker leaving or
entering (not checked engine-wide; ~1 class of ~10). The deck was already above the suite gate (~14.5 s/game at its
worst searched cell) before Venser; this slice makes the d5 b40 cell about 2.3x more expensive (units) with no win-turn gain on these 40 games.

## Approved deferrals

(none)

## Stage 4/5 verdicts

(pending)
