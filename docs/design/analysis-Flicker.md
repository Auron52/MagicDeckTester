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
| Aether Channeler | 3 | implemented (int#4) | A (attack_mode etb + target) | per-instance searched modal ETB (cast-trigger tuple digit in main phase, end-step ETB ordinal at the crossing); search offers Draw + Bird only (USER 2026-12-18), human all three |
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
17. **BUILT 2026-12-19 as a timing rule (see "Item 17" below).** Was: **Not built: "attack, then +2 the attacker post-combat"** (a searched second main). The +2, like every loyalty
    activation, trails the FIRST main's plan. Building it = a provider `RestrictedSecondMainLive` that is true while we
    control a Venser with loyalty, not activated this turn, and an own creature that could attack; main 2 admits only
    that Venser's ActivateLoyalty actions plus the idle pass. Expected cost: a searched main 2 on every turn Venser is
    out, each main-1 leaf fanned by (1 + +2 classes) (~6-12 on a typical board), i.e. roughly another 1.5-3x on top of
    the numbers below on Venser turns. USER question.
18. **FIXED 2026-12-19 (see "Fix for item 18" below).** Was: **Not reachable: "+2 a permanent cast EARLIER IN THE SAME MAIN PHASE while Venser is already out"** (e.g. cast Wall
    of Omens, +2 it, draw again at the end step). The loyalty enumeration reads the plan-start board, and breakpoint
    site 9's delta rule keys new ABILITIES, not new TARGETS of an existing one (the same shape as Oko's Elk / any
    targeted loyalty ability). Casting Venser in the same plan IS covered (his entry opens site 9 and the continuation
    sees everything cast before him). A fix = a site-9 key per new own permanent while an unactivated Venser is out;
    cost: a continuation re-plan on every plan that casts a permanent with Venser on the battlefield. USER question.
19. **Venser exiling a permanent with an Athreos coin counter** does not run ResolveAthreosExile (the ApplyBlink shape;
    no list holds both).

Integrator #4 (Aether Channeler), 2026-12-18:

20. **Opponent bounce targets are dropped from the search** (`!DecisionUnpruned(UnprunedGate::ChannelerOpp)`,
    `MTG_UNPRUNE=channeleropp` restores them). Since the USER's Draw+Bird ruling (item 24) this applies only when the
    bounce mode itself is searched (`MTG_UNPRUNE=channelerbounce`). A heuristic prune, not a proven dominance (no decline
    mode): the passive opponent's spawns never attack or block, nothing we do reads them, a bounced spawn ceases to exist,
    and Draw is never worse short of decking. Human play offers every legal target.
21. **Instances choose and resolve one after another** (the Brinelin shape), not all at stack time (CR 700.2a / 603.3d).
22. **A Channeler record whose source is neither on the battlefield nor in the graveyard at drain time is dropped**
    (Brinelin's liveness rule). The only route is another Channeler bouncing it between its own instances -- unreachable
    in search since item 24.
23. **Known gaps:** (a) "one axis at a time" in AppendSubdecisionAxes: a plan that is already a variant on another axis
    (scry, tutor, sac_pins, a wave-0 breakpoint rank, ...) and casts Channeler carries the FRONT tuple; the other tuple
    members are reached through the tuple variant itself (for the breakpoint axis: via the deferred wave walker, see the
    int#4 section), but for the non-bp axes the cross product (e.g. scry variant x Bird) is not built -- pre-existing for
    every tuple-axis card (Raggadragga, Brinelin, Venser emblem). (b) Main-phase non-hand entries (put, reanimate,
    mid-main blink) are not counted in the axis width; the Flicker 60 has none.
24. **USER-RULED (2026-12-18): the search offers only Draw and Bird** (`UnprunedGate::ChannelerBounce`,
    `MTG_UNPRUNE=channelerbounce` restores bounce; `EtbChooseOneOptions` drops the bounce mode in fold mode; the viewer
    keeps all three). A LOSSY restriction by the USER's own decision, recorded here because it can cost a turn: fixture
    `flicker_channeler_search_skips_bounce` (the `bounce_own_thragtusk` board without the unprune) is a T7 kill at life 20
    where the bounce-and-recast line is T6 / life 25. The USER's further "Bird only at a damage breakpoint" prune is NOT
    built (the USER said "as needed"; see the int#4 section for why it was not needed).
25. **FOUND DEFECT (pre-existing, not fixed): a breakpoint continuation's own cast-trigger tuple choices take the
    front option.** `ContPins` / `ContPinScope` do not carry `Plan::cast_trigger_target_choice`, so the tuple variants
    `AppendSubdecisionAxes` emits inside a continuation derivation (`cont_axes_only`; the Boars I4c path) are INERT: the
    continuation's casts read the OUTER pin's leftover digits, normally the front. That is a greedy pick inside the search
    window for Raggadragga, Brinelin / Hullbreaker, the Venser emblem and Aether Channeler whenever they are cast inside a
    breakpoint continuation. A WIP that adds the field (`logs/flicker/int4d-optionB-wip.diff`, reverted) exposed a second
    problem: the search scored a T6 line (continuation tuple Bird) while the recorded apply's `bp_choice=0` resolved to
    the base continuation (ctt -1) and the game played T7 (fixture `two_casts_bird_bird` under the WIP). Not root-caused;
    suspects: the state-keyed continuation-list memo (`BpEnumEntryFor`) ignoring the outer pin while tuple emission reads
    it (`inh_k`), or a rank remap between the scoring apply and the recording apply. Owed a fix in its own slice.
    **RESOLVED `8712e0c5e`** (root-caused: a rank remap at the BP-node / prefix resume). Its d3 validation was blocked by
    item 28 until the USER's -8 ruling (`4f5dfcc07`); validated with it -- see "Fix for item 25" and "Item 28" below.
28. **RESOLVED BY USER RULING `4f5dfcc07` (goldfish-scoped): the search is never offered Venser's -8.** See "Item 28" below.
    FOUND (fix 25 validation, cap abort at d3 b20): the Venser emblem's per-cast tuple is an eager cross product.
    `VenserEmblemAxisWidth` gives every emblem instance a digit over EVERY permanent (w = 15-26 late), and the uniform
    emitter builds all w^m tuples (m = casts x emblems) as Plan clones. Since fix 25 those clones are live inside
    breakpoint continuations, so each is a distinct BP-node child with its own recursion (before, all but the base were
    post-apply duplicates). Seed 9007 gi 6 (no Venser in the real game; the search's T7/T8 lookahead after a
    hypothetical -8): continuation fans of up to 17,575 clones (26^3 - 1) inside the first 3 GB, then a jump past 10 GB
    in ~30 s (a 4-5 instance fan: 26^4 = 457k, 26^5 = 11.8M clones). The same cross product exists at plan level since
    int#3 (a plan with 3+ casts under an emblem). Owed: a structural fix (per-cast sequential or lazy emblem search, or a
    sound emblem-target fold); not built in this slice -- see the decision list in "Fix for item 25".
26. **FOUND (check failure at d5 b40): in-window unpinned end-step decisions in the kill-only boundary probe.**
    `KillOnlyBoundaryEndsGame` -> `CrossEndsThisTurn` crosses one UNFANNED copy for every deck without a crossing land,
    so end-step blink targets and a blinked Channeler's ETB modes take the front (census searched-frame 8,557, all in
    seed 9026 gi 25; 91% this probe, 9% undiagnosed plain rollout crossings). Outcome-identical in the Flicker 60 (no
    end-step effect can end the game) but a front pick in the window. Pre-existing int#2 mechanism. Details in the int#4
    section. Owed: fan it for `deck_has_endstep_blink` decks + diagnose the 9%.
    **RESOLVED `4edc82da6`** (see "Fixes for items 26/27" below).
27. **FOUND (check failure at d5 b40): cast-trigger tuple storage overflow** with a Venser emblem (seed 9007 gi 6 T7,
    14 hits, loud; instances past the 27 bits take the front). Pre-existing since int#3 (silent until int#4's guard).
    Owed: per-digit bit widths or wider storage. **RESOLVED `4edc82da6`** (see "Fixes for items 26/27" below).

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

### Integrator #4: Aether Channeler (2026-12-18)

Commits: `99c305ea9` (implementation, WIP), `755dc816e` (partial memory fix + Venser-return stamp for a no-blinker deck +
the one-axis census), `3f1f58938` (the USER's Draw+Bird ruling = the final fix).

**Design.** ONE decision per trigger INSTANCE (1 + one per Panharmonicon); option list `-1` draw, `-2` Bird token, `>0` a
bounce target's m_number.
- `cards.json`: `{2}{U}` (Scryfall), 2/1 Human Wizard, `etb_choose_one` + `etb_choose_token_*`,
  `etb_choose_bounce_other_nonland`, `etb_choose_draw`; parsing throws if no mode is set. `deck_has_cast_target_trigger`
  is also set by `etb_choose_one` (opens the tuple block and the site-10 clause).
- Record / drain: in FireOwnEtbTriggersBody beside Brinelin; `PendingEtbBounce::choose_one`, one record per
  `g_etb_instance` on Brinelin's queue; `DrainPendingEtbBounces` -> `FireEtbChooseOneInstance`. `EtbChooseOneOptions`
  applies the identity + restricted-twin fold (VenserBlinkClassKey + controller, maximally restricted twins only; sound),
  the provisional opponent-target drop (item 20) and, since `3f1f58938`, the USER's bounce drop (item 24), then the
  provider ORDER `DecisionProvider::EtbChooseOneOrder` (draw, Bird, own nontoken by MV, own tokens, opponent's).
- Rank source: main phase = the cast-trigger TUPLE (`Plan::cast_trigger_target_choice`, one digit per instance, shared
  with Raggadragga / bounce triggers / Venser's emblem; `EtbChooseOneAxisWidth` in AppendSubdecisionAxes); end step =
  `EndStepEtbChoiceRank`, ETB instance e at ordinal `11-e` of the end-step blink pin, searched ONCE at the crossing whose
  end step blinks or returns it (USER: "Entries at the end step must be searched exactly ONCE, at the crossing where they
  happen"); the inherited-pin plan fan emits PARTIAL pins so the crossing's BoundaryFan digit fans the ETB ordinals; the
  odometer keeps the WIDEST observed width per ordinal. Overflow is loud (`g_etb_choose_overflow`, stderr warning, census).
- Human play: mode through `g_play_attack_mode_chooser` (0 Bird / 1 bounce / 2 draw; `"trigger":"etb"`), then the target
  through `g_play_loyalty_chooser` over the full legal set. DECISIONS.md row, viewer-audit MANIFEST.
- A Venser-returned Channeler is searched even in a deck without a blinker (`deck_has_endstep_blink` is also stamped for
  Venser + `etb_choose_one`; fixture `flicker_channeler_venser_return_bird_noblinker_deck`).
- Fixtures (all pass, scenarios 823/823): `cast_draw`, `cast_bird`, `bounce_own_thragtusk` and `endstep_blink_bounce`
  (both with `MTG_UNPRUNE=channelerbounce`), `panharmonicon_bird_and_draw`, `venser_return_draw`, `venser_return_bird`,
  `venser_return_bird_noblinker_deck`, `search_skips_bounce` (item 24's cost), `two_casts_bird_bird`,
  `two_casts_panharmonicon_all_birds` (two Channelers in one main, every instance needing the non-front Bird).
  The brief's "bounce own Acidic Slime" line was built on Thragtusk (a replayed Slime never moves a goldfish win turn;
  same code path).

**The memory blowup (int#4 -> OOM).** The first build OOM'd the box. Cause (verified with a probe): the main-phase tuple
emitter (`AppendRaggaInstanceVariants`) builds the FULL cross product of every instance's digit over ONE shared upper-bound
width, eagerly: `w^m` clones per base plan. Two Channelers under two Panharmonicons = six digits; seed 9011 gi 10 had one
base plan at `w=13, inst=6` = 13^6 = **4.8M clones** (~7 GB). Partial fix `755dc816e` (`EtbChooseOneDigitLayout` +
`AppendEtbChooseLayoutVariants`, Channeler plans only; every other deck keeps the uniform emitter): (1) a per-digit TIGHT
width (nonland permanents now + 2 per nonland permanent cast before that Channeler + its own Bird), (2) the SAME-ENTRY
ORDER FOLD (one Channeler's Panharmonicon copies commute, so their digits are enumerated non-decreasing; needs the fold
list pre-sorted by a per-option key with twins adjacent). gi 10 then finished (1.6 GB, 58 s) but the CROSS-GROUP product
remained: two groups of three are C(w+2,3)^2, x 42 base plans in one breakpoint-continuation list (seed 9006 gi 5: 1,240
fans of 309,399 plans, ~4e8 clones built in one game, >4 GB). Two groups do not commute (a first-group bounce of
Panharmonicon changes the second group's instance count), so no sound order fold reaches it. Final fix `3f1f58938`: the
USER's ruling (below) removes the bounce mode from the search, leaving 2 options per instance; with the same-entry fold a
group of k instances has k+1 tuples, so the product is tiny and the tuple stays the one mechanism (option B --
sequential search of later groups -- was not needed and was not built).

**USER ruling (verbatim, 2026-12-18):** "we should only be testing the draw and bird options and, in addition, might even
be able to prune those more as needed. For example, the Bird is only useful when it helps us hit certain damage
breakpoints. In particular when it helps speed up the visible clock." Built as a reversible provider restriction
(`MTG_UNPRUNE=channelerbounce`); the human viewer keeps all three modes. The Bird clock prune ("as needed") was not built:
see the cost below.

Single games, d3 b20, 1 thread, cap 4 GB (units / wall / maxrss):

| gi | pre-Channeler (`d4a9e44cc`) | int#4c tuple (bounce on) | final (Draw + Bird) |
|---|---|---|---|
| 5 | 216,261 / 9.0 s | > 4 GB, killed | 224,064 / 11.4 s / 107 MB |
| 6 | 3,630,032 / 215 s | - | 3,372,023 / 303 s / 1.97 GB (pre-existing heavy game) |
| 8 | 7,898 / 0.3 s | - | 38,761 / 1.1 s / 75 MB |
| 10 | 29,690 / 1.8 s | 516,549 / 58 s / 1.6 GB | 36,419 / 2.0 s / 102 MB |

**Measurements (40 games, seed 9001, `--threads 8`, `MTG_RSS_CAP_GB=12`).** Before arm = `d4a9e44cc` (Venser, Channeler
not implemented), built fresh in `.claude/worktrees/flicker-base` and run with ITS OWN `cards.json` (`--cards-json`;
cards.json is read at run time from the cwd, so without it the old binary plays the new Channeler entry as a vanilla
2/1 -- a first base run did exactly that). The fresh before arm hit the 12 GB cap with the heavy games in flight (d3: 36
of 40 finished, gi 6/30/32/35 missing; d5: 38 of 40, gi 6/32 missing); every game it finished is IDENTICAL (win turn and
units) to the earlier uncapped Venser-binary runs (`build/scratch/flicker/venser/final-d3`, `final-d5`), so those full sets
are the deterministic before arm. The new arm's d3 run is identical game-for-game to the int#4d run. Wall: the two arms
ran BACK TO BACK on the same load (d3 then d5), compared on the games both finished.

| cell | avg win turn before -> after | units before -> after | same-load ms/game (common games) | per-game win turns |
|---|---|---|---|---|
| d3 b20 | 6.550 -> **6.250** | 18.22M -> 22.82M (**1.25x**) | 11.0 s -> 20.8 s (1.88x; 36 games, units 1.68x on them) | 9 faster (gi 9, 17, 21 no-win->6, 26, 28, 29, 32 8->6, 35, 36), 0 slower |
| d5 b40 | 6.525 -> **6.200** | 33.74M -> 46.60M (**1.38x**) | 23.3 s -> 43.4 s (1.86x; 38 games, units 1.55x on them) | 10 faster (gi 9, 17, 21 no-win->6, 25, 26, 28, 29, 32 8->6, 35, 36), 0 slower |

New arm wall over all 40 games: d3 29.7 s/game (4m57s), d5 61.2 s/game (10m03s). The cost is concentrated: gi 25 at d5
651K -> 9.33M units (T7 -> T6), gi 21 64K -> 2.70M (no win -> T6), while gi 35 FELL 2.65M -> 0.18M (T8 -> T7). Wall per
unit also rose (~41 -> ~47 s per M units at d3): the Channeler frames are enumeration-heavier per unit. The USER's Bird
clock prune was not prototyped (the brief for this pass did not include it); the numbers above are the input for that
decision.

**Oracle + census** (`MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=1`; play identical to the plain runs):
- d3 b20: **0 [fd-diverge]**, searched-frame 0, overflow 0, etb-choose main-phase overflow 0, no warning;
  one-axis-at-a-time gap frames=96,413, plans bp=2,187,756.
- d5 b40: **0 [fd-diverge]**; one-axis gap frames=222,314, plans bp=5,803,188. **Two checks FAIL** (items 26, 27):
  searched-frame **8,557** (must be 0) and etb-choose main-phase overflow **14** (must be 0; one
  `[etb-choose] WARNING ... 27 bits` at seed 9007 T7). End-step overflow 0.

**The one-axis-at-a-time gap is NOT unreachable lines (verified by code reading).** Every counted plan is a WAVE-0
breakpoint rank variant (`bp_choice >= 0`) of a Channeler-casting plan; `AppendBreakpointVariants` runs before the axes on
every host, so those variants carry the base's (front) tuple. The other tuple members are reached: the tuple variants are
appended after `n_before_axes` and have `bp_wave0` cleared (`MTG_BP_AXIS_W0_CLEAR`, default on), and `BpWaveWalker`
opens slots for every scanned plan that is not itself a `bp_choice` variant -- tuple clones included -- starting at rank 0
(`AddSlots`: `k0 = W` only for a `bp_wave0` plan). So (non-front tuple x breakpoint rank k) is walked by the deferred wave
walker at every rank: re-priced to a later wave under a finite budget, findable at unlimited budget. The count measures
that ordering asymmetry, not a hole. (The scry / tutor / sac-pin axes are different: there the cross product is not
built -- item 23a. Inside a breakpoint CONTINUATION the tuple is inert -- item 25.)

**Spot-check** (`logs/flicker/int4e-spot.sh`, 100 games each, seed 5101, d3 b20, `--ignore-play-profile`; base binary with
its own cards.json): Melira Pod, Eldrazi Displacer Flicker, Sea Creatures, Hydras, Accomplished Alchemist, Gods, Boars --
all 700 game-log JSONs IDENTICAL (byte-for-byte after removing the `runId` timestamp) and every `[win]` line identical.

**Open check failures (found at d5 b40, all in single games):**
- **26. searched-frame 8,557 = seed 9026 (gi 25) only, T7 frames, nest 2-3, echo_td 1-2.** gdb watchpoint on the
  census counter (single game, d5 b40, 6,771 hits sampled): **91%** come from `CrossEndsThisTurn` (the kill-only
  boundary probe `KillOnlyBoundaryEndsGame`, MTG_KO_BOUNDARY_SIM): it crosses ONE unfanned copy for every deck without a
  crossing land, so the end-step blink targets (Soulherder x2 here) and the blinked Channeler's ETB modes take the front.
  Only the boolean "did the game end in the boundary" is used; nothing in the Flicker 60 can end the game at our end
  step, so it is outcome-identical here, but it is an in-window front pick for any blink deck whose blink could
  matter. Shape of a fix: fan it like the crossing-land decks (`deck_has_endstep_blink` -> `BoundaryFan` with the blink
  digit armed), at a cost per kill-only candidate. The other **9%** are plain rollout crossings in
  `SimulateToEndImplBody` (under `BoundaryChooseByRollout` and under a nested `SolveWithLookahead`) reaching an in-window end
  step with no pin -- not diagnosed (suspects: a nested solve that returned an unfanned plan, a pin consumed by an earlier
  re-solve). The mechanism is the int#2 end-step blink digit, not Channeler code; gi 25 reaches it only because Channeler
  changed its play (Venser-binary census at d5: 0). Logs: `build/scratch/flicker/int4d/stats2-d5/err` (=2 per-hit
  lines), `build/scratch/flicker/int4e/gdb25.out` (backtraces).
- **27. main-phase tuple overflow 14 = seed 9007 (gi 6) T7, in rollouts.** The game never casts a Channeler; Venser is
  in it. The 27-bit tuple packs every digit at the WIDEST digit's bit count, and a Venser emblem digit (one per emblem per
  cast, width = its target classes) needs ~4-5 bits, so a T7 rollout plan with an emblem and ~6 digits overflows; the
  instances past the reach take the front (loud). Pre-existing since int#3 (the emblem's uniform tuple had no guard, so it
  was silent until int#4 added the storage guard); Channeler digits in the same plan make it likelier, since each takes
  the wide B too. Fix shape: per-digit bit widths (Channeler digits need 1 bit) or 64-bit storage, decode side included.

### Fixes for items 26/27 (2026-12-19, commit `4edc82da6`)

- **26, kill-only probe (7,816 of 8,557 hits):** `KillOnlyBoundaryEndsGame` now fans the end-step blink digit through
  the same search the real crossing uses and stops at the first choice that ends the game. Decks without an end-step
  blinker cross exactly as before.
- **26, the "9%" (741 hits):** all were the rollout's end-of-turn crossing on the kill-only CUTOFF turn, whose plan never
  carries a blink pin (its solve skips non-killing candidates before the boundary search). That crossing only decides
  "did the game end in the boundary", so it now searches the same choices (`CutoffTurnBlinkFanCross`). Not applied on the
  horizon turn (scored, not discarded; no hits seen). The gate uses the kill-only turn's own free-turn test (Flicker is a
  "free turn may follow" deck via Acidic Slime / Venser emblem). No census exemption by argument: both search the choice.
- **27:** the stored tuple pin is now 64-bit (Plan 856 -> 864 B). A tuple that fits the old uniform layout keeps it
  (Raggadragga, Brinelin, Hullbreaker: same values, same order); otherwise a per-digit-width layout (2-option digit =
  2 bits; wide digit = 1 + width). Overflow guard stays loud.
- **Validation:** scenarios 823/823. 40 games seed 9001, 8 threads, cap 12 GB, `MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=1`:
  d3 b20 and d5 b40 both **0 `[fd-diverge]`, searched-frame 0, end-step overflow 0, main-phase overflow 0**.
  Per-game win turns and work units IDENTICAL to the int#4 arm (d3 22,820,446 units, avg 6.25; d5 46,600,328 units,
  avg 6.20). The added crossings are not metered in units; wall d3 4m57 -> 6m10, d5 10m03 -> 10m36 (different box load,
  the other container shares the host; not a same-load comparison). Spot-check 7 decks x 100 games (Melira Pod, Eldrazi
  Displacer Flicker, Sea Creatures, Hydras, Accomplished Alchemist, Gods, Boars): full game logs identical except `runId`.
  Outputs `build/scratch/flicker/fix2627/`, `build/scratch/flicker/int4d/spot-fix{base,new}/`; handoff
  `logs/flicker/fix2627-handoff.md`.

### Fix for item 25 (2026-12-19, commit `8712e0c5e`)

**Root cause of the T6-scored / T7-played mismatch** (reproduced on the int#4d WIP rebuilt on `0dfe2d8f9`, fixture
`two_casts_bird_bird`, traced with a per-instance pick print). The committed line was `Channeler (tuple Bird) | bp k0`
(k0 = the base continuation, which inherits the outer tuple's remaining digits). Its score came from the BP NODE: a
node child is re-applied from the pend SNAPSHOT (`BpPrefixSnap`, `ApplyPlanDirect(..., &node_snap)`), and that apply's
entry guard `_sctt` re-installed the plan's tuple at the SNAPSHOT's ordinal (1, after Channeler 1 fired) instead of the
ordinal the full apply installed it at (0). So the resumed tail re-read the tuple from digit 0: Channeler 2 took digit 0
(Bird) in the scoring, while the executor's full replay of the same line read digit 1 (the front, Draw). Neither memo
suspect was the cause; it was a rank remap between the scoring (resumed) apply and the recording/executor (full) apply.
The same remap applies to the wave loop's prefix resume (non-pending capture).

**The fix** (all in `8712e0c5e`):
- `ContPins::cast_trigger` (int64) + `ContPinsOf` + `ContPinScope` install the continuation's OWN tuple at its own
  ordinal (digit 0 = its first instance), in every continuation scope of both worlds (ContPinFrame in the rollout, the
  record replay and both breakpoint routes in the executor). This is item 25 proper: the continuation tuple variants
  `AppendSubdecisionAxes` already emitted (`cont_axes_only`) were inert duplicates of the base continuation.
- `BpPrefixSnap::pin_ctt_base`: both capture sites record `g_cast_trigger_target_pin_base`; the resume restores it when
  the plan carries its own tuple (`_sctt` active, so its dtor restores the outer base). This is the mismatch fix.
- `BuildBreakpointKey` folds the live cast-trigger pin (raw value + the cursor since its install) while > 0, exactly the
  landfall-policy precedent: the continuation list's base entry plays the outer pin's remaining digits and the emitter
  skips that inherited tuple, so a list derived under one outer pin must not be served under another (BpEnumEntryFor).
  The raw value also covers the Ulamogs' flat read.
- No search of one digit at two levels: a plan's tuple counts only its own casts' instances; a continuation's tuple
  only the continuation's. The WIP's sequential Channeler search (option B) and its `all_tuples` emission are NOT in
  this fix (option B was superseded by the USER's Draw + Bird ruling; the key fold replaces `all_tuples`).

**Validation.**
- Build clean; `test/scenarios.sh` **824/824**. New fixture `flicker_channeler_continuation_bird` (Panharmonicon;
  Channeler A's instances Bird + bounce Channeler B, B recast in the site-10 continuation needing Bird + Bird; needs
  `MTG_UNPRUNE=channelerbounce`): `0dfe2d8f9` **T7 (FAIL)**, fix **T6 (PASS)**. On the int#4d WIP rebuilt with the fix,
  `two_casts_bird_bird` goes T7 -> T6 (committed continuation `bp_choice=1`, the ctt-17 entry, replayed under its own pin
  at base 1).
- Flicker 40 games seed 9001 d3 b20, 8 threads, cap 12 GB, `MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=1`: **ABORTED by the
  RSS cap** (12.9 GB, gi 6 and gi 25 in flight; item 28). The 38 finished games: **0 `[fd-diverge]`**, win turns
  identical game for game to `fix2627/new-d3`; full logs differ in gi 15 and gi 30 (same win turn); units move in most
  games both ways (gi 5 224,064 -> 276,132; gi 21 2,243,557 -> 1,820,307; gi 26 41,077 -> 12,509). No census line (the
  process aborted). d5 b40 not run (it would hit the same wall).
- Single games, 1 thread: gi 25 (seed 9026) wt 7, 3,801,114 units (was 3,803,620), 158 MB, census searched-frame 0,
  overflows 0. gi 6 (seed 9007): **> 10 GB at 2:54** (was 293 s / 1.98 GB / 3,372,023 units).
- Isolation on gi 6 (temporary env toggles, not committed; cap 4 GB): the continuation-pin install OFF (snapshot base +
  key fold ON) = wt 7, 3,371,955 units, 1.94 GB, 5:08 -- the baseline; key fold OFF or snapshot base OFF (pin ON) both
  exceed 4 GB. So the cost is entirely the newly searched continuation tuple, and it is the Venser emblem (a census of
  the continuation fans: 1,069 one-instance, 169 two, 18 three, 49 four-instance fans in the first 3 GB, the big ones all
  with an emblem; Channeler-only fans add at most 8 clones).
- gi 5 rollout stats (pin on vs off): node children 546 -> 742, interior nodes 5,603 -> 25,852, continuation derivations
  23,844 -> 30,920, units 223,974 -> 276,132, wt 5 both.
- Spot-check vs `0dfe2d8f9` (`mtg.fix3`), 100 games each, seed 5101, d3 b20, `--ignore-play-profile`, full game logs
  compared ignoring `"runId": ...`: **Boars, Sea Creatures, Melira Pod, Eldrazi Displacer Flicker: identical** (avg 4.76,
  5.67, 4.62, 4.15). Ulamog decks (the key fold's raw-pin part): **Keep Mana, Blood Sun, Unpredictable Cyclone:
  identical** (5.81, 5.35, 4.77); **Extra Turns: 1 game moved, gi 92, win turn 4 -> 4** (a third Walk the Aeons cast in
  the T4 main; the only change that can reach a deck without a tuple card is the key fold, i.e. a continuation list now
  derived under its own live Ulamog pin rather than served from another pin's entry). Avg 4.76 -> 4.76.
  Outputs: `build/scratch/flicker/fix25/` (spot-new, spot-ubase, spot-unew, oracle-d3, big, diag-g6-d3, g5stats, g6dbg).

**Item 28 as it stood before the ruling (superseded):** the fix is complete and sound, but it makes the search honour every
Venser-emblem target of every continuation cast, and the emblem's eager w^m fan makes that unaffordable in gi 6. Options:
(a) search each cast's emblem target sequentially (at its own cast, as int#4d's option B did for Channeler) or lazily, so
the cost is a tree over the casts actually reached, not a product; (b) a sound emblem-target collapse (e.g. tighten the
width from permanents to identity classes -- sound, but only trims clamped duplicates); (c) a goldfish target fold for the
emblem (opponent lands / opponent creatures as classes) -- LOSSY-in-principle (Soulherder counts creature exiles; a lock
win can count lands), so USER-owned and PROVISIONAL like item 20. Until one lands, `8712e0c5e` cannot pass the 40-game
d3 / d5 Flicker validation at 8 threads under the 12 GB cap.

### Item 28: Venser's -8 is not offered to goldfish play (USER ruling, 2026-12-19, commit `4f5dfcc07`)

**The USER's words (verbatim):** *"I feel like the Venser Emblem is not even something we should create in goldfishing?"*;
then *"It isn't particularly helpful except perhaps to exile all opponent permanents and lock them out, (with our current
lockout mechanism) but I figure we might win before that happens anyway ?"*; and *"Naturally in 1v1 the emblem can be great
if the game lasts that long, (being unable to activate it is why it is still a mediocre ability at best) because you can
target the top permanent that your opponent controls each time. But goldfishing is quite different as the ability lands late
and doesn't realistically speed up the win."*

**What was built.** A provider prune, `DecisionProvider::OffersVenserEmblem` (root: false), consulted in the loyalty
enumeration's `emblem_spell_cast_exile_target` branch for autonomous play only. The engine still implements the emblem and
resolves it, and a human / the viewer is still offered the -8 whenever it is legal. `MTG_UNPRUNE=venseremblem` restores it
(UnprunedGate::VenserEmblem). Why it is a dominance in our model: the goldfish opponent never blocks or acts, so exiling its
permanents does nothing for our clock except toward the free-turn lock, and exiling our own is at best neutral (in theory an
own-permanent leaves-the-battlefield trigger -- Thragtusk's Beast, Soulherder's counter on a creature exile -- could make an
own exile worth something; the ruling stands regardless). The -1 needed nothing: it was already never offered to autonomous
play (the Serra -6 precedent). Decks that run the card: **Flicker only** (`grep` of `decks/`, archived lists excluded).
- **GOLDFISH-SCOPED.** This tree has no 1v1 / control-mode predicate, so the prune is unconditional here; the code comment
  at the prune site and the hook's header say a 1v1 mode MUST lift it whenever the opponent acts.
- **Information for the USER: autonomous Flicker play can no longer lock.** The deck keeps its free-turn lock TRAIT
  (`GoldFishRunner::DeckMayLockOpponent` still reads `emblem_spell_cast_exile_target`), so `deck_has_free_turn` -- and with it
  the opponent's opening-hand hurdles and the spawn land requirement -- is unchanged (changing it would re-deal every
  opponent, and a human can still reach the -8 in the viewer). Only the autonomous route to the lock is gone.
- **"We win before that" has a number:** in the 80 played games of `fix2627/new-d3` + `new-d5`, and again in the 80 of this
  change's d3 / d5 runs, 0 games hold an emblem or a free turn; Venser is cast in 5 of 40 games per run, activated in 4, and
  the highest loyalty any played game reached is **9 (seed 9001 gi 18, which never activated the -8 at 9)**. So the -8 the search
  explored in gi 6 was a hypothetical deeper turn, never a played line.

**Validation** (binary `build/scratch/flicker/fix28/mtg.fix28`; the committed source differs from it by comments only):
- `test/scenarios.sh` **824/824** (incl. `flicker_venser_emblem_exiles_on_cast`, which stages the emblem directly).
- gi 6 (seed 9007), 1 thread, `MTG_RSS_CAP_GB=4`, oracle on: **passes** -- wt 7 (= before), 2,746,247 units (base
  3,372,023, -18.6%), 3:26 wall (base 4:53), census searched-frame 0, overflow 0, 0 `[fd-diverge]`.
- Flicker 40 games seed 9001, 8 threads, cap 12, `MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=1`, vs `fix2627/new-d3` / `new-d5`
  (the `0dfe2d8f9` binary, i.e. before fix 25 and this change):

  | run | avg win turn | units | wall (8 thr) | `[fd-diverge]` | census |
  |---|---|---|---|---|---|
  | d3 b20 | 6.2500 -> **6.2500** | 22,820,446 -> 22,195,088 (-2.7%) | 6:10 -> 6:21 | 0 | searched-frame 0, overflow 0, etb overflow 0 |
  | d5 b40 | 6.2000 -> **6.1750** | 46,600,328 -> 45,944,439 (-1.4%) | 10:36 -> 15:50 | 0 | searched-frame 0, overflow 0, etb overflow 0 |

  Per game: d3 -- every win turn identical; full logs differ in gi 15 and gi 30 only (the fix-25 moves, same win turn).
  d5 -- logs differ in gi 15 (wt 7 -> 7) and **gi 34 (wt 6 -> 5, units 759,890 -> 234,061)**; no game is slower. No played
  game used the -8 before, so no game lost one. WALL IS CONTENDED: the box's load average was ~14 against our 8 threads (the
  other container), and games with IDENTICAL units took up to 2.1x the wall (d5 ms/unit 0.055 -> 0.090, d3 0.076 -> 0.088);
  units are the comparison.
- Spot-check (100 games, seed 5101, d3 b20, `--ignore-play-profile`, full logs ignoring `runId`): **Flicker** vs `0dfe2d8f9` (fix 25 + this change together): avg 6.44 -> **6.43**, 0 `[fd-diverge]`, logs differ in 4 games -- gi 30 **wt 7 -> 6**, gi 22 / 53 / 77 same win turn; no game slower. Neither arm's 100 games hold an emblem or a free turn (Venser cast in 11, activated in 8, max loyalty 9 at gi 65). **Controls, vs the fix-25 arms: Boars, Sea Creatures, Melira Pod, Eldrazi Displacer Flicker, Keep Mana, Extra Turns, Blood Sun, Unpredictable Cyclone -- all 100/100 logs identical** (4.76, 5.67, 4.62, 4.15, 5.81, 4.76, 5.35, 4.77); the change cannot reach a deck without Venser. Outputs: `build/scratch/flicker/fix28/` (g6, oracle-d3, oracle-d5, spot-new, spot-base, scen.log); scripts `logs/flicker/fix28-*`.

**Deferred design note (a): searching a live emblem per instance.** Needed only if a board WITH an emblem is searched again
(the viewer's search-from-here after a human -8, `MTG_UNPRUNE=venseremblem`, or a 1v1 mode). Findings from the slice that
stopped for the ruling (no code kept; a probe diff is `logs/flicker/fix28-emw-probe.diff`):
- The blowup is the eager fan itself: gi 6's 10 GB was one continuation derivation materialising a 4-5 instance fan
  (26^4 = 457k, 26^5 = 11.8M Plan clones) -- the plan pool held only 37-495 MB at the abort.
- The LAZY route (`kFanCastTrigger` / `PbLazyLayout`, Blood Sun perf part 3) removes the Plan clones but not the exponent:
  every lazy consumer still walks positions (`PbLazyOrderFs` sorts a uint32 perm over the whole list; the continuation
  derivation's selection is per position; `BpLazyFullBytes` walks them), so an 11.8M fan is still ~47 MB of perm and an
  O(N log N) sort per derivation. It would also need a multi-digit (mixed-radix, per-group) fan kind, int64 fan sizes, and the
  dig-axis twin fix from `b700bfa6c` (origin/wip/triple-prep-ply-20261218) wherever a dig source meets the fan.
- The PER-CAST route is the one that removes the exponent: a plan's tuple carries the emblem digits of its FIRST cast only,
  and each later cast re-opens the site-10 continuation (the int#4d option-B shape for Channeler, `logs/flicker/int4d-optionB-wip.diff`:
  arming predicate + snapshot forget + nested re-arm from the continuation top + the AIEngine `put_in_hand_armed` twin), so the
  search is a tree over the casts actually reached, with each level's width the exact class count at that cast. It must keep
  fix 25's `pin_ctt_base` restore and key fold, and it needs the site-10 TRUNCATION (node hosting) wherever the base plan's
  later emblem instances would otherwise resolve at the front digit.
- (b), a tighter sound width, is small: classes split mid-turn (tapped / untapped, per-turn flags), so the only safe bound is
  own permanents + added + the opponent's classes now -- roughly 26 -> 21 per digit.

### Fix for item 18: Venser +2 on a permanent cast earlier in the same main (2026-12-19)

**The gap.** Venser's +2 is enumerated on the board a plan STARTS from (one action per target representative), and the
activation trails the plan's casts. Breakpoint site 9's delta rule keyed new ABILITIES, and the +2 was there from the
start, so "cast Thragtusk / Wall of Omens, then +2 it in the same main" with Venser already out was unfindable at every
budget. Completeness fix, no flag.

**The fix** (TurnSolver.cpp, no other file):
- `VenserPlus2Reps` is now THE one enumerator of +2 target representatives (identity class + restricted-twin fold,
  moved out of the loyalty enumeration unchanged); the enumeration and site 9 both read it.
- Site 9 key `kActVenserTarget` (231): `SnapshotActivatableAbilities` records one key per representative while a +2 is
  live (`VenserPlus2Live`: an own walker with the ability, loyalty > 0, not activated this turn).
- Gate `VenserNewTargetPending` (inside `PostEntryActivationPending`): opens when a representative NOW is not reachable
  from the plan-start ones. Reachability is the activation's own resolution rule: a start representative r, trailing
  the casts, exiles `VenserBlinkTargetIndex(r)` on the current board. So a second Plains, or a land the plan tapped for
  mana while its untapped twin was the representative, opens nothing; a new class (a cast creature, a token, a first
  land of its kind) or a representative whose start twin is gone does. Fast path: every current representative is a
  start representative -> no open, no twin walk.
- `PlanOpensBreakpoint`: with a +2 live at plan start, a plan holding any action other than the Venser activation is
  marked for site 9 (superset in the safe direction; a plan that activates Venser cannot open it).
- The re-plan is the ordinary searched site-9 continuation (searched-only, "do nothing more" included).

**Validation.**
- Fixture `flicker_venser_plus2_same_main_cast` (Venser out, Thragtusk in hand, opponent 8): `mtg.fix28` T7 (FAIL),
  fix T6 (PASS, life 30). `test/scenarios.sh` 825/825.
- Flicker 40 games, seed 9001, 8 threads, cap 12, `MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=1`, vs `fix28/oracle-d3|d5`:

  | cell | avg win turn | units | `[fd-diverge]` | census |
  |---|---|---|---|---|
  | d3 b20 | 6.2500 -> **6.2500** | 22,195,088 -> 21,988,971 (-0.9%) | 0 | searched-frame 0, overflow 0, etb overflow 0 |
  | d5 b40 | 6.1750 -> **6.1750** | 45,944,439 -> 45,222,568 (-1.6%) | 0 | searched-frame 0, overflow 0, etb overflow 0 |

  Full game logs IDENTICAL in all 40 games at both cells (no game faster or slower); units move both ways per game
  (d5 gi 11 +4.9%, gi 6 -12.8%). No played game in this set casts a permanent beside an unactivated Venser in a way the
  new continuation beats. Wall 6:21 -> 3:55 (d3) and 15:50 -> 9:52 (d5) is box load, not the change.
- No spot-check of other decks: every new path is gated on `VenserPlus2Live` (Flicker is the only deck running Venser)
  and the enumeration refactor is the same code moved. Outputs `build/scratch/flicker/perf2/i18-d3`, `i18-d5`;
  scripts `logs/flicker/perf2-run.sh`, `perf2-cmp.py`.

### Item 17: Venser's +2 timing, precombat or post-combat (USER rulings, 2026-12-19)

**The USER's words (verbatim):** *"Flicker timing is tricky because we do want to do it later in the turn in most cases,
but, occasionally we want to do it earlier to boost Soulherder. It depends on whether that 1 damage x number of
soulherders out is more than the creature we are flickering can attack for this turn."* and *"Also, we need to be careful
since Thassa being no longer available as an attacker due to lower devotion is an other case that could lead to us
wanting to go late."*

**What was built (a deviation from the ledger's `RestrictedSecondMainLive` sketch, and why).** A restricted main 2
would have to classify each target on the POST-combat board, where every attacker is already tapped (the combat delta is
0 for all of them); the classification needs the board at the END of main 1, which no post-combat state holds without a
new stamped field. So the timing rides the existing POST-COMBAT TAIL route (KeepMana's `GameState::m2_tail`):
- The +2 is still enumerated ONCE per target in main 1 (menu unchanged; item 18's site-9 continuation composes: a
  just-cast target is summoning-sick, so it normally stays precombat unless its exile costs damage, e.g. devotion).
- When the trailing pass applies it in the precombat main, `TurnSolver::DeferVenserPlus2ToPostCombat` (rollout and
  executor alike) measures THIS turn's combat damage on two copies with the engine's own `SimulateCombat`: `d_keep`, and
  `d_exile` after `ExileOwnPermanentUntilEndStep` (Soulherder's exile counters, devotion / type statics -- Thassa --
  and every leave effect). `DecisionProvider::VenserPlus2PostCombat` (root rule: post-combat iff `d_exile < d_keep`;
  ties stay precombat) decides. Post-combat -> the action is attached to the tail and skipped; the rollout applies the
  tail at `SimulateCombat`'s end, the executor in its main 2 (`ProviderSecondMainLive` now opens while a tail is
  pending, `M2TailPendingThisTurn`). Exact at the point of application (the board the plan built), so no "both mains"
  fallback was needed. Generic: no card names; the delta is whatever the engine's combat says.
- `MTG_UNPRUNE=vensertiming` (`UnprunedGate::VenserTiming`): each target is enumerated twice, pinned precombat
  (`chosen_x` 1) and post-combat (`chosen_x` 2). Not in human play (the viewer keeps both mains) and not on a deck that
  plays a full second main (its main 2 already offers the +2).
- Precombat-ETB exceptions in this 60: none found. The +2's return is at the end step either way; nothing pumps
  attackers but Soulherder (the rule counts it); Restoration Angel's flash, Blade Splicer's Golem and Thragtusk's Beast
  are summoning-sick or unaffected either way.
- Cost note for perf pass 2: the two probes (state copies + SimulateCombat) run per precombat +2 apply and are NOT
  metered in units.

**Validation.**
- Fixtures: `flicker_venser_plus2_postcombat_attacker` (Thragtusk attacks, then +2: T7 -> **T6**),
  `flicker_venser_plus2_precombat_soulherder` (+2 on Wall of Omens before combat pumps Soulherder: T5 both, stays
  precombat), `flicker_venser_plus2_postcombat_thassa_devotion` (a precombat +2 on a blue Channeler drops devotion to 4
  and Thassa stops attacking: T7 -> **T6**). `test/scenarios.sh` 828/828.
- Flicker 40 games, seed 9001, 8 threads, cap 12, oracle + census, vs item 18 (`perf2/i18-*`):

  | cell | avg win turn | units | `[fd-diverge]` | census | logs differ |
  |---|---|---|---|---|---|
  | d3 b20 | 6.2500 -> **6.2500** | 21,988,971 -> 21,664,112 (-1.5%) | 0 | 0 / 0 / 0 | gi 18 (same wt) |
  | d5 b40 | 6.1750 -> **6.1750** | 45,222,568 -> 44,379,137 (-1.9%) | 0 | 0 / 0 / 0 | gi 18 (same wt) |

  gi 18: the +2 on Acidic Slime moved post-combat, so the Slime attacks first (T6 damage 2 -> 4); same win turn.
- **A/B for the USER: rule vs `MTG_UNPRUNE=vensertiming` (both mains), same 40-game sets:** d3 avg 6.2500 vs 6.2500,
  units 21.66M vs 23.08M (unprune +6.6%); d5 avg 6.1750 vs 6.1750, units 44.38M vs 45.80M (+3.2%). **No game's win turn
  differs in either cell; the rule loses no game here.** Logs differ in gi 18 (d3) and gi 8, 18 (d5), same win turns.
  0 `[fd-diverge]` and census 0 in both arms.
- Spot-check (100 games, seed 5101, d3 b20, full logs ignoring `runId`): **Keep Mana (the other post-combat-tail user),
  Boars, Melira Pod, Eldrazi Displacer Flicker: 100/100 logs identical** to `fix28/spot-new` (5.81, 4.76, 4.62, 4.15).
  **Flicker vs item 18: avg 6.43 -> 6.44, one game moved: gi 47 (seed 5148) wt 6 -> 7 -- a game the rule LOSES on this
  sample.** 0 `[fd-diverge]`.
- **gi 47 root cause: BUDGET RE-PRICING, not the rule** (single games, `--seed 5148 --game-index 47 --games 1`, 1 thread,
  cap 4, `--ignore-play-profile`; outputs `build/scratch/flicker/g47/`):

  | arm | d3 b20 | d3 b0 | d8 b0 |
  |---|---|---|---|
  | item 18 (`mtg.i18`) | **T6**, 178,991 units | - | - |
  | item 17, rule | T7, 157,242 | **T6**, 355,093 | **T6**, 382,702 |
  | item 17, both mains (`MTG_UNPRUNE=vensertiming`) | T7, 121,233 | **T6**, 369,143 | **T6**, 389,583 |

  The both-mains arm loses the same turn at d3 b20, so the timing restriction is not what costs it, and both arms find
  the T6 line at every unlimited budget. Where it diverges: T4 main 1, long before any Venser activation -- item 18 plays
  Misty Rainforest + Panharmonicon, both item-17 arms Soulherder + Azorius Chancery (then Panharmonicon T5, a double Wall
  of Blossoms T6, Slime T7). Venser is still in the library at T4; the T4 search's rollouts reach a +2 on the deeper
  turns, and item 17 changes how those lines are priced (the trailing +2 now leaves main 1 for the post-combat tail, a
  different rollout path with a different unit count), so the b20 budget lands on a different T4 candidate. A small-budget
  outcome of the re-pricing, the "unchanged average" case in both 40-game cells; no amendment of the rule is indicated.
  (The first repro attempt used `--seed 5101 --game-index 47`, which replays seed 5101's game 0 with gi 47's spawn slot --
  a different game; in single-game mode the seed must be base + gi.)

### Item 29: Aether Channeler's bounce -- own LTB payoff, recastable now, attack first (USER ruling, 2026-12-19)

**The USER's words (verbatim):** *"The greatest mana we can hit by turn 7 is 11 even in the best case, since we only have
4 birds for acceleration. So 13 will never be reached in a helpful state. 8 with a Thragtusk out is somewhat unlikely, but
not impossible. In that case the attack -> bounce -> replay Thragtusk line might make sense when we have no other
significant threats to play and this line speeds up our clock. Any other situation (bouncing anything else or Thragtusk to
hand without being able to replay immediately) seems like a waste."* (amending the 2026-12-18 Draw + Bird ruling, item 24.)

**What was built.**
- **The restriction lives in the provider.** `DecisionProvider::EtbChooseOneBounceAdmits` (root, every provider; only the
  Flicker 60 runs `etb_choose_one`) admits a searched bounce target only if it is OUR OWN nontoken permanent whose card has
  a leaves-the-battlefield payoff (`EtbChooseOneBounceCandidate`: `ltb_self_creates_tokens` -- Thragtusk --,
  `ltb_return_creatures`, `ltb_damage_any`), at sorcery timing (not in an end-step resolution unless it has flash), with a
  cast left under a restrictor, and its `EffectiveSpellCost` payable by `AvailableManaPool` (+ floating) at the moment the
  trigger resolves -- optimistic, a superset, as the ruling allows. `EtbChooseOneOptions` consults it in place of the old
  whole-mode drop (autonomous only, and only while the instance has a draw / token mode, so a list is never emptied).
  `MTG_UNPRUNE=channelerbounce` still admits every target. Human play is unchanged (all three modes, every legal target).
- **Widths.** `EtbChooseOneAxisWidth` / `EtbChooseOneDigitLayout` add, under the restriction, one rank per own candidate on
  the battlefield plus one per candidate the plan casts before that Channeler (an upper bound: affordability is not
  counted, so a rank past the real list clamps). A board with no LTB-payoff permanent keeps width 2 (byte-identical).
- **Timing (attack -> bounce -> replay).** A searched post-combat PIN, beside the precombat plan, never instead of it:
  `AppendEtbChoosePostCombatVariants` emits, for each Channeler tuple variant whose LAST Channeler cast picks a rank past
  its modes (a bounce), one more variant with that cast pinned post-combat (`Action::chosen_x = 2 + h`, h = the tuple
  digits before its instances; `EtbChooseOnePostCombatPin`). `SplitPostCombatTail` (the KeepMana route) moves a pinned cast
  to the post-combat tail for ANY provider (gated on `deck_has_cast_target_trigger`), splits the tuple (`CttTupleSlice`:
  head digits [0, h), tail digits [h, end), same V1/V2 format; both worlds install a tail's tuple at its own ordinal) and
  clears the pin on the tail's cast. `M2TailKeyCompute` mixes a Channeler tail's tuple (KeepMana keys unchanged). The
  rollout applies the tail at `SimulateCombat`'s end and the executor in its main 2 (`ProviderSecondMainLive`, item 17);
  the bounced Thragtusk's recast is the tail's site-10 continuation. Not emitted in human play or on a deck with a full
  main 2. Limitation (stated in code): only the plan's last Channeler can be pinned (two Channelers and a replay is 11+
  mana; the USER: 11 is the T7 ceiling).
- Item 17's placement re-checked as asked: its decision is `DecisionProvider::VenserPlus2PostCombat` (a provider hook;
  `MTG_UNPRUNE=vensertiming` offers both timings); the engine only measures the two combat deltas and applies the
  provider's choice. No move needed.
- Harness: `expect_log_lacks` (main.cpp) -- substrings no game-log action line may contain.

**Validation** (binary `build/scratch/flicker/i29/mtg.i29`).
- Fixtures: `flicker_channeler_bounce_attack_then_replay` (Thragtusk can attack, 8 lands, opponent 15: T5 attack, main 2
  Channeler bounces Thragtusk + recast, **T6** at life 25 -- precombat bounce or no bounce are T7);
  `flicker_channeler_bounce_no_replay_mana` (7 lands: no bounce, T7, life 20); `flicker_channeler_bounce_skips_wall_of_blossoms`
  (the Wall is never recast); `flicker_channeler_search_skips_bounce` renamed `flicker_channeler_bounce_sick_thragtusk_recast`
  (the 13-mana board: now **T6** life 25, was T7). `test/scenarios.sh` **831/831**.
- Panharmonicon re-probes (d3 b20, 1 thread, cap 4): seed 9011 gi 10 wt 6, 36,445 units, 102 MB; seed 9006 gi 5 wt 5,
  291,425 units, 567 MB (was 276,132 under fix 25). Census 0, overflow 0.
- Flicker 40 games, seed 9001, 8 threads, cap 12, oracle + census, vs item 17 (`perf2/i17-*`):

  | cell | avg win turn | units | `[fd-diverge]` | census | logs differ |
  |---|---|---|---|---|---|
  | d3 b20 | 6.2500 -> **6.2500** | 21,664,112 -> 21,685,908 (+0.1%) | 0 | 0 / 0 / 0 | none |
  | d5 b40 | 6.1750 -> **6.1750** | 44,379,137 -> 43,578,181 (-1.8%) | 0 | 0 / 0 / 0 | none |

  No game of either set holds the bounce line (a Thragtusk on board, a Channeler and 8 mana); units move in a few games
  (d5 gi 5 1.98M -> 1.12M, d3 gi 6 +0.6%). Wall (9:52 d3, 28:26 d5) was measured with the host at load ~35-39 on 24
  cores (the other container); units are the comparison.
- Spot-check (100 games, seed 5101, d3 b20, `--ignore-play-profile`, full logs ignoring `runId`): **Flicker, Keep Mana,
  Boars, Melira Pod, Eldrazi Displacer Flicker (vs `perf2/spot-i17`) and Sea Creatures, Blood Sun (vs `fix28/spot-new`):
  all 700 logs identical** (6.44, 5.81, 4.76, 4.62, 4.15, 5.67, 5.35); 0 `[fd-diverge]` in Flicker. Keep Mana shares the
  post-combat tail and Boars / Sea Creatures / Blood Sun set `deck_has_cast_target_trigger` (the split's new gate): no
  move. Outputs `build/scratch/flicker/i29/` (scen.log, d3, d5, spot); chain `logs/flicker/i29-chain.sh`.

### Perf pass 2

Profile (Profile build, seed 9012 gi 11, d3 b20, dwarf call graph): diffuse; ApplyPlanDirectBody 32.8% inclusive,
SolveWithLookahead 18%, SolveUncachedBody 17%, SimulateToEnd 12%, CollectActions 10% (4.4% self), SimulateCombat 7.6%,
and **`DeferVenserPlus2ToPostCombat` 4.74%** -- item 17's two probes, which are unmetered (they do not show in units).
No Channeler cost is visible, so the Bird clock prune is not built (USER: only if there is a cost to cut).
Turn census (same game, change 1 binary): 116 decisions, median 7,762 units, max 118,360 (T3 main 1, 6.6x budget,
22,378 plans, 1.39M greedy walk enters); units rollout_step 35.2%, greedy_fallback 33.8%, la_cand 19.6%; no decision over
10x budget.

**Change 1 -- Venser +2 exile-probe short-circuit (exact).** New provider hook
`DecisionProvider::VenserPlus2NeedsExileProbe(s, d_keep)` (default `d_keep > 0`), consulted in
`DeferVenserPlus2ToPostCombat` right after the keep-probe: when keeping the flickered creature home costs no combat
damage, `VenserPlus2PostCombat` cannot choose the post-combat route, so the exile probe (a state copy +
`SimulateCombat`) is skipped. The decision stays in the provider (an override must stay consistent with
`VenserPlus2PostCombat`).
- Paired concurrent single games, d3 b20, units identical: 9012 gi 11 162.1 -> 152.3 user-s (**-6.0%**), 9033 gi 32
  210.2 -> 198.4 (**-5.6%**).
- Flicker 40 games vs item 29 (`i29/d3`, `i29/d5` -> `p1/d3`, `p1/d5`): d3 b20 6.2500 -> 6.2500, units 21,685,908
  identical; d5 b40 6.1750 -> 6.1750, units 43,578,181 identical; full logs differ in 0 games; 0 `[fd-diverge]`;
  census searched-frame 0, overflow 0, etb-choose overflow 0. (Batch wall 9:52 -> 5:27 and 28:26 -> 11:47 is mostly
  host load from the other container; the paired single games are the wall measurement.)
- Spot-check (100 games, seed 5101): Flicker 100/100 logs identical, 6.44.
- Gate batch (one pooled batch, 8 threads, `build/scratch/flicker/gate/manifest.json`: Flicker d5 b20 60g + d3 b10
  60g, Hinata d5 b30 150g, seed 2002), core-ms per game: Hinata 4,154; Flicker d5 b20 **40,489** (**9.75x** Hinata in
  the same run; 8.36x the cached 4,842.7); Flicker d3 b10 18,685 (4.50x).
  Baseline (item 29 binary, same manifest, run afterwards under heavier host load): Hinata 8,228; Flicker d5 b20
  75,795 (**9.21x**); d3 b10 38,371 (4.66x). All six digests identical between the arms (Hinata c35ca399, Flicker d5
  ecdda72d, d3 463a6cb5); units identical. The in-run ratio moves 9.21x -> 9.75x, inside the host-load noise (the
  baseline ran at ~2x the per-game wall of every job): change 1's ~6% is below what the gate batch resolves on this
  shared box, so the paired single games are its measurement. **Flicker is ~9-10x Hinata at d5 b20, not ~4x**: the gate
  is far off, and a per-node or branching cut of order 3x is needed, not a few percent.

### Perf pass 3

**The gated shape.** `scripts/suite_gate.py` gates on the largest pooled ms/game over the searched (depth > 0,
budget > 0) shapes; `test/regression.sh` drops the depth key on depth-5 rows (value_play decides) and Flicker has no
`value_play` block, so its suite rows would run **d5 b20** (play row) and **d3 b10** (sanity row). They would also attach
`decks/Flicker/Flicker.profile.json`, which DOES NOT EXIST yet (the Stage-4 baseline profile): every gate number so far
uses the engine-default keep rule (no profile).

**Where the cost is: mulligan bottom trials.** p1 binary, d5 b40, 40 games (seed 9001): the 24 keep-7 games cost 3.73M
units (avg 155K), the 9 one-mulligan games 9.69M, the 7 two-mulligan games 30.15M, of 43.58M total. ~91% of the cost is
in mulligan games, ~86% in the pre-keep-table bottom trials (each candidate bottom played out as a full game at play
settings). Flicker mulligans 40% of hands under the default keep rule. So the gate ratio is roughly (mulligan
multiplier ~7) x (per-game search cost ~1.4-2.3x Hinata). Per the standing USER rule, making only the trials cheaper
(or changing the keep policy) to pass the gate is not allowed; only play-search cuts count, and those are what this
pass works on. The number the gate reads will move a lot once a Stage-4 profile / keep table exists -- a USER-facing
fact, not a lever.

**Free turns cost ~10% units, and they are used.** Flicker carries the lock trait (Acidic Slime's land destroy, Venser's
emblem), so the turn-edge prunes stand down wherever `FreeTurnMayFollow` cannot certify "no free turn"; on the heavy
games kill-only is armed 0 times. Gate manifest Flicker d5 b20 (60 games, seed 2002, p1 binary): MTG_FREE_TURNS=0 ->
units 36.52M -> 33.00M (**-9.6%**), avg 6.5000 -> 6.6167; the default run's `free_avg=0.30` (free turns per game). So
the lock is reached often enough to be worth 0.12 turns per game; the stand-down is not waste. Single games: gi14 (9015,
d5 b40) 591,591 -> 428,582 units; gi32 (2034, d5 b20) 4.56M -> 3.77M. `MTG_FREE_TURN_REACH_AUDIT` on gi4: 16,729 checks,
11,276 certified, UNSOUND 0. A sounder per-candidate certificate could buy part of the ~10%; not built yet.

**Land-drop fold: a USER proposal only.** T4 of gi32 enumerates 34 main plans for 12 distinct post-apply states; about 5
of the 12 hold a land. Folding "hold the land" plans away would be lossy here (mid-turn draws, Azorius Chancery's
bounce, fetch shuffles, checkland ordering), so it is not built; it needs a USER decision.

#### Flicker target dedup + tiers (USER rulings 2026-12-19)

**The USER's words (verbatim):**
- *"We should also deduplicate flicker targets as much as possible. For example Wall of Blossoms and Wall of Omens are the
  same. In theory if done after the attack phase flickering Aether Channeler to draw is the same kind of thing. Also, we
  don't care about the flicker order unless the timing within the turn is different."*
- *"Of course if you have multiple flickers that is where multiple even of the same type are relevant, since you can pick
  one and then the other. Otherwise they don't need to be considered. But as mentioned the order doesn't matter."*
- *"Also, we should prune less desirable options like Reflector Mage or Birds as flicker targets except when there is no
  other target and we want to enable something like Soulherder. Even worse of a target would be Soulherder itself."*
- *"Acidic Slime is more arguable. In a real game it is great, but it might be too weak here."*
- *"Yes exactly. If the slime can get the extra turn that might be an actual use case for flickering Reflector Mage to
  remove any tokens from the opponent."*
- *"And similarily that would be an exception to the bounce from Aether Channeler. However, I don't think we should
  enable this often."*

**What was built** (all autonomous-search only; the human viewer still sees every target):
1. **Fungible class (identity fold, `MTG_UNPRUNE=blinkfungible`).** `CardDefinition::blink_fungible_sig`, derived at load
   (`BlinkFungibleFromJson`): a hash of types, supertypes, keywords, template and parameters, nonzero only when every
   parameter key is on a reviewed list of enter/leave behaviours that read nothing of the permanent's own colour, cost,
   P/T or subtypes. The end-step blink's class key uses it for a clean permanent unless an enter watcher is on the
   battlefield. Wall of Blossoms and Wall of Omens (both `vanilla_creature`, Defender, `{etb_self_draw: 1}`) are one class.
   Venser's +2 is NOT folded this way: its exile lasts until the end step, so colour (devotion), subtypes and P/T are
   visible mid-turn; its existing class key stays.
2. **Multiset fold (identity, `MTG_UNPRUNE=blinkorder`).** An end-step ordinal whose trigger is interchangeable with an
   earlier one (same filter, same "other", same snapshot legal set -- two Teleportation Circles) offers only options whose
   key is >= that ordinal's choice (static tier digit first, then the class key, decline last). A class with two members
   can still be taken twice; a non-commuting option (an exile/enter watcher such as Soulherder, or Channeler with its
   bounce mode open) is exempt.
3. **Channeler draw twin (identity, under `blinkfungible`).** At the LAST end-step ordinal, a blinked Aether Channeler whose
   trigger also offered a clean draw wall loses its Draw mode (the wall option reaches the same state); one ETB instance
   only (no creature-ETB doubler on the battlefield). Earlier ordinals keep Draw, because there the wall may be needed by a
   later ordinal (the first build applied it at every ordinal, which made "Channeler draws + the only wall" unreachable
   under the multiset order; fixed before any measurement).
4. **Tier prune (USER heuristic, `MTG_UNPRUNE=flickertier`)** in `DecisionProvider::EndStepBlinkOptions` (default body) and
   in `VenserPlus2Reps`: `FlickerStaticTier` from `CardDefinition::blink_value_class` -- tier 1 normal; tier 2 a creature
   with no own-benefit enter/leave (Birds' mana, Reflector Mage's opponent bounce, Thassa); tier 3 an exile-payoff
   watcher (Soulherder) or a low creature carrying counters. End step: tier 2 only when no tier-1 target is in the list
   and an exile-payoff watcher other than the target is on our side; tier 3 only when neither tier 1 nor a paying tier 2
   is there. Venser +2: only the best tier present (the +2's loyalty is its own payoff). Decline / not activating stays.
5. **Lock carve-out (`MTG_FLICKER_LOCK_CARVE=0` turns it off).** `freeturn::LockCompletedByRemoval`: a removal ETB target
   (Reflector Mage's bounce, Acidic Slime's land destroy) is lifted to tier 1, and an opposing creature is admitted to
   Aether Channeler's bounce (widths bounded by `ChannelerLockCarveWidth`), only when the removal COMPLETES the lock at the
   next check given the state now: the removal is needed and enough (1 <= opposing creatures <= ETB copies and no land
   left, or 1 <= lands <= copies and no creature), no land or MDFC in an opposing hand, and no spawn due that could appear.
   Narrow by design ("not often"); it does not see a Slime + Mage pair across two triggers of one end step, nor a token
   cleared on an earlier turn to set up a later lock.
6. **Selectors for the USER's open questions** (default OFF): `MTG_FLICKER_SLIME_LOWTIER=1` (Acidic Slime as tier 2, with
   the carve-out), `MTG_FLICKER_FRESH_WATCHER_LOW=1` (a proposed amendment, below). `MTG_FLICKER_EXEC_LOG=1` prints each
   executed end-step blink and each free-turn LOCK of the real game (not the mulligan trials).

**Flicker 40 games (seed 9001), MTG_FD_ORACLE=1, vs item 29 / perf-2 change 1 (`i29/d3`, `i29/d5`):**

| arm | d3 b20 avg | d3 units | d5 b40 avg | d5 units | lock turns / games d3, d5 |
|---|---|---|---|---|---|
| base (HEAD `825e61777`) | 6.2500 | 21.69M | 6.1750 | 43.58M | - |
| B folds 1-3 only | **6.2000** | 20.33M (-6.3%) | **6.1500** | 38.47M (-11.7%) | 27/14, 29/15 |
| C default (folds + tiers + carve) | 6.2250 | 17.76M (-18.1%) | 6.2000 | 37.56M (-13.8%) | 26/14, 26/14 |
| D = C + Slime as tier 2 | 6.3000 | 17.59M | 6.2500 | 34.94M | 21/11, 19/10 |
| E = C without the carve-out | 6.2750 | 17.45M | 6.2500 | 36.62M | 24/13, 24/13 |
| F = C + fresh-watcher amendment | **6.2000** | 17.79M (-18.0%) | **6.1750** | 37.42M (-14.1%) | 26/14, 26/14 |

All arms: 0 `[fd-diverge]`; census searched-frame 0, overflow 0, etb-choose overflow 0.
- **B vs base:** d3 one game slower (gi 36, 6 -> 7), three faster (14, 25, 37); d5 gi 36 slower, 14 / 37 faster.
- **C vs B (the tier prune + carve-out):** d3 slower gi 4, 8, 22, faster 6, 36 (+1 turn); d5 slower gi 1, 4, 8, 22, faster
  6, 36 (+2 turns), for a further -12.6% units at d3 and -2.4% at d5. Root causes (executed blinks, `MTG_FLICKER_EXEC_LOG`):
  - gi 4 and gi 22: the folds-only line blinks a FRESH Soulherder with the other Soulherder (tier 3), then Birds: three
    counters instead of two. The prune drops the fresh Soulherder while Birds (tier 2) is there. A fresh Soulherder has
    no counters to lose -> the amendment `MTG_FLICKER_FRESH_WATCHER_LOW` (below).
  - gi 8: the folds-only line has Teleportation Circle blink Reflector Mage on T4 and T5 (clearing the opponent's
    tokens), then Slime + Mage on T6 reach the lock three times. The narrow carve-out cannot see a token cleared on an
    earlier turn as lock set-up; the prune drops those blinks (no Soulherder, so no payoff).
  - gi 1: Slime stays tier 1 in both arms; C picks Channeler over Slime at T5/T6 under the budget (re-pricing).
- **Acidic Slime (USER question).** C: Slime is blinked 37 times at d3 / 35 at d5 (14 / 13 games); games that blink it
  average 6.00 vs 6.35 / 6.30 for the rest, and every Slime-blink game but one reaches the lock (14 lock games at each
  depth). Moving Slime to tier 2 (D): +3 turns at d3, +2 at d5, locks 26 -> 21 / 26 -> 19 turns. **Recommendation: keep
  Acidic Slime a normal (tier-1) target.**
- **Carve-out (USER question).** Without it (E): +2 turns at both depths (gi 6 and 36 lose a turn), locks 26 -> 24.
  In the executed end-step blinks the Reflector Mage / Slime carve-out never fired (C: all 12 Mage blinks were tier 2
  with a Soulherder payoff, `eff=2`); what pays is Aether Channeler's bounce carve-out: gi 6 (T6 Channeler + Slime, LOCK,
  win T6 instead of T7) and gi 36 (T6 end step Thassa blinks Channeler, two LOCKs, win T6 instead of T7). The main-phase
  Channeler bounce is not in the executor log, so its exact count is not measured.
- **Fresh-watcher AMENDMENT (proposal, `MTG_FLICKER_FRESH_WATCHER_LOW=1`, default OFF):** a Soulherder with no counters
  is tier 2 instead of tier 3 (blinking it loses nothing; the other Soulherder gains). It recovers gi 22 at d3 (and gi 22
  at d5): F is 6.2000 / 6.1750 -- equal to base at d5 and -2 turns at d3 -- for the same units as C. Remaining F-vs-B
  losses: gi 4 (d3, d5), 8 (d3, d5), 1 (d5); gains 6, 36. A re-run of C on the logging build reproduced C exactly
  (40/40 logs identical at both depths).

**Every slower game at `--depth 8 --budget-ms 0`** (single games, `--seed 9001+gi --game-index gi`, 1 thread, cap 4;
outputs `build/scratch/flicker/p3/d8/`): win turn (free-turn LOCKs in the game)

| gi | base | B folds only | C default | F amendment |
|---|---|---|---|---|
| 1 | T6 | T6 (2) | T6 (2) | T6 (2) |
| 4 | T6 | T6 | **T7** | **T7** |
| 8 | T6 | T6 (3) | **T7** | **T7** |
| 22 | T5 | T5 | **T6** | T5 |
| 36 | T6 | T6 (2) | T6 (2) | T6 (2) |

- **The folds (B) recover everything** (gi 36, their one slower game, is T6 in every arm at d8 b0).
- **The tier prune is LOSSY at unlimited budget** on gi 4 and gi 8 (both C and F), and on gi 22 without the amendment:
  - gi 4: the winning line's T4 end step has Soulherder A blink Soulherder B FIRST, then B blink Wall of Omens: the
    Soulherder with fewer counters is the one reset. The prune offers A only the Wall (tier 1), so that order is gone.
    "Soulherder is the worst target" holds for a lone blink; with two Soulherders the ORDER of the two exiles decides
    which one keeps its counters, which is the timing-within-the-step exception the USER's order ruling already names.
  - gi 8: the winning line has Teleportation Circle blink Reflector Mage on T4 and T5 with no Soulherder out, bouncing the
    opponent's spawned tokens, and then Slime + Mage reach the lock three times on T6. The narrow carve-out (lock must
    complete NOW) cannot see token-clearing as set-up for a later lock.
  - gi 22: fresh Soulherder blinks the other Soulherder, then Birds; fixed by the fresh-watcher amendment.
- Scenarios: 831 / 831 pass (`build/scratch/flicker/p3/scen.log`).
- Spot-check (100 games, seed 5101, d3 b20, `--ignore-play-profile`, `build/scratch/flicker/p3/spot`): **Keep Mana, Boars,
  Sea Creatures, Blood Sun, Melira Pod, Eldrazi Displacer Flicker 100/100 logs identical** to `i29/spot`; **Prevent
  Damage** (holds an affected card) 100/100 identical to the HEAD binary (`p3/spotbase`). **Flicker 6.44 -> 6.42**: faster
  gi 19, 47, 88, 91; slower gi 90 (7 -> 8) and 98 (5 -> 6). At d8 b0 (`p3/d8s`): gi 90 is T7 in every arm (recovers);
  gi 98 is T5 in base / B / F and **T6 under C** -- the fresh-Soulherder case again, fixed by the amendment.

**Gate re-measure** (one pooled batch, 8 threads, `build/scratch/flicker/gate/p3`, the `764a5d8b7` binary; the box was
heavily loaded, ~1.8x the p1 run's per-game wall): ms/game Hinata 7,499; **Flicker d5 b20 68,336 (9.11x)**, avg 6.5000
-> 6.4833, units 36.52M -> 31.68M (-13.2%); **d3 b10 30,946 (4.13x)**, avg 6.5667 -> 6.5667, units 17.31M -> 15.34M
(-11.4%). Before (p1, same manifest): 9.75x / 4.50x. Hinata's digest is unchanged (c35ca399). The gate (3x) is still far
off; the units cut is real but the mulligan-trial share (above) dominates.

**USER decisions this needs (data above; the tier prune ships ON because the USER asked for it):**
1. **Soulherder tier.** Recommend the fresh-watcher amendment (`MTG_FLICKER_FRESH_WATCHER_LOW`): it recovers gi 22 at
   every budget for no cost. gi 4 would further need "a watcher target is offered while another trigger of the same end
   step remains" (the A-then-B order), not built.
2. **Reflector Mage without Soulherder.** gi 8 shows token-clearing Mage blinks paying off two turns later via the lock.
   Options: keep the narrow carve-out (USER: "not often") and accept gi 8, or widen it to "the opponent has no land in
   hand and at most N lands", which fires more often.
3. **Acidic Slime: keep tier 1** (D costs +3 / +2 turns and 5-7 lock turns).
4. **The carve-out:** keep it (E costs +2 turns at each depth).

### Perf pass 4 (2026-12-19)

#### gi 4 amendment: watcher first (`MTG_FLICKER_WATCHER_FIRST`, default OFF; commit `ef208c5f3`)

gi 4's winning line (d8 b0, folds-only arm): T4 end step, Soulherder A (1 counter) blinks the FRESH Soulherder B first,
then B's trigger blinks Wall of Omens -- A ends on 3 counters, B on 1. The fresh-watcher amendment makes B tier 2, but a
tier-2 target is still dropped while a tier-1 target (the Wall) is in the list, so A was offered only the Wall. The new
selector: when a LATER end-step blink trigger of the same end step remains (`later_triggers > 0`, passed from the
resolver to `DecisionProvider::EndStepBlinkOptions`), a paying exile-payoff watcher target (a Soulherder, with another
watcher on our side) is offered BESIDE the tier-1 targets. Blinked first, it returns in time to count the later blink;
at the last ordinal it is not offered (it would only lose what the earlier blinks gave it). This is the USER's "if you
have multiple flickers that is where multiple even of the same type are relevant, since you can pick one and then the
other." Arm G = F (fresh-watcher) + this selector.

40 games (seed 9001), `MTG_FD_ORACLE=1`, p4a binary (`build/scratch/flicker/p4/G`):

| arm | d3 b20 avg | d3 units | d5 b40 avg | d5 units |
|---|---|---|---|---|
| base (HEAD `825e61777`) | 6.2500 | 21.69M | 6.1750 | 43.58M |
| B folds only | 6.2000 | 20.33M | 6.1500 | 38.47M |
| C default | 6.2250 | 17.76M | 6.2000 | 37.56M |
| F fresh-watcher | 6.2000 | 17.79M | 6.1750 | 37.42M |
| **G = F + watcher first** | **6.1750** | 18.18M (-16.2% vs base) | **6.1500** | 37.86M (-13.1% vs base) |

- G vs B (folds only): d3 slower gi 8, faster 6, 36 (-1 turn); d5 slower gi 1, 8, faster 6, 36 (0). gi 4 and gi 22 are
  recovered at both depths. G costs +2.2% / +1.2% units over F.
- 0 `[fd-diverge]`; census searched-frame 0, overflow 0, etb-choose overflow 0 at both depths.
- d8 b0 (`build/scratch/flicker/p4/d8`, single games, 1 thread): G wins gi 1 T6, **gi 4 T6** (C on the same binary: T7),
  gi 22 T5, gi 36 T6, gi 8 T7 (the Reflector Mage token-clearing line; G does not address it). So with G the tier prune
  loses only gi 8 at unlimited budget in this set (gi 1 at d5 b40 is T6 at d8 b0 in every arm, a budget effect).
- **USER decision:** adopt F + watcher-first (G) as the Soulherder rule? Recommended: it is the best arm on both depths
  and recovers gi 4 / 22 at every budget. gi 8 remains the Reflector Mage question (decision 2 above).

#### Where the gate cost is (perf 4 profile + census)

**Census batch** (`build/scratch/flicker/p4/cgate`, p4a binary, `MTG_TURN_CENSUS` + `_JOB`, one pooled batch, 7 threads,
seed 2002: Flicker d5 b20 30 games, Hinata d5 b30 75 games; `../ovr.py` summarises):

| | Flicker d5 b20 | Hinata d5 b30 |
|---|---|---|
| playthroughs (real games + mulligan bottom trials) | 135 for 30 games | 75 for 75 games |
| units | 10.07M | 5.93M |
| real game (last playthrough) share of units | **26.0%** (~87K units / game) | 100% (79K units / game) |
| units per decision | **11,169** | 20,181 |
| ms per unit (census-instrumented) | 0.147 | 0.120 (**1.23x**) |
| ms per game | 49.5K | 9.5K (5.2x in this run) |

So Flicker's real-game search costs about what Hinata's does (1.1x per game, 0.55x per decision); the gate's ~9x is the
pre-keep-table bottom trials (~3.5 extra full games per game) times a ~1.2x per-unit cost. Play-search cuts scale the
whole thing, but a 3x gate needs Flicker's search ~2-3x cheaper than Hinata's per game, which no cut identified here
reaches. **This is a USER question** (below): the deck cannot pass the 3x gate before its keep table exists unless the
gate is measured differently, and the standing rule forbids making the trials cheaper on their own.

**The ladder start gate is fooled by cache-answered passes** (new finding; fleet-wide; written up in
`docs/design/ladder-gate-cache-pricing.md`, not built). Over-budget decisions carry 65.3% of Flicker's units (excess over
budget 33.3%) and 72.5% of Hinata's (34.7%), i.e. both overshoot by about a third through the ordinary ladder. The
Flicker-specific shape: 73 decisions (25.9% of units, 12.9% excess; Hinata 3, 1.7%) commit a pass more than 20x the
cost of all their warm-up passes, which the per-game line cache answered for 2-15 units with no leaves, so the gate's
growth estimate admits a pass that costs 5-10x the budget. gi 32 (seed 2034) T4, `MTG_P16_TRACE`: passes 1-3 cost 2
units each, pass 4 189,870 against 18,000. Pricing cache hits at their stored computation cost in the gate only (not
the budget) is inert at unlimited budget; its upper bound here is ~26% of Flicker's units. It changes budgeted play on
every deck where it fires, so it is a USER decision (depth vs budget adherence), not a Flicker cut.

**Profile** (Profile build, perf dwarf call graph, gi 32 seed 2034 d5 b20, 1 thread, 641 s; `/tmp/flk32.cg.data` while
it lasts): diffuse. Inclusive: ApplyPlanDirectBody 30.7%, SolveWithLookahead 29.4%, SimulateEndAndStartNextTurn 16.7%
(PerformEndStepBlinks 8.2%, of which EndStepBlinkOptions 4.3% -- about half of that string keys: snprintf 0.7%,
SacReadinessBaseKey 0.4%, string/vector<string> ops ~0.8%), EnumeratePlans* 10.6%, SimulateToEnd 9.2%, CollectActions
7.4% (self 3.6%, no single hot block), TapForCost 5.5%, AppendSubdecisionAxes 5.1%, DrainPendingEtbBounces 2.1%. Self
top: CollectActions 3.6%, BuildSimKeyBase 2.6%, operator new 2.4%, ApplyPlanDirectBody 1.7%.

**Perf 4 change (exact, commit `39d8a1a1f`): lazy blink keys.** EndStepBlinkOptions builds the canonical key strings
(`okey`) only where they are read -- by the multiset fold at this ordinal, or by a later ordinal interchangeable with it
(two Teleportation Circles) -- and writes the fungible class key's hex without snprintf (byte-identical);
PerformEndStepBlinks builds its narration label only when it narrates. Validation below.

Validation of the lazy blink keys (`build/scratch/flicker/p4/chainV.sh`, binary p4b vs the `764a5d8b7` binary p3b):
- scenarios 831 / 831 pass;
- Flicker 40 games, `MTG_FD_ORACLE=1`, default arm: d3 b20 and d5 b40 **40/40 logs identical, per-game units identical**
  to `p3/C2` (17,758,504 and 37,556,203); 0 `[fd-diverge]`; census searched-frame 0, overflow 0;
- spot-check (100 games, seed 5101, d3 b20, `--ignore-play-profile`): Flicker, Keep Mana, Boars, Sea Creatures, Blood
  Sun, Melira Pod, Eldrazi Displacer Flicker, Prevent Damage **100/100 logs identical** to `p3/spot` (Flicker 6.42);
- paired single game (gi 32 seed 2034, d5 b20, 1 thread each, run concurrently, units 3,732,320 both): p4a 702.5 ->
  p4b 604.1 user-s; a second concurrent pair read gi 32 758.7 -> 679.9 and gi 2 (seed 2004, units 3,340,075 both)
  629.9 -> 723.6 (+14.9%). Three pairs sum 2,091 -> 2,008 user-s (-4.0%), but single pairs swing +-15% on this shared
  box, so the wall effect is below what they resolve; the profile puts it at ~1-2% (the strings were ~2% of samples);
- gate batch (`p4/gate`, same manifest, one pooled batch, 8 threads; loaded box): ms/game Hinata 7,590; **Flicker d5 b20
  61,754 (8.14x)**, digest d2b5bc9e and units 31,681,992 identical to perf 3; **d3 b10 29,588 (3.90x)**, digest
  ea03a154 identical. Perf 3's run read 9.11x / 4.13x under heavier load; the in-run ratio is load-confounded, the
  paired single games are the wall measurement.

**Assessed, not built:**
- **Venser +2 wall fold.** Venser was on the battlefield with BOTH Wall of Blossoms and Wall of Omens in 0 of 273 real
  main-1 turns (G d5, 40 games). Folding them for the +2 would also need colour (Thassa's blue devotion -- the walls
  carry none) and subtype (Plant) axes keyed or proven unread. Nothing to cut.
- **Per-candidate free-turn certificate.** Ceiling: the whole stand-down is -9.6% units (MTG_FREE_TURNS=0, which also
  drops the 0.30 free turns / game the deck uses). The existing certificate fails once the opponent holds no "sure land"
  (common from turn ~4). A sound extension must bound the land removals the rest of OUR turn can make (Acidic Slime
  entries x (1 + Panharmonicons), from casts -- mana-bounded, and a draw can find another Slime -- from end-step
  blinkers including ones cast this turn, and Venser's return) against the opponent's lands on the battlefield, for
  every lock-trait route in the engine (Fulminator, Kiora, Ulamog, annihilator, the Venser emblem). I found no bound
  that is both sound and cheap. Judging it per candidate after the main plan does not reach the main stand-down site
  (kill-only on the cutoff turn), whose value is in not applying the non-killing candidates at all.

**USER decisions (perf 4):**
1. **Soulherder rule:** adopt G = fresh-watcher (`MTG_FLICKER_FRESH_WATCHER_LOW`) + watcher-first
   (`MTG_FLICKER_WATCHER_FIRST`) as the tier rule? Recommended (best arm at both depths, recovers gi 4 and 22 at d8 b0,
   +1-2% units over F). Both stay default OFF until then.
2. **The 3x suite-cost gate before a keep table exists:** Flicker's real-game search is ~Hinata's (1.1x per game, 0.55x
   per decision); the ~8-9x is the pre-keep-table bottom trials. Sound play-search cuts found so far are worth percent,
   not 3x. How should Flicker enter the suite: measure the gate differently for a deck with no keep table, waive it
   (`MTG_ALLOW_UNTESTED_DECK` is the USER's), or something else?
3. **Ladder gate cache pricing** (`docs/design/ladder-gate-cache-pricing.md`): price cache-answered passes at their
   stored cost in the start gate (fleet-wide budgeted-play change, inert at unlimited budget, up to ~26% of Flicker's
   gate units, ~2% of Hinata's)? Build and A/B it, or leave it?

### Perf pass 5 (2026-12-19)

**USER ruling 2026-12-19 (verbatim):** "Search cuts cut the cost of mulligan trials so I reject that premise." The
rejected premise is perf 4's conclusion that search cuts are worth percent, not 3x, because the cost is the mulligan
bottom trials. The trials ARE full games played with the same search, so every per-playthrough search cut shrinks them
too. The gate (8.14x -> 3x) needs about a 2.7x cut in Flicker's per-playthrough search cost, measured over ALL
playthroughs (trials plus the real game). Coordinator's restatement of what follows: the mulligan POLICY and which
bottoms are tried stay untouchable; the cost of searching each trial is fair game; budget adherence that only re-prices
work (inert at unlimited budget) is a legitimate cut. Perf 4's USER decision 2 ("measure the gate differently for a deck
with no keep table / waive it") is WITHDRAWN.

#### Ladder start-gate cache pricing (`MTG_LADDER_GATE_HIT_PRICE`, default OFF; built, measured, PARKED)

Built per `docs/design/ladder-gate-cache-pricing.md`: every game-line-cache / in-window-cache entry carries its stored
computation cost (GameWorkMeter units of its node's subtree + the priced hits inside it) in a side map (`gatehit`,
TurnSolver.cpp; `sizeof(FSLineEntry)` and both byte caps unchanged); the ladder's start gate reads each pass as units +
priced hits. Gate estimate only. Per-job heurarm slots `MTG_LADDER_GATE_HIT_PRICE` and the measurement arm
`MTG_LADDER_GATE_HIT_PRICE_XDEC` (price only hits on entries an EARLIER top-level decision stored).

Batch 1 (`build/scratch/flicker/p5/b1`, binary p5b, one pooled batch, 8 threads, cap 12, `MTG_FD_ORACLE=1`, 40 games seed
9001; shared box at load ~35-40):

| arm | d3 b20 avg | d3 units | d5 b40 avg | d5 units | d5 cpu ms |
|---|---|---|---|---|---|
| off (= perf 4 C, digest-identical) | 6.2250 | 17,758,504 | 6.2000 | 37,556,203 | 5,707,305 |
| on | 6.2500 | 12,800,217 (-27.9%) | 6.2250 | 20,284,973 (-46.0%) | 4,382,973 (-23%) |
| xdec | 6.2500 (= on digest) | 12,827,709 | 6.2250 (= on digest) | 20,790,577 | 4,083,271 |

- Per game (on vs off), both depths: slower gi 9 (6 -> 7) and gi 19 (5 -> 6); faster gi 1 (7 -> 6). Units moved in 27/40
  (d3), 31/40 (d5). xdec plays the same games as on (digests equal), 3 / 11 games' units differ.
- 0 `[fd-diverge]`. One `[endstep-blink] WARNING: decision past the pin's reach (ordinal 12, width 2, seed=9007 T8)` in
  an on/xd arm (a path the off arm never reaches). The process-wide census line: searched-frame 0, etb-choose overflow 0,
  but **overflow=30,720 (must be 0)** -- the off arm alone was 0 in perf 4 (same digests), so the ON play of seed 9007
  (gi 6) reaches an end step with 12 blink ordinals, past `kEndStepBlinkMaxOrdinals`'s pin reach, and that frame takes its
  front. A pre-existing capacity limit the new play path exposes, not a defect of the pricing; it must be widened
  (or the ordinal count bounded) before the lever could ship.
- Units fall far more than CPU (-46% vs -23% at d5): the work the gate avoids is unit-dense; the rest of a game's wall
  is unmetered work (see the Venser attribution below).
- Inertness at unlimited budget (d3 b0, 6 games, seed 9001, all three arms in the same batch; plus the same check on
  the p5a binary): per-game win turns and units IDENTICAL in every game (79,215 / 270,405 / 849,483 / 90,218 / 6,341 /
  2,040,660), job digests equal.

PARKED (USER priority change to Venser): the gate re-measure (Flicker d5 b20 + d3 b10 vs Hinata d5 b30, off vs on),
and the fleet spot set (7 decks + Hinata, 100 games, held-out seed).
**d8 b0 (single games, lever ON -- inert at b0; `build/scratch/flicker/p5/d8`): gi 9 T6 (323,312 units), gi 19 T5
(94,690): both slower games recover to the off arm's budgeted turn.** Manifest
generator `build/scratch/flicker/p5/mk.py fleet off,on <out>`. The default stays OFF: a fleet-wide budgeted-play change.

**USER ruling 2026-12-19 (verbatim), priority:** "It seems like we need to start with Venser first. I don't quite get
why he is so insanely expensive as a 1-of." -> Venser's cost is the top priority; cache pricing parks after batch 1.

**USER rulings 2026-12-19 on the flicker tiers (verbatim):** "1. What is wrong with flickering Birds as long as we
generate the mana when doing so. (like bouncelands) But yes, a Soulherder with no counters is less crucial. Still better
to flicker other things if you can, though. (because the Soulherder doesn't get new counters if you flicker it) 2. Sure,
we can test (b). Also, we shouldn't hold back on flickering Reflector Mage if there are no other good targets. It is
small value, but better than something with no value. 3. Okay, let's keep it normal for the time being."
Coordinator's reading (to verify against the code): (1) end-step Birds flicker with no Soulherder = declining (sound
fold); VERIFY that a main-phase Venser +2 on Birds / a land can tap it for mana first and keep the mana (else a modelling
gap). (1b) fresh Soulherder ranks BELOW Birds-class low-value targets, above a counter-laden Soulherder: arm H = C +
watcher-first with fresh Soulherder its own tier (not arm F); check gi 22 and spot gi 98. (2) Reflector Mage above
no-value targets: offered with no tier-1 target when an opposing creature is there to bounce, no Soulherder payoff needed
(ships ON, USER-directed); Birds and Thassa still need a payoff; arm (b) = widened lock carve-out (default OFF, A/B, how
often it fires, gi 8 at d8 b0). (3) Acidic Slime stays tier 1 (no change). (4) The narrow lock carve-out stays ON.
H ships ON if no worse than C, else report.

### Perf pass 6 (2026-12-19): why Venser costs so much

**Attribution batch** (`build/scratch/flicker/p5/v1`, binary p5c = perf 5 tree with four TEMPORARY per-job levers, since
removed; one pooled batch, 6 threads, cap 12, 40 games seed 9001, `MTG_FD_ORACLE=1`, census). Arms: `nocast` (Venser is
never cast), `noplus2` (his +2 is never offered), `nosite9` (breakpoint site 9's Venser re-plan off), `precombat` (item
17's post-combat deferral off). 0 `[fd-diverge]`; census searched-frame 0, overflow 0, etb-choose overflow 0. The base
arm is digest-identical to perf 4 C.

| arm | d3 b20 avg | d3 units | d3 cpu | d5 b40 avg | d5 units | d5 cpu |
|---|---|---|---|---|---|---|
| base | 6.2250 | 17,758,504 | 1,538 s | 6.2000 | 37,556,203 | 5,241 s |
| nocast | 6.2000 | -18.6% | -33.9% | 6.1750 | -23.8% | -41.4% |
| noplus2 | 6.2000 | -16.9% | -31.9% | 6.1750 | -22.2% | -48.7% |
| nosite9 | 6.2250 (same digest) | -1.2% | +0.2% | 6.2000 (same digest) | -3.1% | (load noise) |
| precombat | 6.2250 | +4.1% | +13.9% | 6.2000 | +1.5% | (load noise) |

CPU is load-confounded (the box was shared; one game with identical units differed 17% in ms between arms), so read
units for the small arms. The one game that moves is gi 18 (7 -> 6 in both nocast and noplus2), i.e. Venser costs a
turn there as well as time.

**By Venser's location** (d5 base; "trial" = a mulligan bottom trial playthrough, "real" = the game itself):

| Venser is | real decisions / units | trial decisions / units | nocast units (all) |
|---|---|---|---|
| in library | 159 / 4.16M | 779 / 26.58M | 27.27M (-11%) |
| in hand | 22 / 0.69M | 111 / 6.05M | 1.34M (-80%) |
| on battlefield | 1 / 0.07M | 0 | 0 |

d3 has the same shape (hand 3.23M -> 0.99M, library 14.48M -> 13.46M). So: (1) almost all of his cost is in the mulligan
trials, simply because they are most of the playthroughs; (2) a decision with Venser IN HAND costs 3-5x what it would
without him; (3) even with him in the library, the lookahead's future turns that draw him cost about 10%.

**Where the time goes.** The +2, not the cast: removing only the +2 recovers nearly all of nocast's saving, and site 9
and the precombat/post-combat timing are small. Units are budget-bound per decision, so they rise only ~1.3x; the
unmetered enumeration behind them scales with the +2's target count: greedy-walk subset visits 205M vs 42M without the
+2 (4.9x), plans emitted 55.9M vs 15.5M (3.6x). A flat profile of the worst game (gi 6 = seed 9007, 1,445 s vs 230 s
without the +2, about 55% of the whole CPU difference; Venser never reaches the real game there, he is in hand in mulligan
trials) is diffuse (operator new 4%, BuildSimKeyBase 2.8%, AppendSubdecisionAxes 2.2%, CollectActionsImpl 2.2%,
GameState copy 2.1%): the cost is the NUMBER of plans, not one hot function. One trial decision emitted 4.1-4.75M plans.

**In plain terms.** Casting Venser is cheap. His +2 can target any permanent we own, and every target is a separate
option, so each plan that could end with a +2 becomes N+1 plans (N = number of distinct targets, typically 6-10 on a
Flicker board). The greedy walk and plan emission multiply the same way. Because the deck mulligans a lot and each
mulligan plays every candidate bottom as a full game, a 1-of sits in hand in many of those trial games, and in every one
the whole turn's search is widened by the +2. One card therefore costs 34% (d3) to 41% (d5) of the deck's CPU.

**A completeness defect found on the way (fixed):** `VenserPlus2Reps`' tier prune ranked every noncreature (lands, Venser
himself) as tier 1, so a tier-2/3 creature (Birds, Reflector Mage, a fresh Soulherder) was never offered while any land
was on the battlefield. Fixture `flicker_venser_plus2_birds_taps_first` (tap Birds for red, Bolt, +2 the tapped Birds,
Soulherder swings for lethal) failed on the old binary (it exiled Venser himself; T6 not T5). Now the creature tiers are
applied among creatures only (`DecisionProvider::VenserPlus2Targets`); noncreatures are always offered. Both new Birds
fixtures pass. This also VERIFIES the USER's Birds point: a main-phase +2 on Birds can tap it for mana first and keep the
mana (the tap happens before the +2 resolves; `flicker_venser_plus2_birds_mana_after_draw` covers the draw-step case).

#### Perf 6 cuts and tier arms (A/B `build/scratch/flicker/p6/ab1`, binary p6b, one pooled batch)

8 threads, cap 12, 40 games seed 9001, d3 b20 and d5 b40, `MTG_FD_ORACLE=1`: 0 `[fd-diverge]`; census searched-frame 0,
**overflow 0**, etb-choose overflow 0. Box shared (load ~38), so CPU is noisy; per-game ms on the heaviest game is the
clearer signal. Arm C = the new tree's defaults (tier fix, Mage admission ON, Venser self fold ON, arm H OFF at the time).

| arm | d3 avg | d3 units | d5 avg | d5 units | gi 6 d5 ms (heaviest) | games vs C |
|---|---|---|---|---|---|---|
| C | 6.2000 | 17,332,123 | 6.1750 | 36,599,446 | 1,471 s | |
| noself (self fold OFF) | same digest | +2.3% | same digest | +2.5% | 1,580 s | none |
| land (`MTG_VENSER_NOVALUE`) | same digest | -3.8% | same digest | -4.6% | **946 s (-36%)** | none |
| nomage (Mage admission OFF) | 6.2250 | +0.2% | 6.2000 (= perf 4/5 base digest) | +0.2% | 1,414 s | gi 8 6 -> 7 |
| H (`MTG_FLICKER_ARM_H`) | 6.1500 | +2.7% | 6.1250 | +0.2% | 1,426 s | gi 4 7 -> 6, gi 22 6 -> 5 |
| b (`MTG_FLICKER_LOCK_CARVE_WIDE`) | same digest | 0.0% | same digest | +0.2% | 1,398 s | none (lifts fired 863,667 times) |
| Hb | = H digest | +2.8% | = H digest | +0.4% | 1,310 s | = H |

- **Tier fix** (noncreatures outside the creature tiers): play-neutral on these seeds (nomage reproduces the old digest
  exactly), so its effect here is only the completeness repair the Birds fixture shows.
- **Mage admission (ships ON, USER-directed):** gi 8 one turn faster (nomage loses it).
- **Venser self fold (ships ON, sound):** same games, 2.5% fewer units, gi 6 7% faster.
- **Arm H: 2 games faster, none slower, at both depths -> now DEFAULT ON** (the USER ruling's "still better to flicker
  other things if you can"). No d8 b0 needed (no slower game).
- **Arm (b), the wide lock carve-out:** fires often, changes no game at either depth. Default OFF; USER decision.
- **Land no-value fold:** same games at both depths, units -4%, the heaviest game -36% CPU. Lossy only in the Acidic
  Slime corner (no opponent artifact/enchantment/land, a Slime entering after the +2, whose own-victim pick is a
  provisional heuristic). Default OFF; USER decision.
- `[venser-targets]` over the whole batch: 51.5M calls, 6.9 reps per call; by kind lands 54%, creatures 32%,
  other noncreatures 13%, Venser himself 2% (the self fold arm only). Width histogram peaks at 6-8.

#### Item 4: where a 2.7x per-playthrough cut could come from (perf 6 census, arm C, d5 b40, 40 games)

- Venser removed entirely buys about 1.7x CPU at d5 (perf 6 attribution above), so Venser alone cannot reach 2.7x; the
  land fold (USER proposal) adds about a third on the heaviest game.
- **The budget overrun is the other half.** Over all 1,069 decisions, units = 0.95x the summed budget, but the 121
  decisions (11%) that run past 2x their budget hold 19.8M of 36.6M units (54%) at 4.5x their budget, and 63% of the
  measured decision wall (3,432 s of 5,414 s, contended). The work in them is the lookahead's candidate passes
  (`u_la_cand` 320% of their units, nested counters, vs 215% in the in-budget decisions), i.e. the non-abortable ladder
  passes the start gate admits. Holding those decisions to about 2x their budget would remove roughly 40% of units.
  This is what the ladder start-gate cache pricing (`MTG_LADDER_GATE_HIT_PRICE`) targets: -46% units at d5 in perf 5,
  inert at unlimited budget. Its fleet A/B is the next measurement (`build/scratch/flicker/p6/fleet`).
- The rest is per-unit cost: Flicker spends about 0.12-0.15 ms per unit in the hybrid root (more in the FD fallback),
  most of it unmetered enumeration whose size scales with the Venser +2 width.

#### Cache pricing fleet + gate re-measure (perf 6; `build/scratch/flicker/p6/fleet`, binary p6c, one pooled batch)

8 threads, cap 12, `MTG_FD_ORACLE=1`: 0 `[fd-diverge]`; census searched-frame 0, **overflow 0** including the gate-ON
replay of seed 9007 gi 6 (the perf 5 overflow case) -> the pin re-layout fixes it. Fleet = 100 games, seed 81001, play
settings; gate = 60 games seed 2002 (Flicker) and 150 (Hinata).

| job | off avg | on avg | units on/off | cpu on/off | games changed |
|---|---|---|---|---|---|
| Flicker d5 b20 | 6.4833 | 6.5000 | -32.3% | -30.2% | gi 58 6 -> 7 |
| Flicker d3 b10 | 6.5667 | 6.5833 | -14.2% | -14.6% | gi 58 6 -> 7 |
| Hinata d5 b30 (gate) | 5.4200 | same digest | 0 | +0.2% | none |
| Keep Mana | 5.7800 | 5.8000 | -14.2% | -15.5% | gi 33 5 -> 6; gi 61 8 -> NO WIN |
| Prevent Damage | 5.2900 | 5.3100 | +1.6% | +2.8% | gi 38 7 -> 8; gi 94 5 -> 6 |
| Blood Sun | 5.2400 | 5.2400 | +6.7% | +23.9% | none (digest differs) |
| Eldrazi Displacer Flicker | 4.0800 | 4.0800 | +47.1% | +48.1% | none (digest differs) |
| Boars | 4.8900 | same digest | -4.6% | -4.4% | none |
| Hinata, Melira Pod, Sea Creatures | same digests | | 0 | noise | none |

Gate ratio (Flicker d5 b20 ms/game over Hinata d5 b30 ms/game, same run): off 62.9 s / 4.33 s = 14.5x; on 43.9 s =
10.1x. Verdict: NOT net <= 0 per deck (Keep Mana, Prevent Damage, Flicker each lose games; Eldrazi and Blood Sun get
MORE expensive). Default stays OFF; d8 b0 of the slower games and a root cause are owed before any proposal.

### Perf pass 7 (2026-12-20): Chancery, Channeler-draw and low-value folds; the land fold was mostly dead

Commits `91349cb58` (folds), `87f1339f0` (3 fixtures, scenarios 836/836), `2a4dc1e76` (land-fold fix). All DEFAULT ON.
1. **Azorius Chancery is a no-value Venser +2 target** (USER 2026-12-20: "Why do we want Azorius Chancery to bounce a
   land? That is a drawback in this deck."), inside `MTG_VENSER_NOVALUE` (`ChanceryNoValue`). It re-enters tapped, its
   trigger costs a land on the battlefield and replaying it costs a future land drop; nothing of ours triggers on a land
   entering or a Karoo leaving; Soulherder counts creatures only. Never better than not activating.
2. **`MTG_FLICKER_CHANNELER_DRAW_FOLD`** (sound; USER: Channeler-draw "should also be prioritized under the walls" /
   "So that would be a dominated option as well."): Channeler's draw mode is dropped at every end-step ordinal whose
   list offers an unused clean draw wall (the multiset key sorts a draw-mode Channeler after the walls, so "wall first,
   then Channeler draws" stays reachable), on a Venser +2 return when a clean draw wall was a legal +2 target, under a
   creature-ETB doubler only for the all-draw combination, and after a Bird instance (Bird+draw == draw+Bird).
3. **`MTG_FLICKER_LOWVALUE_FOLD`** (sound): the value-empty low targets (Birds; Reflector Mage with nothing to bounce)
   are ONE end-step identity class; a Reflector Mage WITH a target dominates that class; a token blinked only for a
   Soulherder counter is dominated by a clean nontoken creature of class 0/1 (same counter, keeps its body).
4. **Bug: the USER-adopted land no-value fold was mostly dead.** `OurCardsHaveLandfallWatcher` read every card with no
   definition (Flicker's Bird / Beast tokens, its undefined sideboard) as a possible landfall watcher. Venser land reps
   8.6M -> 1.0M after the fix (same games).

Targets per decision (decline excluded), d3 b20, 40 games seed 9001, one process per arm: end step mean 2.37 -> 1.72
(at most 2 targets: 51.9% -> 79.6%); Venser +2 6.89 -> 2.80 (0% -> 35.2%). Units 17.81M -> 16.62M (-6.7%), avg 6.15 both.

### Perf pass 8 (2026-12-20): Venser wall twin, Spara's Headquarters, the Channeler Bird clock

Commit `20340143f`; scenarios 837/837 (new fixture `flicker_p8_bird_clock_wall_kept`). The USER's goal (2026-12-20):
"make these decisions close to as easy for the search as they are for the human" / "we should usually have 1 option
and sometimes have 2 options" / "Because we can remove duplicate or dominated options."
1. **`MTG_VENSER_WALL_TWIN_FOLD`** (sound, DEFAULT ON; `VenserWallTwinFold`, TurnSolver.cpp). Venser's +2 offers ONE of
   two clean creatures with the same `blink_fungible_sig`, P/T and mana value (Wall of Blossoms / Wall of Omens). They
   differ only in name, colour and subtypes. The exiled one returns with the same enter behaviour, and the one left
   behind does the same things for the rest of the turn, provided nothing of ours reads a permanent's name, colour, MV,
   P/T or creature subtypes. That is checked per game over every card of ours in every zone
   (`CardDefinition::venser_twin_inert`: a reviewed key and keyword list; no enter watcher), plus equal devotion in each
   colour a card of ours reads devotion in (Thassa: blue; both walls have none). The restricted-twin rule still applies
   inside the merged class. Venser activates once a turn, so "one then the other" needs a second flicker: an end-step
   blink still offers the remaining wall (USER: "if you have multiple flickers that is where multiple even of the same
   type are relevant"). Off under `MTG_UNPRUNE=channelerbounce` (bouncing and recasting the remaining twin reads its
   colour). (Perf 4 had assessed this fold as needing colour/subtype axes; the deck guard is that proof.)
2. **`MTG_VENSER_CYCLING_LAND`** (sound, DEFAULT ON, inside the USER-adopted `MTG_VENSER_NOVALUE`): a mana-only land
   whose only keyword is Cycling (Spara's Headquarters; `CardDefinition::mana_only_land_cycling`) is a no-value +2
   target. Cycling is a hand ability, so on the battlefield the triome is a plain enters-tapped tri-land; its exile only
   removes its mana until the end step. Same Slime corner as the other lands.
3. **`MTG_FLICKER_BIRD_CLOCK`** (USER-approved restriction, DEFAULT ON; `MTG_UNPRUNE=channelerbird` restores;
   `DecisionProvider::EtbChooseTokenAdmits`). The USER, 2026-12-18: "the Bird is only useful when it helps us hit certain
   damage breakpoints. In particular when it helps speed up the visible clock."; 2026-12-19: "we should only bother if
   there is a cost to cut ... The Bird is pretty weak, overall." The cost: perf 7's widest residual end-step menu,
   {Acidic Slime, Aether Channeler (Bird only: its draw is folded under the wall), wall}, ~1.6M decisions. Rule:
   - at an END-STEP Channeler entry (a blink's or Venser's return) the Bird mode is offered only when the Birds this
     step could still make (this entry's remaining instances plus one per instance for every later blink trigger) can
     move the turn the opponent dies on the visible board: for some attack power P in [P_lo, P_hi],
     ceil(L / P) != ceil(L / (P + Birds)). L = opponent life; P = power of our non-defender creatures now (double
     strike x2); the interval widens P for the later blinks (a blink can reset +1/+1 counters, add a Soulherder counter,
     or make an LTB token). A clock longer than 10 more turns counts as no clock. Never empties the mode list.
   - an end-step blink TARGET that is a Channeler whose draw is folded under a wall at that ordinal, whose Bird cannot
     move the clock, and whose bounce is not admissible is dropped: the wall's blink gives the same exile counter and the
     same card, so the wall dominates. Once the wall is used, a later ordinal still offers the Channeler.
   - a MAIN-PHASE cast keeps both modes (the board can still change this turn).
   Acidic Slime stays a normal target (USER: "let's keep it normal for the time being").

#### Perf 8 A/B (`build/scratch/flicker/p8/ab`, binary p8 = `20340143f`, one pooled batch, 800 games)

8 threads, cap 12, 40 games seed 9001, `MTG_FD_ORACLE=1`: **0 `[fd-diverge]`; census searched-frame 0, overflow 0,
etb-choose overflow 0.** C = every fold ON. Each other arm turns one fold (or a group) OFF; "units vs C" is what that
fold saves when ON. CPU is load-confounded (the box is shared); read units.

| arm (OFF) | d3 b20 avg | d3 units vs C | d5 b40 avg | d5 units vs C | games vs C |
|---|---|---|---|---|---|
| C (all ON) | 6.2000 | 16,513,759 | 6.2000 | 29,388,703 | |
| pre (all perf 7+8 folds OFF) | 6.1500 | +7.8% | 6.1250 | +24.8% | faster: gi 14, 37 (d3); 14, 34, 37 (d5) |
| p7 (perf 8 folds OFF) | 6.1500 | +0.6% | 6.1250 | +2.0% | same as pre |
| nonov (`MTG_VENSER_NOVALUE`) | 6.2000 | +10.1% | 6.2000 | +16.3% | none |
| notwin (Channeler draw fold) | 6.1750 | -4.0% | 6.1250 | +3.5% | d3 gi 9 SLOWER off (6->7); faster as pre |
| nolow (low-value fold) | 6.2000 | +1.2% | 6.2000 | +1.8% | none |
| notok (token fold) | 6.2000 | +0.0% | 6.2000 | +0.0% | none (inert here) |
| nowt (Venser wall twin) | 6.2000 | +0.5% | 6.2000 | +0.6% | none |
| nocyc (Spara's HQ) | 6.2000 | +0.4% | 6.2000 | +4.4% | none |
| nobird (Bird clock) | 6.1500 | -0.0% | 6.1250 | **-2.9%** | faster: gi 14, 37 (d3); 14, 34, 37 (d5) |

- Every sound fold changes no game (nonov, nolow, notok, nowt, nocyc) except the Channeler draw fold, whose OFF arm
  loses gi 9 at d3 and mixes units (-4.0% d3, +3.5% d5). Together the perf 7 + 8 folds save 7.8% (d3) and 24.8% (d5)
  of units; the land / Chancery no-value fold is most of it (10-16%), Spara's HQ adds 4.4% at d5.
- **The Bird clock restriction as first built made 3 games slower and saved nothing** (d5 units -2.9% with it OFF).
  All three recover with it OFF (gi 34/37 with units identical to p7, so it is the only difference). d8 b0 (binary
  p8b): gi 34 C 6 vs OFF 5, gi 37 C 7 vs OFF 6 -- LOSSY at unlimited budget. ROOT CAUSE: the end-step TARGET test
  priced P before the Channeler's own exile, so the +1 counter that blink gives Soulherder was missing. gi 34 T4 end
  step (L = 11, P = 9 before the counter, 10 after): ceil(11/9) = ceil(11/10) = 2, so "+Bird" (11 power = lethal T5) was
  ruled out and the search, seeing those futures, drew instead of making the T2 Bird. gi 37 the same at T5 (L = 11).
  FIX (`65b9fa5ee`): widen P for the current blink (later_blinks + 1). Fixture
  `flicker_p8_bird_clock_counts_soulherder_counter`: T7 on the old predicate, T6 now. Re-measured below.

#### Perf 8 re-measure after the Bird fix (`build/scratch/flicker/p8/ab2`, binary p8c = `65b9fa5ee`, one pooled batch)

Same settings; 0 `[fd-diverge]`; census searched-frame 0, overflow 0, etb-choose overflow 0. C2 = every fold ON
(including `MTG_FLICKER_BIRD_CLOCK_VENSER`).

| arm | d3 b20 avg | d3 units | d5 b40 avg | d5 units |
|---|---|---|---|---|
| C2 | 6.1500 | 16,327,876 | 6.1250 | 27,865,052 |
| nobird (Bird clock OFF, so the Venser half too) | 6.1500 | +1.1% | 6.1250 | +2.4% |
| nobv (Venser half OFF) | same digest | +0.0% | same digest | +0.0% |

- C2 against perf 7's C (`ab` p7 arm): **no game slower or faster at either depth**; units -1.7% (d3), -7.1% (d5).
  Against all perf 7 + 8 folds OFF (`ab` pre): units -8.3% (d3), -24.0% (d5), same avg at d5 (6.1250) and at d3 (6.1500).
- The fixed Bird restriction now saves units (1.1% / 2.4%) and changes no game. d8 b0 (in the same batch): gi 14 6,
  gi 34 5, gi 37 6 -- all three recover to the unrestricted result.
- The Venser half fires rarely on these seeds (+0.0%); it is what removes Channeler from the {Slime, Channeler, wall}
  +2 lists when the Bird cannot matter.
- **Azorius Chancery:** no game in either A/B moved when the no-value fold (which now drops Chancery) was OFF, so no
  game here was faster for flickering Chancery.

#### Targets per decision after perf 8 (`build/scratch/flicker/p8/hafter2`, binary p8c, d3 b20, 40 games, own process)

Decline excluded. 0 `[fd-diverge]`, searched-frame 0, overflow 0. avg 6.1500, units 16,327,876.

| menu | perf 7 before (all folds OFF) | perf 7 after | perf 8 after |
|---|---|---|---|
| end-step blink ordinal: mean / at most 2 | 2.37 / 51.9% | 1.72 / 79.6% | **1.47 / 90.0%** |
| Venser +2: mean / at most 2 | 6.89 / 0.0% | 2.80 / 35.2% | **1.93 / 86.5%** |

End step 0:846K 1:7.08M 2:4.51M 3:1.28M 4:100K 5:953. Venser 0:16K 1:335K 2:1.23M 3:246K 4:64 (lands 0).

**Residual lists with more than 2 targets, and why none is dominated:**
- end step {Acidic Slime, Aether Channeler, wall} (338K): the Bird CAN move the visible clock here (the restriction
  admitted it), so three different kinds of value: a land destroy (lock progress), a Bird that changes the kill turn,
  a card.
- end step {Acidic Slime, Soulherder(ctr), wall} (163K) and {Soulherder(ctr), Soulherder(ctr), wall} (112K): arm H's
  watcher-first (USER-ruled, ON) offers a counter-laden Soulherder at an earlier ordinal so it sees the later exiles; two
  Soulherders with different counter counts are not identical.
- end step {Acidic Slime, Aether Channeler, Soulherder(ctr)} (131K): no wall, so Channeler's draw is not folded (draw
  and Bird are both live).
- Venser {Acidic Slime, Aether Channeler, wall} (217K): the Bird can move the clock judged with the rest-of-turn slack.
- end step {Acidic Slime, Thragtusk, wall} (61K): land destroy vs 5 life + a 3/3 Beast vs a card.
Acidic Slime is in most of them; the USER ruled it a normal target ("let's keep it normal for the time being").

#### Cache pricing (`MTG_LADDER_GATE_HIT_PRICE`): the six slower games and the two cost rises (perf 8)

Single games on the fleet's own binary p6c (`build/scratch/flicker/p8/cp`, 1 thread each, cap 4; every budgeted
ON/OFF pair reproduces the fleet's units). `MTG_P16_TRACE` gives each decision's passes.

| game | OFF | ON | d8 b0 | first divergent decision |
|---|---|---|---|---|
| Flicker gi 58 (seed 2060) d3 b10 | 6 | 7 | **6** | T2 main 1 |
| Flicker gi 58 d5 b20 | 6 | 7 | **6** | T2 main 1 (same) |
| Keep Mana gi 33 | 5 | 6 | **5** | T1 main 1 |
| Keep Mana gi 61 | 8 | no win | **8** | T2 main 1 |
| Prevent Damage gi 38 | 7 | 8 | **7** | T2 main 1 |
| Prevent Damage gi 94 | 5 | 6 | **5** | T1 main 1 |

**All six recover at d8 b0** (pricing is inert there). **One root cause for all six:** the priced gate refuses the
deep pass that OFF admitted, and that over-budget pass was the one that found the faster line. Flicker gi 58 T2 (limit
9,000): OFF runs H1 19 and H2 19 units (both answered by the line cache), then H3 for 22,013 (2.4x the limit) and finds
win turn 6. ON prices H2 at its stored cost (g2 = 4,804), projects H3 over budget, commits depth 2 (win 7) and plays
only a land. Keep Mana gi 33 T1: OFF's H5 costs 53,004 (2.9x the 18,000 limit) and finds turn 5; ON (g4 = 1,416)
refuses it. Prevent Damage gi 94 T1: OFF's H4 costs 94,021 (5.2x); ON (g3 = 2,626) refuses it and commits depth 1.
So this is the budget-adherence trade the pricing makes by design, not a defect: the lost games are exactly the
decisions where a 2-5x overrun paid. That is a USER decision (depth vs budget adherence).

**Eldrazi Displacer Flicker (+47% units) is ONE decision, and it IS a defect.** gi 50 (seed 81051) carries +401K of the
deck's +507K. Its T2 decision: OFF 45,881 units, ON 450,205 (25x the 18,000 limit). OFF: leafless probes P1 56, P2 56
(cache-answered), P3 17,888, then the FIT pass at depth 1 (F1 27,881). ON: the priced gate (g2 = 5,609) refuses P3, so
the FIT walk (`TurnSolver.cpp`, the `dpass` loop over `g_probe_cost` / `g_probe_leaves`) has only the cache-answered
d1/d2 probe records, whose cost and leaf counts are near zero, estimates depth 2 as affordable and runs F2: 450,093
units, overrun at the 25x proportional ceiling, rolled back. **The pricing fixed the ladder start gate but not the FIT
walk's estimates, which are fooled by the same cache-answered passes.** Fix to propose: price the FIT walk's probe
records the same way (stored computation cost), or admit a FIT depth only above a depth with a measured, non-cache
probe. **Blood Sun (+7%)**: gi 57 (seed 81058) carries +2.59M of the deck's +2.31M (the other games net negative).
ON plays 243 decisions against OFF's 169 (the game diverges into more playthroughs; same win turn 6), and 5 of them run
over 100K units (15-25x the 18,000 limit; OFF has none). Their units are in the lookahead's CANDIDATE passes
(u_la_cand 1.62M vs 0.37M), not in the hybrid ladder the pricing changes (the hybrid passes sum to 1.09M ON vs 1.67M
OFF). Not root-caused further (no per-pass trace exists for the lookahead candidate passes); likely the same family as
Eldrazi (an estimate fed by cache-answered work), OPEN.

**Gate ratio 14.5x vs 8.14x: load, not a regression.** Hinata's gate job has the SAME digest and units in both runs
(c35ca399, 10,070,460), yet ms/game fell 7.59 s -> 4.33 s (cpu 1,118,827 -> 649,113 ms: the thread-CPU clock inflates
under SMT contention too). Flicker d5 b20 units fell 2.3% (31.68M -> 30.97M, perf 5/6 play changes) while its ms/game
rose 3%. The units ratio is steady: 7.9x (perf 4) and 7.7x (fleet). The ms ratio swings with whatever shares the box
with the Hinata games; the fleet pool ran Blood Sun, Eldrazi and the 9007 overflow replay at the same time. The "arms"
are not the cause (Flicker's gate jobs carry no trial-changing flags).

### Perf pass 9 (2026-12-20): Acidic Slime no-target fold, priced FIT records, Blood Sun cause, quality-neutral pricing arms

Commits `6fedd1eb5` (Slime fold + FIT priced records + fixture), `a89f4903b`, `7af0627ae` (recovery arms). Scenarios
840/840 on every binary (new fixture `flicker_p9_slime_notarget_birds_dominate`: FAILS on p8c, which blinks the Slime
and destroys our own Forest; passes after).

**1. `MTG_FLICKER_SLIME_FOLD` (SOUND, DEFAULT ON; `MTG_UNPRUNE=flickertier` restores).** The USER keeps Acidic Slime a
NORMAL flicker target ("let's keep it normal for the time being"); this fold touches only the case where its land
destroy cannot be value. The argument: if the opponent controls NO artifact, enchantment or land when we blink at our
end step, it cannot gain one before the trigger resolves (it plays lands on its own turn, and nothing of ours gives it
one), so the returning Slime's MANDATORY trigger (CR 603.3d) must take one of OUR artifacts, enchantments or lands. Then
the blink is either a NO-OP (kind 1: no legal target, or every pick the resolver itself makes -- Panharmonicon instances
included -- is an own indestructible permanent such as Thassa) or a PURE LOSS (kind 2: a pick destroys one of our
mana-only lands or a Karoo; nothing of ours fires on a noncreature leaving, and the deck reads nothing of its graveyard,
`deck_gy_readers == GyR_None`). In both kinds the blink's only gain is one exile-watcher counter (Soulherder), which is
exactly Birds' value, so:
- the provider gives such a Slime Birds' LOW tier (`FlickerTargetTier`; the USER's tier rule then decides when a low
  target is offered);
- (a) with no exile watcher of ours other than it, the blink is never better than DECLINING (always offered): dropped;
- (b) kind 2 at the LAST blink ordinal, beside a clean never-worse creature target (same counter, no land lost): dropped;
- (c) kind 1 at the last ordinal is the value-empty class "~G" under another name: a "~G" option beside it is dropped.
Requires a clean Slime (no counters, nothing attached, not a token/animated) and no ENTER watcher on the board.

Targets per decision, d3 b20, 40 games, own process (`build/scratch/flicker/p9/hafter`; decline excluded):

| menu | perf 8 after | perf 9 after |
|---|---|---|
| end-step blink ordinal: mean / at most 2 | 1.47 / 90.0% | **1.35 / 94.4%** |
| Venser +2: mean / at most 2 | 1.93 / 86.5% | **1.77 / 95.0%** |

End step 0:750K 1:7.97M 2:3.86M 3:686K 4:55K 5:68 (3-target ordinals 1.28M -> 686K). Venser 0:17K 1:458K 2:1.18M
3:87K 4:0 (3-target lists 246K -> 87K). Same avg (6.1500); units 16,327,876 -> 15,976,116 (-2.2%).
Pooled A/B (batch `build/scratch/flicker/p9/b2`, binary p9c, 40 games seed 9001, fold ON vs `MTG_FLICKER_SLIME_FOLD=0`):
d5 b40 6.1250 both, units 27,590,174 vs 27,865,052 (-1.0%); d3 b20 6.1500 both, 15,976,116 vs 16,327,876 (-2.2%).
**No game slower or faster at either depth** (22 games' units moved at each), so no d8 b0 run is owed.

**2. FIT walk priced records (behind `MTG_LADDER_GATE_HIT_PRICE`, which stays OFF).** Perf 8 found the Eldrazi gi 50 T2
defect: the priced gate refused P3, so the FIT walk had only the cache-answered d1/d2 probe records (cost 56, 0 leaves),
estimated depth 2 as affordable, ran F2 for 450,093 units (25x the limit) and rolled it back. Fix: a probe pass's record
now carries the stored cost AND stored leaf count of the cache hits inside it (`gatehit::Cost::leaves`,
`gatehit::t_leaf_sum`), so `g_probe_cost[d] + R x g_probe_leaves[d]` prices a cache-answered depth as what it cost to
compute. Eldrazi gi 50 T2 with the fix: d2 = 1,274,326 (c 5,665, l 3,968), F2 refused, F1 runs for 28,671 units; the
game costs 73,904 units (perf 8 ON: 450K for that one decision) and still wins turn 6. Inert when the lever is off.

**Blood Sun gi 57 (seed 81058), the +2.59M cost rise: ROOT CAUSE.** Trace run `build/scratch/flicker/p9/bs` (binary p6c,
pricing ON, `MTG_FD_TRACE` + `MTG_P16_TRACE`; units 4,522,045 = the fleet's). Matching the census rows by state key:
ON spends 3.19M units on the 152 states both arms reach, OFF 1.72M on the same states, so it is not only the game
diverging. Each of the five >100K decisions is a PAIR of census rows: a hybrid root (root 2) that costs 2 - 4,346
units, then a **SolveWithLookahead root (root 1) on the same state** that costs 269K - 450K (15-25x the 18,000 limit;
u_la_cand, i.e. its candidate loop's rollouts, 13 aborted passes). The second row is AIEngine's no-line FALLBACK
(`[fd] T1 pre=1 FALLBACK lookahead`, AIEngine.cpp "No committed play for this phase ... Rank this turn with the SAME
full lookahead baseline uses -- on a FRESH budget"): when the hybrid's line has no phases (no win found, even by the
greedy tail), the turn is re-solved by the full lookahead.
- T1 (skey 3498...): OFF H1-H5 = 177 / 316 / 716 / 2,901 / **1,613**, H5 finds win turn 6, line committed, 5,723 units.
  ON H1-H4 = 177 / 316 / 762 / 3,091 with g4 = 1,694 priced hits, so the gate reads c4 = 4,785 against c3 = 762 and
  projects H5 at ~30K > what is left: refused. The line has no phases (win 9 = none) -> FALLBACK -> 269,433 units.
- T2 (skey 5279...): OFF H1-H5 = 10 / 10 / 10 / 10 / 544 (the T1 decision's deeper search answers them), win 6, 584
  units. ON H1 10, H2 10 + g2 751 priced: c2 = 761 against c1 = 10 is a "76x growth", so H3 is projected at ~58K and
  refused. Its real cost was 10 units. FALLBACK -> 275,200 units.
- T3 (skey 1000...): OFF H5 = 41,784 (a real expensive pass, 2.3x the limit) finds the win; ON refuses it; FALLBACK ->
  450,005 units.
So the priced gate saves the 2-40K pass and buys a 270-450K fallback. Two defects of the pricing, both fleet-wide:
(1) the growth ratio prices pass k's cache hits but the NEXT pass is very often answered by the same game-line cache
too (OFF's T2 passes H3-H5 cost 10 / 10 / 544), so a priced c_k / c_{k-1} invents a 76x growth; (2) the gate does not
price what refusing costs: with no line yet, a refusal means the no-line fallback, a full lookahead on a fresh budget
that this deck runs to its overrun ceiling. The Eldrazi FIT case is the same family (an estimate fed by cache-answered
passes). Built as the `gate_hit_nowin` arm (below): when the start gate would refuse while the incumbent line has no win, it
uses the unpriced estimate. In batch 2 it takes Blood Sun from +6.7% (on) to -1.7% vs off with every game's turn
unchanged. (Not built: an estimate of max(raw growth, priced level) instead of priced level x priced growth.)


**4. Cache pricing: the quality-neutral arms (USER 2026-12-20: keep it OFF unless a version is quality neutral).**
Commit `7af0627ae`, per-job manifest keys (ValueArm), all inert unless `MTG_LADDER_GATE_HIT_PRICE` is on:
`gate_hit_nowin` (while the incumbent line has no win, the start gate uses the unpriced estimate, so a priced refusal
never strands the decision on the no-line fallback: the Blood Sun cause) and `gate_hit_mult` M (the priced gate and the
priced FIT walk admit up to M x alpha x remaining). Batch 2 (`build/scratch/flicker/p9/b2`, binary p9c, one pooled
batch, 6 threads, 5,529 games, 3 h 2 min; 0 `[fd-diverge]`, overflow 0; held-out seeds: fleet 81001 x 100, Flicker
gate seeds 2002 x 60, Hinata 2002 x 150). Units vs off; "slower / faster" = games whose win turn moved:

| job | off avg / units | on | nw | nwm2 | nwm4 |
|---|---|---|---|---|---|
| Flicker d5b20 | 6.4833 / 29.44M | -38.6%, slower 33,58 / faster - | -29.3%, slower 33,58 / faster - | -20.0%, slower 33,58 / faster - | -14.5%, slower 58 / faster - |
| Flicker d3b10 | 6.5333 / 13.50M | -17.1%, slower 33,58 / faster - | -14.8%, slower 33,58 / faster - | +5.8%, slower 33,58 / faster 13,35 | +19.5%, slower 33,58 / faster 13,47,35 |
| KeepMana | 5.7800 / 2.03M | -14.2%, slower 33,61 / faster - | -14.2%, slower 33,61 / faster - | -6.5%, slower - / faster 26,17 | +6.9%, slower - / faster 26,17 |
| PreventDamage | 5.2900 / 3.07M | +1.6%, slower 38,94 / faster - | +1.6%, slower 38,94 / faster - | +14.8%, slower 38 / faster 59 | +18.6%, slower - / faster 59 |
| BloodSun | 5.2400 / 34.38M | +6.7%, slower - / faster - | -1.7%, slower - / faster - | +4.1%, slower - / faster 40,95 | +7.3%, slower - / faster 40,72,95 |
| EldraziDisplacerFlicker | 4.0800 / 1.08M | +7.8%, slower - / faster - | -0.9%, slower - / faster - | -0.4%, slower - / faster - | +1.4%, slower - / faster - |
| Boars | 4.8900 / 0.72M | -4.6%, slower - / faster - | -4.6%, slower - / faster - | -0.2%, slower - / faster - | +4.2%, slower - / faster - |
| SeaCreatures | 5.4500 / 1.03M | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - |
| MeliraPod | 4.4600 / 8.70M | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - |
| Hinata | 5.5800 / 7.94M | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - |
| Hinata d5b30 | 5.4200 / 10.07M | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - | +0.0%, slower - / faster - |

- **No arm is quality neutral.** `on` and `nw` lose the same games as perf 8 (Flicker gi 33 and gi 58 at both shapes,
  Keep Mana 33 / 61, Prevent Damage 38 / 94). Raising M recovers Keep Mana and Prevent Damage 94 (and finds faster
  games in Keep Mana, Blood Sun and Prevent Damage) but at M = 4 still loses Flicker gi 58 at both shapes and gi 33 at
  d3 b10, while costing MORE units than off on six of the eleven rows. The reason: the mult arm makes the priced gate
  more PERMISSIVE than off where the priced growth ratio is smaller than the raw one (a cache-answered pass k-1 priced
  high), so it admits passes off refuses. That is "more budget", not neutrality.
- `nw` alone is a clean improvement over `on` (never worse, Blood Sun +6.7% -> -1.7%, Eldrazi +7.8% -> -0.9%) and
  changes no game against `on`.
- Inert checks: Hinata, Melira Pod and Sea Creatures byte-identical in every arm; Flicker d3 b0 (6 games) identical
  in off / on / nwm4 (pricing is inert at an unlimited budget).
- Next arm (batch 3): `gate_hit_refuse_only` -- the price may only REFUSE a pass off admits (admitted = off's test AND
  priced <= M x alpha x remaining, or the nowin case), so M -> infinity IS off and every M is cheaper than off by
  construction; swept at M = 2, 4, 8.

**5. The gate path: where Flicker's units go (batch 2 census, `MTG_TURN_CENSUS`, profile absent, off arm).**

| job | units / game | vs Hinata (units) | ms / game (contended) | vs Hinata (ms) | decisions / game | units / decision |
|---|---|---|---|---|---|---|
| Hinata d5 b30 (150 games) | 67,136 | 1.00x | 8.64 s | 1.00x | 3.6 | 18,512 |
| Flicker d5 b20 (60 games) | 490,749 | **7.31x** | 37.30 s | 4.32x | 37.6 | 13,040 |
| Flicker d3 b10 (60 games) | 225,054 | 3.35x | 26.06 s | 3.02x | 41.6 | 5,406 |

- **Flicker's REAL game costs about what Hinata's does.** Real-game decisions (census `probe` 0): 74,587 units/game at
  d5 b20, **1.11x Hinata**. A Flicker decision is cheaper than a Hinata one (13,040 vs 18,512 units).
- **85% of the units are mulligan BOTTOM TRIALS** (`probe` 1): 416,163 units/game. With no keep table, every mulligan
  scores each legal bottom by playing it out as a full game at play settings. 27 of the 60 games mulligan, and those
  play ~12.8 trial games each (346 trial playthroughs; ~72K units per trial, a real game's cost). Hinata ships a keep
  table, so it plays no trials. The trial machinery already has its sound cuts on (`MTG_BOTTOM_TURN_CUT`,
  `MTG_BOTTOM_NAME_DEDUPE`, the preference-order strict stop).
- Over-budget decisions: 18.7% of decisions run past their budget and hold 68.5% of the units; the excess over budget is
  42.7% of all units (Hinata: 24.3% / 68.8% / 33.4%). This is the overrun the cache pricing targets, and section 4
  shows no quality-neutral way to remove it yet.
- By card in hand (a decision can count under several): Teleportation Circle 55%, Reflector Mage 43%, Aether
  Channeler 43%, Panharmonicon 42%, Soulherder 38%, Acidic Slime 31%. No single card dominates; nothing here is a
  branching defect of the kind perf 3-9 removed (end-step and Venser menus are now 1-2 options 94-95% of the time).
- **What it means for the gate:** a sound in-search cut applies equally to trials and the real game. Reaching 3x at
  d5 b20 needs 490,749 -> 201,408 units/game, a 2.4x cut of ALL search, from a deck whose real game is already ~Hinata's
  cost per game. No remaining sound cut is that size. The gap is the absent keep table, and mulligan / keep policy is
  off limits for the gate (USER rule). This is a question for the USER (see "Open USER decisions").

**6. End-step blink TIER ORDER (`MTG_FLICKER_TIER_ORDER`, per-job heurarm, DEFAULT ON; commit `e052a8722`).** USER
2026-12-20 on deferral item 8, verbatim: "3C: 8. It should be searched and then pruned as we have been working on."
Before: the engine ordered each ordinal's list clean nontokens by MANA VALUE descending, then decline, then tokens /
counters / attachments, and the provider only filtered (it never reordered), so MV still decided the in-window branch
order and the beyond-horizon playout front (a pin of -1 takes opts[0]). Now `DecisionProvider::EndStepBlinkOptions`
reorders first (`FlickerTierOrder`): FlickerTargetTier ascending; within a tier an own-benefit enter with no mode
(class 0: a wall, Thragtusk) before a modal enter (Aether Channeler) before a land / artifact / enchantment destroy
(Acidic Slime) before the rest; battlefield order breaks ties. Decline keeps its place (after every clean permanent,
before tokens / counters / attachments). Order only: no option is dropped, and no fold reads list positions (the
multiset fold and the Slime / low-value folds key on membership and the canonical okey). Scenarios 840/840.
**Measured (perf 10, batch `build/scratch/flicker/p10/b4`, binary p10a = `fbd72b5e2`, one pooled batch, 6 threads; C =
this order, notier = the old mana-value order; train seeds 9001 x 40, held-out 2002 x 60).** THE TIER ORDER IS WORSE
at every shape: d5 b40 6.2750 vs 6.1250 (+19.5% units; slower gi 7, 10, 14, 21, 23, 34, 37; faster gi 1), d3 b20
6.3750 vs 6.1500 (+11.7%; 10 slower, 1 faster), held-out d5 b20 6.5667 vs 6.4833 (+9.2%; slower gi 1, 13, 35, 46,
58), held-out d3 b20 6.5667 vs 6.4833 (+10.4%; the same five). Root cause and the amended orders: "Perf pass 10" below.

### Perf pass 10 (2026-12-20): tier-order root cause + amended orders, the searched-frame source, refuse-only pricing arms, the gate's trial structure

Commit `fbd72b5e2` (amendment candidates `MTG_FLICKER_TIER_MV` / `MTG_FLICKER_TIER_LOCK`, both per-job heurarm, DEFAULT
OFF; the SEARCHED-FRAME census line now names job / gi / trial). Scenarios 840/840. Batch 4
(`build/scratch/flicker/p10/b4`, binary p10a, one pooled batch, 6 threads, 1,379 games) carries every number below
unless named otherwise; its C and notier arms reproduce batch 3's digests (the cherry-picked Panharmonicon / Channeler
rules fixes are play-neutral here).

**1. Tier order (USER item 8) -- ROOT CAUSE.** Single games, d5 b40, `MTG_FLICKER_EXEC_LOG=1` + `MTG_FD_TRACE=1`
(`build/scratch/flicker/p9/to/`), both reproduce (C 6, notier 5):
- seed 9024 gi 23: both arms play T1 the same; the T2 search diverges. Notier finds a win-5 line whose end steps
  blink (Soulherder) Wall at T4, then **Acidic Slime at T5 -- destroying the opponent's land completes the free-turn
  LOCK** -- then Thragtusk (LOCK again). The tier arm's T2 search returns win 6 and casts Reflector Mage instead.
- seed 9035 gi 34: the T2 searches diverge on Aether Channeler's cast mode: notier makes the **Bird** (win-5 line:
  the Bird attacks from T3 and Soulherder re-blinks the Channeler at T3 and T4 end steps), the tier arm draws (win 6).
- Mechanism: the beyond-horizon playout takes each end-step ordinal's FRONT (a pin of -1 takes opts[0]). Perf 9's
  within-tier sub-order (own-benefit class 0 -> modal -> land destroy) put the draw walls ahead of (1) a Slime whose
  enter destroys an OPPONENT land (lock progress, which `MTG_FREE_TURNS` turns into free turns) and (2) a Channeler
  (whose Bird is clock). The mana-value order happened to put Thragtusk (5), Slime (4), Channeler (3) before the
  walls (2). So the playouts behind every in-window line stopped making lock progress and stopped making Birds, the
  leaves under-valued exactly the lines that win a turn earlier, and the search chose slower lines. The TIERS are
  not the problem (the prune already drops a low tier when a tier-1 target exists); the SUB-ORDER within tier 1 is.
- Amended orders (the tiers still decide first, every option stays a searched rank):
  `mv` = within a tier, mana value descending (the engine's old order); `lock` = Slime with an opponent land first,
  then Channeler, then the own-benefit class 0 (walls, Thragtusk), then the rest.

| shape (seeds) | notier (MV) | C (committed tier) | mv (tiers + MV) | lock |
|---|---|---|---|---|
| d5 b40 (9001 x 40) | 6.1250 / 27.59M | 6.2750 / +19.5%; slower 7,10,14,21,23,34,37, faster 1 | **6.1250 / +0.4%; 0 slower, 0 faster** | 6.1250 / -0.1%; 0 / 0 |
| d3 b20 (9001 x 40) | 6.1500 / 15.98M | 6.3750 / +11.7%; 10 slower, faster 1 | 6.1750 / -0.8%; slower 4 (6->7) | 6.1750 / -0.2%; slower 4 |
| d5 b20 held-out (2002 x 60) | 6.4833 / 29.44M | 6.5667 / +9.2%; slower 1,13,35,46,58 | **6.4833 / +0.6%; 0 / 0** | 6.5000 / +1.6%; slower 13 |
| d3 b20 held-out (2002 x 60) | 6.4833 / 23.12M | 6.5667 / +10.4%; slower 1,13,35,46,58 | **6.4833 / +0.0%; 0 / 0** | 6.5000 / +1.5%; slower 13 |

`mv` recovers the regression on every shape (one game, d3 b20 gi 4, a turn slower than MV order; vs the COMMITTED
order it is 0 slower and 23 faster across the four shapes) at the MV order's cost. `lock` is close but loses gi 13 on
both held-out shapes. **USER DECISION (surfaced, not taken):** the committed tier order stays ON until the USER
answers; the recommendation is `mv` (keep the USER's dominance tiers, order within a tier by mana value), which is
"searched then pruned" with the playout front the old order had.

**2. searched-frame=216 (batch 2): FOUND.** With `MTG_ENDSTEP_BLINK_STATS=2` batch 4 printed 150 SEARCHED-FRAME lines,
ALL from one job: `sf_ovf9007_on` = Flicker seed 9007 game_index 6, d5 b40, **`MTG_LADDER_GATE_HIT_PRICE` ON**,
inside a mulligan BOTTOM TRIAL (trial=1), turn 8, width 2, rollout nest 3-4, rollout turn depth 1 (so not the
permitted playout). Batch 2's `ovf9007_on` is the same game. Every other batch-2-only job (Slime-fold-off arms,
priced d5 b20 / d3 b10 arms, b0 games) reads 0, and no unpriced run has ever read >0, so the hole is on a path the
priced gate opens (pricing is OFF by default). The pricing is OFF, but a searched decision taking its front is a
no-greedy defect wherever it lives, so it is being fixed: the census line now prints the caller chain at
`MTG_ENDSTEP_BLINK_STATS=3` (uncommitted at the handoff, TurnSolver.cpp blinkcensus), and the single-game repro is
`build/scratch/flicker/p10/sfrepro.sh` (logs/flicker/perf11-handoff.md has the next steps). The priced d5 b20 and d3 b10
arms (on / nw / nwm2 / nwm4) and both Slime-fold-off arms read 0 in batch 4.

**3. Cache pricing refuse-only arms (batch 3, binary p9d, tier order C; vs off; held-out seeds).** No arm is quality
neutral on Flicker:

| job | off avg / units | r2 | r4 | r8 |
|---|---|---|---|---|
| Flicker d5b20 | 6.5667 / 32.15M | -25.9%, slower 23 (7->8), 24 (6->7), 33 (7->8) | -24.7%, slower 23, 33 | **-21.8%, slower 23 (7->8)** |
| Flicker d3b10 | 6.6167 / 15.21M | -15.5%, slower 21, 23, 24 | -15.2%, slower 21, 23, 24 | -14.2%, slower 23 (7->8) |
| KeepMana | 5.7800 / 2.03M | -9.9%, 0 / 0 | -5.4%, 0 / 0 | -2.1% (same digest) |
| PreventDamage | 5.2900 / 3.07M | +1.3%, slower 38 (7->8) | -3.4%, 0 / 0 | +1.2%, 0 / 0 |
| BloodSun | 5.2400 / 34.38M | -1.7%, 0 / 0 | -1.7%, 0 / 0 | -1.6%, 0 / 0 |
| EldraziDisplacerFlicker | 4.0800 / 1.08M | -0.9% (same digest) | -0.1% (same digest) | -0.1% (same digest) |
| Boars | 4.8900 / 0.72M | -3.2% (same digest) | -3.2% (same digest) | -3.2% (same digest) |

r8 keeps every fleet game's turn and saves 2-22% of units, but loses Flicker gate gi 23 (seed 2025) by a turn at both
Flicker shapes. Raising M further approaches off. No adoption decision here (USER's).

**4. The gate: where the trial units go and what a sound trial cut can still buy (batch 4 `MTG_BOTTOM_TRIAL_TRACE`,
the d5 b20 gate shape, committed tier order).** 27 of 60 games mulligan; 346 trial games, 26.9M units (vs 5.3M for the
60 real games):
- **count >= 2 (the legal-subset table): 13 games, 253 trials (~19.5 per game), 66% of trial units, 1.36M units per
  game** (a mull-to-5 rolls C(7,2) = 21 masks less name twins); count = 1: 14 games, 93 trials, 34%, 655K per game.
- **Turns 1-4 hold ~85% of trial units** (batch 2 census by turn: 16 / 23 / 23 / 22 / 8 / 5 / 2%). Wins are almost all
  at turn 6-7 (res: T5 2, T6 22, T7 18, T8 2), so the strict preference stop caps nearly every later trial at turn 5 or
  6: each trial still plays its expensive early turns.
- **(b) stopping at the incumbent is already on and is at its floor.** A level-synchronous evaluation (advance every
  candidate a turn at a time, stop all at the pass minimum G) would play exactly the turns needed; measured against
  the trace it saves **0.2%** (26.89M -> 26.82M): the first trial is already the best in 19 of 27 passes and the rest are
  already stopped at G - 1. Not worth building (and interleaving trials would also move the per-game learned state /
  cache history they share, so it is not even byte-identical by construction).
- **(a) identity dedupe is on** (`MTG_BOTTOM_NAME_DEDUPE`); the Flicker 60 has no two different names that play the same
  (Walls differ in cost / toughness, the fetches and duals in types), so no wider identity exists.
- **(c) cross-trial sharing has no identity to share:** two trials differ in a hand card for the whole game (the
  bottomed card sits in the library, and the deck's fetches shuffle it back into reach), so no state of one trial is a
  state of another; the bottoming TT is already shared across trials.
- **So the remaining lever is (d), per-decision cost, which multiplies through ~13 trials.** The gate is ms per game
  (`scripts/suite_gate.py`), not units: batch 3 (contended) Flicker d5 b20 58.4 s/game (tier C) / 51.7 s (notier) vs
  Hinata d5 b30 7.75 s -> 7.5x / 6.7x; d3 b10 17.8 s -> 2.3x. Units: d5 b20 535,840 / 490,749 per game vs 67,136 ->
  7.98x / 7.31x; d3 b10 253,557 -> 3.78x. The `mv` amendment alone takes d5 b20 back from 7.98x to ~7.3x units.

### Perf pass 11 (2026-12-20): the searched-frame hole closed, `mv` recovers at d8 b0, where a gate decision's units go

**1. searched-frame (NO-GREEDY): FIXED, commit `fc5e208ea`.** The `MTG_ENDSTEP_BLINK_STATS=3` backtrace on the repro
(seed 9007 gi 6, d5 b40, `MTG_LADDER_GATE_HIT_PRICE=1`, notier) reads: `AIEngine::TakeTurn` (the lookahead FALLBACK of
a bottom trial's turn) -> `SolveWithLookahead` -> `BoundaryChooseByRollout` -> `SimulateToEnd` (three nested levels) ->
`SimulateToEndImplBody` -> `SimulateEndAndStartNextTurn` -> `PerformEndStepBlinks`. The new crossing-context line says
every hit is a rollout turn 8 = cutoff = max_turns (the horizon turn, whose crossed state is GRADED), turn_depth 1,
no second main, the pre-combat plan with NO end-step digit (`pre_eb=-1`), and the decision budget **exhausted** (not
overrun). So the nested depth-1 solve ran out of budget and handed back a plan without the digit (the priced gate is
what puts the budget there; no unpriced run has hit it), and the end step resolved the blinks at the provider's front
with depth remaining. Fix (`InWindowEndStepBlinkFanPin`, SimulateToEndImplBody): an in-window rollout turn
(turn_depth > 0) whose end step still has an uncovered blink digit FANS it -- one crossing per code, the rest of the
rollout played from each at this turn's depth, the strictly earliest win taken, ties keeping the provider's order --
exactly what `BoundaryChooseByRollout` does at a candidate's crossing. Not on the cutoff turn (the fix-26b fan answers
it) and never beyond the horizon. Live only while the digit is uncovered, so a plan that carries its digit, and every
deck without an end-step blinker, crosses as before. Fixture `flicker_p11_inwindow_unpinned_endstep_fanned` (the test
lever `MTG_TEST_ROLLOUT_DROP_EB_PIN` drops every in-window rollout plan's digit; new scenario key
`expect_endstep_blink_searched_frame`): 239 crossings fanned, searched-frame 0. Scenarios 841/841.
Repro (`build/scratch/flicker/p11/sfrepro2.sh`, binary p11b = the fix, `MTG_FD_ORACLE=1`): **searched-frame 0** (was
150), overflow 0, **0 `[fd-diverge]`**, 109 in-window crossings fanned, win turn 6 (unchanged).
Follow-up `f4818f53b`: a crossing whose digit is pending but has no real choice is answered from the crossings alone
(`CrossingFanWide`), no rollout spent -- without it batch b5's default d5 b40 arm kept its digest at +0.3% units. With
it (batch b6, binary p11d): **default Flicker d5 b40 40 games byte-identical to batch 4** (digest 119f71893cc3d39d,
32,979,557 units). Batch b6 finished (perf 12): every arm it shares with batch 4 is byte-identical (digest AND units):
default t_d5b20_C 256413b0 / 32,150,400, f_d3b20_C a33a376f / 17,852,221; priced sf_d5b20_on 30d8ab0e / 18,067,206,
sf_d3b10_on d10d6906 / 11,188,205; the in-batch repro sf_ovf9007_on 9d659596 / 2,343,873. Census: searched-frame 0,
overflow 0, 0 `[fd-diverge]`. New default g_d3b10_C (seed 2002, 60 games): avg 6.6167, digest a9589c7c, 15,213,420 units.

**2. Tier order `mv` at d8 b0 (the owed check).** mv's one slower game (Flicker seed 9005 gi 4, 6 -> 7 at d3 b20): at
d8 b0 **both arms win on turn 6** (`MTG_FLICKER_TIER_MV=1` and `MTG_FLICKER_TIER_ORDER=0`; 0 `[fd-diverge]`), so it
recovers. Every number for the USER decision is now in: `mv` = 0 slower / 0 faster vs the MV order at d5 b40, d5 b20,
d3 b20 held-out, one game a turn slower at d3 b20 that recovers at d8 b0; vs the COMMITTED tier order 0 slower and 23
faster. **USER DECISION (not taken): adopt `mv` (the USER's tiers decide first, mana value orders within a tier)?** The
committed order stays until the USER answers.

**3. Cache pricing is NOT inert in COST at an unlimited budget.** Batch 4's "inert" d3 b0 jobs: seed 9006 gi 5 took
328 s with pricing off and had not finished after **3 h** with pricing on (`on` and `nwm4` arms; killed as an agent
experiment). Its decisions are supposed to be unchanged at b0 (the gate admits every pass), so the extra cost is the
pricing's own bookkeeping (the per-thread cost side maps `gatehit::t_glc` / `t_iw` written for every cache store) or a
play change the doc says cannot happen; either way it is a defect of the parked lever, to be root-caused before any
quality-neutral pricing arm is measured at b0. Pricing stays OFF (USER).

**4. The gate: where a trial decision's units go.** (Census = batch 4 `t_d5b20_C` probe rows + one single-threaded game,
seed 2037 gi 35 d5 b20, with `MTG_BRANCH_STATS` / `MTG_BRANCH_SHAPE` / `MTG_ROLLOUT_STATS`; `build/scratch/flicker/p11/br/`.)
- **Units are leaves.** Exact per-site split (single thread): rollout turn-steps 34.5%, depth-0 playout solves (the
  greedy beyond the horizon, one unit each) 33.6%, lookahead candidates scored 27.4%, FS pre 2.0%, the rest < 2%. So a
  decision's units are (candidates scored) x (~2.5 units of playout each); there is no separate expensive component.
- **Overrun, not the base budget, holds most of it.** In the d5 b20 trials, 2,021 decisions: those over 1.1x their
  budget (354, 18%) carry **66%** of trial units, the 18 over 8x carry 13% (one T4 decision: 344,209 units = 19x, 32 s).
  Capping every decision at exactly 1x its budget would leave 0.567 of the units (Hinata, perf 4 census: 0.653), at 2x
  0.730. This is the ladder admitting a pass whose real cost is many times its estimate (perf 4/5/6 finding), bounded
  only by the 25x overrun ceiling.
- **Branching is distinct, not duplicated.** The odometer is entirely "flat optional casts" (every option group size 1:
  the subsets of castable spells, 2^k), 5.35M positions -> 1.13M plans over the game; the subset funnel rejects 0; the
  interchangeable-copy fold would remove 0.8%, the land-aura host fold 0. At the heaviest root (T4, 8 cards in hand) 44
  plans enumerate to 20 distinct post-apply states and only those 20 are scored (dedup is on). The 20 differ in land
  (Temple Garden / Misty -> Spara's HQ / Plains / none) x cast (Reflector Mage / Soulherder / Thassa / Circle / Wall /
  none): no two reach the same state, and the obvious dominance ("play a land" over "no land") is the idle option the
  hard rule keeps. I found no sound fold that removes candidates at a material rate.
- **Per-node cost is diffuse** (perf, same game, Release symbols): top self CollectActions 4.5%, operator new 2.0%,
  ApplyPlanDirectBody ~3.9% over three entries, BuildSimKeyBase 1.8%, SolveUncachedBody ~1.9%, memmove 1.1%, the end-step
  blink path ~2.1% (EndStepBlinkOptions x2 + PerformEndStepBlinks); no hotspot above 5%, so allocation/evaluation work
  cannot buy a multiple either.
- **Gate ratios** (batch b6, same pooled batch, seed 2002, Hinata d5 b30 75 games run WITHOUT its profile): d5 b20
  6.77x units / 5.10x ms per game; d3 b10 3.21x units / 2.35x ms (Hinata 79,111 units, 12,158 ms per game). Perf 12
  re-measures the gate at HEAD with Hinata's profile attached, as the suite's own gate runs it.
- **Not pursued (mulligan policy):** a capped trial (`stop = G - 1`) still searches every decision toward the game's
  max_turns; searching it toward `stop` instead would cut T3-T4 trial decisions hard, but it changes how a trial is
  played (a horizon that values only wins by `stop`), not just its cost, so it would move chosen bottoms. Off limits
  without the USER.

### Perf pass 12 (2026-12-20): combined tree verified, pricing inert at b0 by construction, the gate at HEAD

**Combined tree** (perf 11 + the rules agent's f5eacf085 / 7ba09eb01 / 03ab77c42, first build of the combination, binary
p12a): scenarios 842/842. Flicker d5 b40 40 games seed 9001 byte-identical to batches b4 and b6 (digest 119f71893cc3d39d,
32,979,557 units), and the gate batch's Flicker d5 b20 seed 2002 equals b4/b6's t_d5b20_C (256413b0, 32,150,400) and
d3 b10 seed 2002 equals b6's g_d3b10_C (a9589c7c, 15,213,420): the rules commits move no autonomous play. Census in the
gate batch: searched-frame 0, overflow 0, 0 `[fd-diverge]`.

**Batch b6** (perf 11's binary p11d): every arm shared with batch 4 is byte-identical (default and priced; see "Perf pass
11"); searched-frame 0, 0 `[fd-diverge]`.

**Cache pricing at budget 0.** Perf 11's "seed 9006 gi 5 d3 b0: priced > 3 h vs 328 s off" does not reproduce, and the
batch-4 log shows it never happened: b4 was killed at 3 h of BATCH wall, and its last heartbeats name a finished game
(sf_ovf9007_on, 0.29 h) as the slowest, so no running game (the priced gi 5 included) was older than 17 minutes. The
priced d3 b0 job simply had not reached gi 5. Measured now:
- single game seed 9006 gi 5 d3 b0, off vs on: identical per-decision `[p16]` units and identical bottom-trial traces on
  both b4's binary (p10a: 6m09s off, 5m58s on) and HEAD's (p12a: 6m04s off, 5m27s on);
- pooled d3 b0 batch (12 games: seed 9001 gi 0-5 = batch 4's set incl. 9006 gi 5, and seed 2002 gi 0-5), arms off / on /
  nwm4 (nowin + mult 4) / refuse-only: every arm 94a183b0 / 2,463,661 (seed 9001) and bc4eba7a / 2,970,438 (seed 2002),
  wall within noise (on 372 s vs off 406 s for the 9001 job).
So the lever was already inert at b0 in digest and units. It was inert by ARITHMETIC, though, not by construction: the
side maps were written and t_sum accumulated at b0, and the ladder's start gate (which runs with an Unlimited budget
object) admitted every pass only because Remaining() is LLONG_MAX -- a recursively priced sum could in principle overflow
that. Fix: `gatehit::On()` is false in an unbudgeted PLAY frame (`g_unbudgeted_play`, raised only by a frame whose real
play budget is 0; never `budget->Unlimited()` at a node, since budgeted searches build unlimited sub-budgets). At b0 the
lever now writes nothing and reads nothing. The code comment states the structural reason (the price only feeds
estimates compared against what is left of a finite budget). Verified on p12b: the b0 batch above repeated (off / on /
nwm4 again 94a183b0 / 2,463,661 and bc4eba7a / 2,970,438), the priced budgeted arm sf_d3b10_on (d3 b10 seed 2002, 60 games) unchanged at
d10d6906 / 11,188,205, scenarios 842/842. Pricing stays OFF by default (USER).

**The gate at HEAD** (one pooled batch, binary p12a, 4 threads; Flicker profile ABSENT; Hinata WITH its profile and
`ignore_play_profile`, exactly as the suite's own gate runs it; seeds pooled per shape as `suite_gate.py --cost` does:
ms and games summed over seeds 2002 + 3003, then divided):

| shape | games | ms/game | units/game | trial units/game | real-game units/game | trial share |
|---|---|---|---|---|---|---|
| Hinata d5 b30 (yardstick) | 300 | 8,396 | 71,142 | 0 | 71,142 | 0% |
| Hinata d3 b10 | 75 (s2002) | 3,780 | 49,647 | 0 | 49,647 | 0% |
| Flicker d5 b20 | 120 | 33,842 | 424,890 | 337,963 | 86,928 | 79.5% |
| Flicker d3 b10 | 120 | 15,514 | 211,373 | 167,737 | 43,637 | 79.4% |

Ratios vs Hinata d5 b30: **Flicker d5 b20 4.03x ms** (the gated number; over the 3x limit), 5.97x units, real-game units
1.22x; Flicker d3 b10 1.85x ms, 2.97x units, real-game units 0.61x. Per seed, d5 b20: s2002 43,924 ms / 535,840 units
(83.6% trials, 346 bottom trials over 60 games), s3003 23,761 ms / 313,941 units (72.6%, 173 trials). Hinata plays no
bottom trials (its keep table answers). So Flicker's real games cost about what Hinata's do; the excess over 3x is the
mulligan bottom trials (each candidate bottom played out as a full game at play settings, which a keep table would
replace). Units per ms differ by deck (Flicker 12.6 units/ms, Hinata 8.5), which is why the ms ratio sits below the units
ratio. (Earlier passes' ratios used a profile-less Hinata at seed 2002 only: 79,111 units, 12,158 ms per game there.)
No new cut was hunted this pass; nothing in the data looked unreasonable beyond the known trial share.

### Perf pass 13 (2026-12-20): per-node profile (flat), two pure speedups, the gate in the same batch

**Where the time goes (per node).** `./build.sh profile` binary. perf (`-e cpu-clock`, dwarf call graph, written to
/tmp) on a representative gate game WITH bottom trials (seed 2010 gi 8, d5 b20, 21 trials, 102 s single-threaded),
and callgrind (exact Ir, load-immune) on a short gate game with 6 trials (seed 2052 gi 50, d5 b20, 65,296 units; 81% of
its Ir inside `AIEngine::BottomCards`). By subsystem (perf, inclusive, % of the game's wall):

| subsystem | incl. | notes |
|---|---|---|
| `SolveWithLookahead` (candidate scoring) | 53.8% | the units: rollouts + FS lines under it |
| `SimulateToEnd` rollouts | 32.5% | |
| `ApplyPlanDirect` (apply a plan: casts, payments, ETBs) | ~31% | callgrind: ~100K Ir per apply incl. nested work |
| `FSLineWin` (full-search line) | 16.6% | |
| `SimulateEndAndStartNextTurn` | 15.6% | of which `PerformEndStepBlinks` 7.2% (`EndStepBlinkOptions` 4.2%) |
| plan enumeration (`EnumeratePlansWithLand`) | 11.6% | `CollectActions` 9.3% incl / 4.1% self (the top self symbol) |
| mana payment (`TapForCostShared`) | 7.8% | |
| combat (`SimulateCombat`) | 6.6% | attack declaration 2.8% Ir (callgrind) |
| key building (`BuildSimKeyBase` + breakpoint/dedup keys) | ~4.5% | `BuildSimKeyBase` 2.6% self wall / 6.5% self Ir: ~10K Ir per key, 93K keys; the library digest (two ~45-card walks) ~1.4K Ir of it, the rest ~70 field tests per permanent |
| Venser +2 post-combat probe (`DeferVenserPlus2ToPostCombat`) | 2.45% | two GameState copies + two simulated combats per +2 |
| allocation (`operator new`/`delete`, jemalloc) | ~4-5% self | spread over hundreds of call sites, none above 0.1% |
| `GameState` copy | ~2% self (+ its allocations) | 1,976 bytes + the vectors; no single dominant copier |

No symbol above 4.1% self; the top 20 self symbols sum to ~30%. Allocation, string work (`strlen` 0.5%, the
CardDefinition name hash 0.45%, `std::string` ops ~1%), hashing (`_Hashtable` 1.9% over all tables) and state copies
are each a few percent and spread over many callers. Flicker-specific paths (end-step blinks, the Venser probe, the
fetch shuffles: `ShuffleAfterSearch` 2.1% Ir, already a decorate-sort) total ~12% of a game.

**What a per-node cut can buy the gate, at most.** Flicker already does MORE units per ms than Hinata (12.6 vs 8.5 in
perf 12's batch), so its ms excess is entirely units (5.97x Hinata's units per game, 79.5% of them bottom trials). A
speedup that applies to every deck moves both numerators and leaves the ratio where it was; only Flicker-specific
per-node work moves it, and all of that together is ~12% of a Flicker game: removing ALL of it would take 4.03x to
~3.55x. So no per-node change can bring Flicker d5 b20 to 3x; the gate is a units question (the bottom trials a keep
table would replace).

**Shipped (commit `ecfaba1b1`), both pure:**
1. `ExaltedAwareShouldAttack` (the AntiLifegain / Mirrorwing / Morph exalted hold; Flicker resolves to
   `AntiLifegainProvider`): for a 0-power attacker it scanned the whole board (an `AttackPowerOf` -- `ComputeLordBonus`
   board walk -- per creature) and THEN returned false when no Exalted was on our side. Every exit of the scan is false
   and the scan only reads, so the no-Exalted exit now comes first. callgrind: `AttackWith` 311M -> 205M Ir.
2. The two `PermAbilityMode` cost tables (`CollectActivationKeys`, CollectActions' ModeSpec) were 35- and 27-entry
   arrays rebuilt on the stack for every permanent scanned; they are now `static constexpr` member-pointer tables
   (slot = table index unchanged; the SacLandSearch row still reads `kNoLandSearchCost` unless the search taps).
   callgrind: `CollectActivationKeys` 274M -> 257M Ir.

Identity: scenarios 842/842; the gate batch below reproduces EVERY row of perf 12's batch in digest AND units:
Flicker d5 b40 seed 9001 x40 119f71893cc3d39d / 32,979,557; d5 b20 s2002 256413b0 / 32,150,400, s3003 38fb2196 /
18,836,435; d3 b10 s2002 a9589c7c / 15,213,420, s3003 cef924e4 / 10,151,395; Hinata d5 b30 s2002 c35ca399 /
10,070,460, s3003 8785f41f / 11,272,053, d3 b10 s2002 6a9bf64f / 3,723,502.
Speed: callgrind (load-immune) `GameEngine::RunGame` 10,263,902,054 -> 10,133,321,952 Ir = **-1.27%** on the
Flicker probe. Wall A/B (base `b472bdc28` vs `ecfaba1b1`, alternated three times on one small manifest, 6 threads, `MTG_PGO=0`): identical digests and units in every arm, and **unresolvable**: the untouched Hinata job alone ranged 241,678-487,685 ms across the six runs (2x, the other container's load); Flicker min 258,180 (base) vs 272,841 (new). The callgrind count is the measurement; ~1% is below what wall can show on this box.

**The gate in one batch at HEAD `d0c90999d`** (perf 13 + the cherry-picked 23a/23b, Release, 6 threads, `MTG_PGO=0`,
box shared with the other container at load ~30 on 24 cores; seeds 2002 + 3003 pooled per shape as
`suite_gate.py --cost` does; Hinata with its profile + `ignore_play_profile`, Flicker profile absent). Scenarios
843/843 on this binary. 23a moves units slightly and no game (every digest as in perf 12; Flicker d5 b40 seed 9001
119f71893cc3d39d / 32,943,330, d5 b20 s2002 32,212,687, s3003 18,877,725, d3 b10 s2002 15,211,881, s3003 10,104,638;
Hinata rows unchanged).

| shape | ms/game | units/game | vs Hinata d5 b30 |
|---|---|---|---|
| Hinata d5 b30 | 9,300 | 71,142 | 1 |
| Flicker d5 b20 | 49,153 | 425,753 | **5.29x ms**, 5.98x units |
| Flicker d3 b10 | 19,005 | 210,971 | 2.04x ms, 2.97x units |

The same games, three batches: perf 12 (4 threads, quieter box) 4.03x ms; this pass's identity batch at `ecfaba1b1`
4.41x; this one 5.29x -- while the units ratio stayed 5.97-5.98x and Hinata's ms per game was 8,396 / 9,300 / 9,300.
Contention from the other container slows Flicker's long trial-heavy games more than Hinata's short ones, so the ms
gate on this shared box is not a stable number; the units ratio (~6x) is the stable statement of the gap, and a
clean `suite_gate.py --cost` reading needs a quiet box.

**Leads not taken (each small, each would need its own identity round):** the build carries Ubuntu's default hardening
(`-fstack-protector-strong`, `-fstack-clash-protection`, `-fcf-protection`, `_FORTIFY_SOURCE=3`; CollectActions' 19 KB
frame pays a stack-clash probe per call) -- a repo-wide build-flag question that would speed every deck equally (no
ratio change); the library digest in `BuildSimKeyBase` could fold from a contiguous hash buffer instead of a second
136-byte-stride walk (~0.3% Ir); a copy-on-write `Library` would cut most of the `GameState` copy cost but every
non-const accessor (and any mutable reference held across a state copy) becomes a hazard. Separately: the suite's gate
measures with `build/PGO` when it is fresh, and PGO is trained on the regression suite, which Flicker is not in yet, so
a PGO-measured gate would train Hinata's paths and not Flicker's.

### Stage 4a provider (2026-12-21)

**The misroute.** Until `dd5447b8b` Flicker resolved to `AntiLifegainProvider`: Windswept Heath's and Misty Rainforest's
`fetch_land_types` set the `anti` signature alone (the Morph / Boars / Walls / Keep Mana accident). Every number in
perf passes 1-13 was measured under it.

**Where the Flicker heuristics live (perf passes 1-13).** All of them are `DecisionProvider` ROOT hooks keyed on card
params, defined in `src/ai/DecisionProviders.cpp` (~10456-10800): `FlickerTargetTier` (tiers, arm H, Mage admit, Slime
fold's low tier, the lock carve-out `FlickerLockCarve`), `EndStepBlinkOptions` (tier prune, token / low-value /
Channeler-draw / Slime folds, `FlickerTierOrder` = the tier order and its `mv` / `lock` amendment arms),
`VenserPlus2Targets` / `VenserPlus2ChannelerDrop` / `VenserPlus2PostCombat` / `VenserPlus2NeedsExileProbe` /
`OffersVenserEmblem`, `EtbChooseOneOrder` / `EtbChooseOneBounceAdmits` / `EtbChooseTokenAdmits` (Channeler draw /
Bird clock / bounce), `EtbBounceOppCreatureOrder` (Reflector Mage). The engine sites that consult them
(`SpellEffects.h` PerformEndStepBlinks / the ETB choose-one resolver, TurnSolver's Venser timing) hold only IDENTITY
folds (one representative per class of identical permanents, the Panharmonicon no-op folded into decline). No hook
reads the provider's class or name, and `AntiLifegainProvider` overrides none of them, so every provider holding those
cards runs them unchanged: **nothing had to move.** (Moving the USER-approved heuristic restrictions -- tiers, Bird
clock, Mage admit, arm H, tier order -- from the root into `FlickerProvider` would be play-neutral for Flicker; left in
the root because only Flicker holds the cards.)

**What AntiLifegainProvider did to Flicker** (every hook AL overrides, against `DeckProvider` == Generic):

| hook | AntiLifegain (what Flicker ran) | DeckProvider / Generic |
|---|---|---|
| `FetchCandidates` + `FetchSearchCandidates` + `LandSearchFetchPick*` | AL's colour-COVERAGE ranking (tuned to AL's 4-colour shell), searched at width 1 (one fetch target) | every fetchable land searched, ordered by the hand's missing pips |
| `FetchLineRankEnabled` | false | `MTG_FETCH_RANK_PIPS` (the pip line rank) |
| `CleanupDiscardCandidates` | AL buckets; on this list only S2 is live: shed every hand land / dork / fetch beyond what brings the board to 3 mana sources (plain lands first), then the generic ranking | the generic max-MV ranking |
| `ShouldAttackWith` | exalted-aware hold: a 0-power creature never swings (Birds of Paradise; no Exalted here) | attack with everything |
| `ClassifiesMainPhases` / `CondemnsPassedMainPhase` / `MainPhaseOverride` | the enforced m1/m2 split + order condemnation (a dork stays main 1) | no split, no condemnation |
| `NcLandDropTempoBonus` | 1.0 every turn (d0 / NC) | 0.5 below two lands, else 0 |
| `TutorCandidates`, `CanAutoFireAltPayload`, `ShouldEmitRiskyAltPayload`, `ArchetypeCardValue`, `InterchangeableRequiredGroup`, `OpponentLifegainUseful`, `CastOrderRank` | read Tainted Remedy / Aria / Swords / Cutter / Silence params | -- inert on this list |

**Step 1 (`dd5447b8b`, play-neutral): `FlickerProvider : AntiLifegainProvider`**, an empty derivation; `Certificate()`
NotAssessed in its own body; routed FIRST (beside Walls) by `flicker` = Soulherder's `creature_exiled_self_counters` OR
Aether Channeler's `etb_choose_one` OR Venser's `blink_own_permanent_until_end_step` OR Teleportation Circle's
artifact-or-creature end-step blink on a non-artifact card (excluded: Thassa -- Gods; Panharmonicon / Conjurer's Closet
-- colourless; Reflector Mage -- a W/U staple; Acidic Slime -- Prevent Damage; Thragtusk -- Beasts; the walls -- Walls;
verified by a scan of every decklist under `decks/`). Routing unit test pins Flicker -> Flicker. `c4172b78e` adds the
per-job measurement arm `MTG_FLICKER_AL_BASE` (DEFAULT ON; `=0` routes to `FlickerDeckBaseProvider : DeckProvider`).

**Step-1 identity** (binary `c4172b78e` = step 1 + the lever at its default; `build/scratch/flicker/prov/ab`, one pooled
batch, 6 threads, `MTG_PGO=0`, with `MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=2`): arm A reproduces perf 13's `g_r2`
(`d0c90999d`, routed AntiLifegain) on EVERY row in digest AND units -- Flicker d5 b40 seed 9001 x40 `119f71893cc3d39d` /
32,943,330; d5 b20 s2002 `256413b0` / 32,212,687; s3003 `38fb2196` / 18,877,725; d3 b10 s2002 `a9589c7c` / 15,211,881;
s3003 `cef924e4` / 10,104,638; Hinata d5 b30 s2002 `c35ca399` / 10,070,460, s3003 `8785f41f` / 11,272,053, d3 b10 s2002
`6a9bf64f` / 3,723,502. `[play]` reads `provider=Flicker` (was `AntiLifegain`). Census over both arms: searched-frame 0,
overflow 0, etb-choose overflow 0, in-window unpinned crossings 0; **0 `[fd-diverge]`**. Scenarios **843/843** on this
binary; `mtg-test` **4954/4954** (built at `c4172b78e`; the routing pin `Flicker -> Flicker` included). `provider_audit.py --check` on the base and the new binary: identical output for all 80 profiled decks (every
deck's provider unchanged; the run's FAIL is the pre-existing Landfall / Selesnya Lifegain provider-required RED FLAG, and
Flicker itself is "NOT AUDITED" -- no `.profile.json` yet). Arm isolation inside the pool: two B games re-played alone
(seed 3003 gi 20 d3 b10: T7; seed 9001 gi 25 d5 b40: T7) and their A twins (T6, T6) match the pooled per-game turns.

**Step 2: `FlickerProvider : DeckProvider` (arm B, `MTG_FLICKER_AL_BASE=0`) vs step 1 (arm A)**, same batch, per-game
turns from `MTG_DUMP_WINS` (turn sums B - A; units ratio B / A):

| shape | games | avg A | avg B | turns B-A | B faster / slower | units B/A |
|---|---|---|---|---|---|---|
| d5 b40 seed 9001 (train) | 40 | 6.2750 | 6.3000 | +1 | 2 / 3 | 1.039 |
| d3 b20 seed 9001 (train) | 40 | 6.3750 | 6.3750 | 0 | 3 / 3 | 0.981 |
| d5 b20 seed 2002 (held-out, also the gate row) | 60 | 6.5667 | 6.5167 | -3 | 4 / 1 | 0.983 |
| d3 b20 seed 2002 (held-out) | 60 | 6.5667 | 6.5167 | -3 | 4 / 1 | 0.982 |
| gate d5 b20 seed 3003 | 60 | 6.3833 | 6.4000 | +1 | 2 / 3 | 1.025 |
| gate d3 b10 seed 2002 | 60 | 6.6167 | 6.5833 | -2 | 3 / 1 | 0.994 |
| gate d3 b10 seed 3003 | 60 | 6.4167 | 6.4667 | +3 | 1 / 4 | 1.058 |
| **all** | **380** | | | **-3** | **19 / 16** | **1.006** |

Net -3 turns over 380 games (-0.008 / game) with 16 slower games: by seed set, B is better on seed 2002 (-8) and worse on
9001 (+1) and 3003 (+4). That is inside the per-seed noise of this sample, not a demonstrated improvement.

**The slower games at d8 b0** (`build/scratch/flicker/prov/d8`, one pooled batch, both arms; 10 distinct games):

| game | A batch / d8 b0 | B batch / d8 b0 | recovers? |
|---|---|---|---|
| seed 9001 gi 1 | 6 / 6 | 7 / **7** | **NO** |
| seed 9001 gi 6 | 6 / 6 | 7 / 6 | yes (101 min batch; the slowest d8 b0 game) |
| seed 9001 gi 25 | 6 / 6 | 7 / **7** | **NO** |
| seed 9001 gi 28 | 6 / 6 | 7 / 6 | yes |
| seed 2002 gi 11 | 6 / 6 | 7 / 6 | yes |
| seed 2002 gi 47 | 6 / 6 | 7 / 6 | yes |
| seed 3003 gi 20 | 6 / 6 | 7 / 6 | yes |
| seed 3003 gi 24 | 6 / 6 | 7 / 6 | yes |
| seed 3003 gi 45 | 6 / 6 | 7 / 6 | yes |
| seed 3003 gi 55 | 7 / 7 | 8 / 7 | yes (A is also T7 at d8 b0) |

8 of 10 recover; the d8 b0 batch also reads searched-frame 0, overflow 0, 0 `[fd-diverge]`.

**Root causes of the two that do not recover (and of gi 6, which does)** (game logs `build/scratch/flicker/prov/logs/*_d8b0`):
* **seed 9001 gi 1 -- the FETCH.** Same opening, same draws. T3, Misty Rainforest: A (AL's colour-coverage top-1 pick)
  casts Wall of Blossoms first (draws Birds), cracks Misty for an UNTAPPED Temple Garden and casts Birds; B (every target
  searched) fetches Spara's Headquarters TAPPED and casts nothing (Wall of Blossoms stays in hand with two lands open).
  The fetch shuffles the library, so the search scores the two fetch lines against a post-shuffle library it cannot see;
  the passive line scored no worse there and lost a turn of development in the real game.
* **seed 9001 gi 25 -- the MULLIGAN BOTTOM.** Mull to 5 from Island, Birds, Plains, Soulherder, Panharmonicon, Wall of
  Omens, Wall of Blossoms: A bottoms Panharmonicon + Wall of Blossoms, B bottoms Panharmonicon + SOULHERDER. The bottom is
  picked by bottom trials (each candidate played out as a full game under the provider), so every AL hook inside the
  trial games moves it; B then has no blink engine until T5 and wins T7.
* **seed 9001 gi 6 (recovers at d8 b0) -- the MULLIGAN BOTTOM again** (logs at d5 b40, `logs/*_g6_d5b40`). Mull to 5 from Misty Rainforest,
  Wall of Blossoms, Birds, Teleportation Circle, Windswept Heath, Plains, Venser: A bottoms Plains + Venser (keeps BOTH
  fetches), B bottoms Misty Rainforest + Venser (keeps Plains). Different fetch counts shuffle the library at different
  points, B misses its T5 land drop and wins T7. Again a bottom-trial decision that every AL hook inside the trial games
  (the fetch rule first of all) can move.

**The gate, both bases** (same batch; seeds 2002 + 3003 pooled; Hinata with its profile + `ignore_play_profile`, Flicker
profile absent): Hinata d5 b30 71,142 units/game. Flicker d5 b20: A 425,753 (**5.98x**), B 424,987 (**5.97x**); d3 b10:
A 210,971 (2.97x), B 215,190 (3.02x). The base does not move the gate. ms/game (A d5 b20 43,568 = 7.17x, B 47,650 =
7.84x; d3 b10 4.15x / 3.52x) is UNUSABLE this run: the box ran at load ~36 on 24 cores (the other container), and ms
ratios on this box already swung 4.0-5.3x for identical games; units are the stable statement.

**Recommendation (a USER decision: which base ships is a heuristic narrowing's default).** Keep `FlickerProvider :
AntiLifegainProvider` -- the shipped step-1 base -- for now: dropping AL's hooks is net -3 turns / 380 games (noise), +0.6%
units, no gate change, and two slower games do not recover at d8 b0 (a fetch pick and a mulligan bottom). The honest end
state is a Flicker-OWNED version of the two hooks that bind (a fetch rule: untapped dual over a tapped tri-land when the
colours are already covered; the cleanup-discard / attack hooks to be checked one at a time), measured as its own A/B,
rather than either inherited AL body. Until the USER answers, the step-1 derivation stays.

### Stage 4a provider, part 2 (2026-12-21): the two unrecovered games, per-hook A/B

**Combined tree** (HEAD `df99f879f` = step 1 + the lever + the human end-step trigger-order commits `99c46ad55`,
`df99f879f`; Release, `build/scratch/flicker/prov2/mtg.comb`): scenarios **843/843**; Flicker d5 b40 seed 9001 x40
`119f71893cc3d39d` / **32,943,330** units -- identical to step 1.

**Seed 9001 gi 1 -- ROOT CAUSE: the land-drop fetch target is NOT SEARCHED in either arm, and the generic order is
LIBRARY ORDER.** Misty Rainforest is `fetch_hold_human_only`, so autonomous play takes the legacy immediate route
(`LegacyImmediateOutsideMill` -> `OnPlayFetchCandidates` = the provider's `FetchCandidates`), and `NarrowOnPlayFetch`
then applies `FetchSearchCandidates` and **`OnPlayFetchWidth` = 1** (the 2026-11-14 base default, "the top of the shared
fetch order", an agent default pending the USER's ruling). So the T3 land drop offers ONE target in both arms: AL's
colour-coverage pick (Temple Garden) in A; in B, Generic's `FetchCandidates` = `AllLegalFetchTargets` (library order)
stably sorted by the plain needed-and-lacked score -- the board already makes G/W/U, every target ties, so the pick is
whichever legal land sits highest in the LIBRARY (Spara's Headquarters, tapped). The USER's 2026-11-14 rule ("a
heuristic's order must be a deliberate ranking, never library order") is what `MTG_FETCH_RANK_PIPS` implements, but it
is default OFF for Generic (ON only for Boars; its fleet A/B failed on Creature Giving +4, `analysis-Boars.md`). The
search itself is sound here: `MTG_FD_TRACE` shows the T1 full-depth line (verified, win 7) already contains
`land=Misty Rainforest fetch=Spara's Headquarters` at T3 and is executed phase by phase; with the tapped tri-land fixed
by the prune, casting Wall of Blossoms on T3 does not change the win turn, so the passive line ties. Single games at d8 b0
(`prov2/g1B`): B **7**; B + `MTG_UNPRUNE=fetch` (every target searched) **6** (the T1 line now wins T6); B +
`MTG_FETCH_RANK_PIPS=1` (deliberate pip ranking, still width 1) **6**; A **6**. Not an engine defect (no line is
unfindable once the target is offered, and nothing is scored wrong); it is the generic fetch prune (width 1) over an
arbitrary order -- a provider-heuristic question, so it is answered by the provider's fetch rule (below), not by an
engine change.

**Seed 9001 gi 25 -- ROOT CAUSE: the same fetch hook, inside a bottom trial.** The bottom is picked by bottom trials
(each candidate bottom played as a full game). Under AL the trial for candidate id 67 (bottom Panharmonicon + Wall of
Blossoms) wins T6 and is chosen; with the fetch hook off (arm F below) that trial no longer wins by T6, the incumbent
(id 81: Panharmonicon + Soulherder, T7) stands, and the real game is T7. Arms D (discard off), K (attack off) and S
(split off) keep the id 67 T6 trial; the pip-ranked generic fetch (P, G, T) wins gi 25 at T6. At d8 b0 the earlier
B run also found no T6 trial (`prov/d8`), consistent with a pruned (width-1, library-order) fetch rather than a budget
cut; a d8 b0 replay under the pip rank / `MTG_UNPRUNE=fetch` was NOT run (stopped at the USER's usage limit).

**Per-hook A/B** (`build/scratch/flicker/prov2/hooks`, binary `05150a1a0` = `prov2/mtg.hooks`, one pooled batch, 6
threads, 266 min, `MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=2`; arm A re-run on d5 b40 s9001 and d5 b20 s2002, both
byte-identical to step 1 (`119f71893cc3d39d` / 32,943,330; `256413b0`), so A's d3 b20 s2002 and d5 b20 s3003 rows are
the previous batch's). Every arm starts from the AL base and turns ONE thing off: F = fetch hooks
(`MTG_FLICKER_AL_FETCH=0`: Generic's order, library order on ties); D = cleanup discard; K = the 0-power attack hold;
S = the m1/m2 split + condemnation + dork-main-1 + NC land bonus. Rule arms: P = F + `MTG_FETCH_RANK_PIPS=1` (the
deliberate pip ranking, width still 1, AL discard kept); T = P + `MTG_FLICKER_FETCH_UNTAPPED=1` (a tapped land carries
no this-turn pip); G = the full DeckProvider base (`MTG_FLICKER_AL_BASE=0`) + `MTG_FETCH_RANK_PIPS=1`. Turn sums vs A
(220 games per arm: d5 b40 s9001 x40, d5 b20 s2002 x60 held-out, d3 b20 s2002 x60 held-out, d5 b20 s3003 x60):

| arm | d5b40 s9001 | d5b20 s2002 | d3b20 s2002 | d5b20 s3003 | **total** | faster / slower | units vs A |
|---|---|---|---|---|---|---|---|
| F fetch off | +1 | -3 | -3 | 0 | **-5** | 12 / 7 | 0.981 |
| D discard off | 0 | +1 | +1 | 0 | **+2** | 0 / 2 | 1.026 |
| K attack hold off | 0 | 0 | 0 | 0 | **0** | 0 / 0 (byte-identical digests) | 1.000 |
| S split package off | 0 | 0 | 0 | 0 | **0** | 0 / 0 (byte-identical digests) | 1.000 |
| P generic fetch + pip rank | -4 | -7 | -7 | -2 | **-20** | 25 / 5 | 0.975 |
| T = P + untapped rule | -4 | -7 | -7 | -2 | **-20** | 25 / 5 (same games as P) | 0.975 |
| G DeckProvider base + pip rank | -4 | -8 | -8 | -2 | **-22** | 25 / 3 | 1.000 |

Census over the batch: searched-frame 0, overflow 0, etb-choose overflow 0, in-window unpinned crossings 0, **0
`[fd-diverge]`**. Slower games: P/T s9001 gi 6 (6->7), s2002 gi 47 (6->7, also D's only slower game: the AL discard),
s3003 gi 24 (6->7), gi 55 (7->8); G s9001 gi 6, s3003 gi 24, gi 55. **None of these was replayed at d8 b0** (stopped).

**Reading.** (1) K and S are INERT on Flicker (byte-identical on every row): Birds never swings into a decision that
matters, and Flicker is a single-main deck (`DeckUsesSecondMain` false), so `MainPhaseFilterActive` never engages the
split / condemnation, and the NC land bonus is d0-only. (2) The fetch is the hook that binds, both ways: AL's
colour-coverage top-1 beats Generic's library-order top-1 on some games (gi 1, gi 25) and loses on others (F is -5 net,
12 / 7); a DELIBERATE ranking (the existing pip rank, still one target) beats both: -20 / -22 turns over 220 games,
25 faster, every shape better or equal. (3) The untapped rule changes no game beyond the pip rank (T == P per game);
with the pip rank's own keys the tapped tri-land already loses where it mattered. Not proposed. (4) The AL cleanup
discard is noise-level (D +2; G, which drops it, is 2 turns better than P, which keeps it).

**Proposed Flicker-owned rule set (a USER decision; nothing adopted, the shipped default is still the AL base).**
`FlickerProvider : DeckProvider` (drop AntiLifegain entirely: its fetch ranking is tuned to AL's 4-colour shell, its
discard is noise here, and its attack / split hooks are inert) WITH the deliberate pip ranking for its fetches
(`FetchLineRankEnabled` = on, i.e. the existing `MTG_FETCH_RANK_PIPS` order scoped to Flicker, like Boars), land-drop
width 1 unchanged. Measured as arm G: **-22 turns / 220 games (-0.10 / game), 25 faster / 3 slower, units 1.000x vs
the shipped AL base**, and it recovers both unrecovered games of the first A/B (gi 1 at d8 b0 directly; gi 25 at d5
b40). Owed before it can be adopted: d8 b0 recovery of G's 3 slower games (s9001 gi 6, s3003 gi 24, gi 55), and the
gate units on that base (expected unchanged: units 1.000x on the gate rows d5 b20).

### Perf pass 14 (2026-12-21): branching census of the depth-1 lists, the held-drop cast fold

**Where the units go (census, HEAD `6a22026aa`, Flicker d5 b20 seed 2002 x30, print-only instruments; digest
`aeafb3daa5bf508d` identical with and without them).** By search site: lookahead candidates (`la_cand`) 37.5%, rollout
steps 23.5%, greedy fallback 20.9%, FS pre 6.4%, breakpoint waves 5.0%, dead-cross 4.1%. The bulk sits in the
depth-1 lists INSIDE rollouts (rnest 1: 5.89M candidates, 8.18M of 10.16M units), ~30-56 candidates per list
(23-41 distinct), ~2-3 land choices per list. The flicker-target choices are no longer the cost (perf 8: end-step
ordinal mean 1.47, Venser +2 mean 1.93 -- already the USER's "1, sometimes 2"); the cost is MAIN-PHASE PLAN WIDTH:
land choice x cast subset, times the ladder depth.

| rnest-1 candidates by breakpoint arm (`bbaxis` bp tags) | share of candidates | share of units | units each |
|---|---|---|---|
| base plan (no breakpoint) | 42.5% | 88.6% | ~2.9 |
| rank variant (rank 0 / 1) | 38.3% | 10.7% | ~0.39 |
| chain slot | 9.6% | 0.6% | ~0.08 |
| empty arm ("done with this phase") | 9.6% | 0.2% | ~0.02 |

The breakpoint variants are cheap (the uniform-arm collapse already declines the duplicate rank members); the BASE
plans are the cost. A full dump of one game's rnest-1 lists (seed 2007 gi 5, 712 lists, 10,061 plans) by family:

| plan family | share of plans |
|---|---|
| a land + casts that draw nothing | 35.5% |
| **no land + casts that draw nothing, a fetch in hand** | **12.6%** (fetch candidate below) |
| no land + a drawing cast (breakpoint variants) | 11.9% |
| land only ("play L, cast nothing") | 9.1% |
| land + a drawing cast | 9.4% |
| no land, nothing cast (the idle pass -- always kept) | 7.1% |
| **no land + casts that draw nothing, only plain lands in hand** | **5.8%** (the fold below) |
| other | ~9% |

What a human never considers here: holding the land drop while casting something that cannot draw. The drop held
open is worth something only if a LAND can reach the hand before the turn's last main phase ends.

**Built (commit `17836d82a`): the HELD-DROP CAST FOLD, `MTG_FLICKER_HOLD_LAND_FOLD`, SOUND, DEFAULT ON** (per-job
heurarm lever; `=0` is the before arm). New provider hooks `DecisionProvider::HoldLandFoldArmed` /
`HoldLandCastsFoldable` (default false: every other deck byte-identical -- Hinata's four gate rows reproduce in digest
and units), overridden by `FlickerProvider` and `FlickerDeckBaseProvider`; the engine (EnumeratePlansWithLand, right
after the no-land family is added) only matches twins. It drops "play no land; cast X" (X non-empty -- the idle pass
is never touched) when ALL hold:
1. the turn's first drop is open;
2. every land in hand is a plain mana land (`CardDefinition::hold_plain_land`: basic_land template, no keyword, params
   in {produces, produces_amount, etb_pay_life_to_untap, checkland_subtypes}) that enters UNTAPPED if played now (a
   check land only when we already control its subtype) -- no fetch, no Karoo, no Spara's Headquarters;
3. every permanent we control is `hold_board_inert` (Venser on the board disarms it: his loyalty abilities are not
   audited);
4. every card in X is a plain cast (no alternative cost, no X, no target/tutor variant) of a `hold_cast_audited` card
   -- X puts no card into any hand before the end step (whitelist audited card by card: Birds, Reflector Mage, Acidic
   Slime, Panharmonicon, Teleportation Circle, Soulherder, Thassa, Thragtusk; the end-step blinks act after the last
   main phase, when no land can be played);
5. after paying X, the mana left in the held line (over-estimated: every untapped mana permanent, colour and summoning
   sickness ignored) is below the cheapest cost (mana value, or any cost its parameters carry) of every hand card
   that is NOT audited -- so nothing left this turn can draw before the drop is spent;
6. for EVERY distinct land L in hand, the land-first family already holds "play L; cast X" (plan signature + cast
   order).

Soundness (the coupling, in the code comment at `FlickerHoldLandFoldArmed`): by 3-5 no card enters the hand before
the end step, so the held line either plays some hand land M later or none. "Play M; cast X" (present by 6) mimics
the first -- M is the same land a phase sooner, X was paid without it, nothing reads lands in hand but the cleanup
discard, and the states coincide once the held line plays M; any "play L; cast X" dominates the second. The one
heuristic link is the standing mana-payment exemption (the payer, not the search, picks which land pays X). Nothing
becomes unfindable at any budget.

**Validation (one pooled batch, `build/scratch/flicker/perf14/ab1`, Release `MTG_PGO=0`, 6 threads, box shared with
the other container).** Scenarios 843/843 (both binaries). The `=0` arm reproduces perf 13's rows exactly (d5 b40
s9001 `119f71893cc3d39d` / 32,943,330; d5 b20 s2002 32,212,687, s3003 18,877,725; d3 b10 s2002 15,211,881, s3003
10,104,638); Hinata d5 b30 / d3 b10 identical to perf 13.

| row | units off | units on | ratio | turns (on - off) |
|---|---|---|---|---|
| d5 b40 s9001 x40 | 32,943,330 | 31,738,920 | 0.963 | +1 (gi 30: 6 -> 7) |
| d5 b20 s2002 x60 | 32,212,687 | 30,651,836 | 0.952 | 0 |
| d5 b20 s3003 x60 | 18,877,725 | 18,739,800 | 0.993 | +1 (gi 48: 6 -> 7) |
| d3 b10 s2002 x60 | 15,211,881 | 14,429,949 | 0.949 | 0 |
| d3 b10 s3003 x60 | 10,104,638 | 9,982,257 | 0.988 | 0 |
| **all Flicker rows (320 games)** | | | **0.965** | **+2 (0 faster, 2 slower)** |

Both slower games recover at `--depth 8 --budget-ms 0` with the fold ON (s9001 gi 30 -> T6 in 7 min; s3003 gi 48 ->
T6 in 2 min). gi 48's divergence is the MULLIGAN BOTTOM, not a play decision: the fold changes the bottom trials'
played-out scores, and the bottom pick moves from Wall of Omens (off) to Reflector Mage (on); the two kept hands then
play T6 / T7. gi 30 is the same shape (bottom Birds of Paradise off, Wall of Omens on). Neither slower game is a
play decision the fold removed: both are the bottom trials (79.5% of Flicker's gate units) re-sampling a close bottom
pick once the searched play inside them changes.

**Held-out (seeds 7007 + 8008, d5 b20, 60 games each, `perf14/ab3`, one pooled batch with the fetch arm below,
8 threads).** ON vs OFF: **0 turns, every game's win turn identical** (120 / 120), units 27,400,622 -> 26,803,473
(0.978) and 31,568,693 -> 30,718,189 (0.973). Net <= 0 holds on the held-out sample; the gate seeds' +2 is the two
bottom-pick shifts above, both recovered at d8 b0. The same seeds at d3 b10 (`perf14/ab4`, 6 threads): ON vs OFF again **0 turns, all 120
games identical**, units 13,879,097 -> 13,918,879 (1.003) and 15,752,373 -> 15,107,009 (0.959), 0.980 pooled.

**Why the units fall only 2.5-5% when ~6% of the rnest-1 plans go.** 80% of the ladder's units sit in decisions
committed below max depth (budget-bound): freed budget is spent on the next pass (the collapse principle: "wasted
work is wasted work regardless"), and units fall only where the start gate now refuses a pass it used to buy. One
game's census (seed 2007 gi 5, d5 b20): the fold removes 578 of 7,641 no-land candidates and the same game plays
identically.

**The fetch candidate: `MTG_FLICKER_HOLD_FETCH_FOLD`, DEFAULT OFF, a USER decision.** Admits hands holding a FETCH
(Misty Rainforest / Windswept Heath), twice the plain-land fold's share of plans (12.6% vs 5.8%). Its twin is "play
the fetch; cast X" at the target the land-first family ranked. The one step of the proof that does not hold: the held
line's later fetch would rank its targets (AntiLifegainProvider::FetchCandidates, colour coverage) over the hand
WITHOUT X, the twin's over the hand WITH X, so the two picks can differ. That makes it a heuristic link (the fetch pick
is already a width-1 provider choice in both lines; the fold changes WHEN it is made, not WHETHER), so it is not
claimed sound. Note also that Flicker plays no searched second main (`uses_second_main` false: "a drop this chain did
not spend is LOST for the turn"), so the held line here is "cast X, play no land this turn" unless a chain-end
re-solve inside main 1 spends it.

| arm (all Flicker rows, one pooled batch per sample) | gate seeds: units vs OFF | gate: turns (faster / slower) | held-out d5 b20: units vs OFF | held-out turns |
|---|---|---|---|---|
| ON (plain lands; SOUND, default) | 0.965 | +2 (0 / 2) | 0.975 (d3 b10: 0.980) | 0 (0 / 0); d3 b10 0 (0 / 0) |
| ON + fetch candidate | 0.927 | 0 (2 / 2) | 0.944 (d3 b10: 0.915) | 0 (0 / 0); d3 b10 +1 (0 / 1: s7007 gi 30, 6 -> 7) |

Fetch arm per row (vs OFF): d5 b40 s9001 0.924 (gi 25 6 -> 7, gi 30 back to 6); d5 b20 s2002 0.905, s3003 0.982
(gi 48 as ON); d3 b10 s2002 0.899 (-1 turn), s3003 0.948. Both of the fetch arm's slower games recover at
`--depth 8 --budget-ms 0` with the fetch arm ON (s9001 gi 25 -> T6, 15 min; s3003 gi 48 -> T6, 2 min).

**The gate, units (seeds 2002 + 3003 pooled per shape as `suite_gate.py --cost` does; Hinata d5 b30 with its profile +
`ignore_play_profile`, 71,142 units/game, identical to perf 13; all rows in the same batches, `MTG_PGO=0`).** The ms
ratio is not reported: the box was shared with the other container at load 20-47 throughout, and perf 13 showed the
same games reading 4.03x-5.29x ms across three batches while the units ratio held.

| shape | OFF (= HEAD) units/game | ON (shipped default) | ON + fetch candidate |
|---|---|---|---|
| Flicker d5 b20 | 425,753 = **5.98x** Hinata | 411,597 = **5.79x** | 397,321 = **5.58x** |
| Flicker d3 b10 | 210,971 = 2.97x | 203,435 = 2.86x | 193,769 = 2.72x |

**Remaining cost, and what it means for the gate.** The fold removes 3.3% of the d5 b20 gate units (the fetch arm
6.7%); the gap to 3x is ~50%. Where the rest goes is unchanged in shape: ~80% of Flicker's gate units are mulligan
BOTTOM TRIALS (each a full searched game; perf 12: 79.5%), real games ~1.2x Hinata. Inside every searched game the
cost is main-phase plan width in the depth-1 lists inside rollouts (base plans 88.6% of rnest-1 units): a land choice
x a cast subset. What is left of that width after this pass, from the same dump: "a land + casts that draw nothing"
(35.5%) -- real choices (which land; which subset, and holding creatures for a Panharmonicon not yet out is a real
line); land-only (9.1%, one per land: a real option) and the idle pass (7.1%, kept by rule); the drawing-cast families (~21%) whose held drop
CAN take a drawn land. Two further folds were checked and NOT built:
* **"Land first + a drawing cast" dominated by its no-land twin** (8.0% + 1.4% of plans): NOT SOUND. The twin pays the
  drawing cast without the land, so the payer taps a land that the land-first line would have kept untapped (Wall of
  Blossoms {1}{G} paid with Breeding Pool when the Forest is still in hand, vs the Forest paying it and the Pool left
  for a blue spell after the draw). The land-first line keeps strictly more colour options after the breakpoint.
* **"Cast more" (a plan whose casts are a strict subset of another plan's with the same land)**: 2,058 of 7,739 base
  plans, but 1,721 of those have Panharmonicon in hand, where holding an ETB creature until it is out is a real line.
  Without Panharmonicon in hand the slice is 337 plans (3.3% of all plans): a heuristic narrowing, not a fold, and too
  small to propose.

**Proposals needing a USER decision.**
1. **Adopt the fetch candidate (`MTG_FLICKER_HOLD_FETCH_FOLD` default ON)?** Data above: a further 3.9% of the d5 b20
   gate units (5.79x -> 5.58x Hinata) and 6.6% at d3 b10, outcome-neutral on 440 games (gate seeds 0 turns, held-out
   d5 b20 0, held-out d3 b10 +1), every slower game recovering at d8 b0 (s9001 gi 25, s3003 gi 48, s7007 gi 30 -> T6 each). It is not a proven fold: its only
   unproven link is that the fetch's target is picked by the provider's colour-coverage rank at a different moment
   (before X instead of after it). Recommendation: adopt -- a human never holds a fetch while casting a spell that
   cannot draw, and the measurement shows no line lost.
2. **The gate is still a units question this pass cannot close** (5.79x at d5 b20 with the sound fold, 5.58x with the
   candidate; 3x needs ~50% less). ~80% is bottom trials. Under the USER rulings (no mulligan or keep-policy change; no
   play budget or depth cut; no 3x exception) the remaining levers are search cuts that shrink every searched game,
   trials included. None of the remaining width found in this census is a sound fold; what is left is real choice.


### Perf pass 15 (2026-12-21): the free-turn conjunct disarmed the rollout kill-only turn; after-turn land-count certificate

**Root cause.** The rollout kill-only turn (`MTG_LEAF_KILL_ONLY`: on a turn with no slack left, only lines that can
still kill are worth simulating) was disarmed on EVERY Flicker slack-0 turn by its free-turn conjunct: Acidic Slime
gives the deck the lock trait, and the turn-start hand certificate ("no free turn can follow") held on ~1% of states.
Census game seed 2010 gi 8 d5 b20 (`MTG_ROLLOUT_STATS=1`): slack-0 turns = 286,360 of 853,339 units (33.6%); the
first failing conjunct was `free_turn` on all 10,952 of them.

**Built (commit `5f9746b83`): the AFTER-TURN LAND-COUNT CERTIFICATE, `MTG_FREE_TURN_ENDSTEP_CERT`, SOUND, DEFAULT ON**
(per-job heurarm slot; `=0` is the before arm). After our main phase and combat, the end step can destroy at most
(1 + ETB doublers) x (end-step blinkers + Venser returns) lands, and 0 when no land destroyer is on our side or
returning. An opponent head holding more non-fetch lands than that, with a nonland in our hand, cannot be locked, so
no free turn can follow: the kill-only turn skips the candidate and the cutoff-turn blink crossing takes it. Class
gate: `deck_free_turn_hand_intact` AND every lock card is `etb_destroy_artifact_enchantment_land` or Venser's emblem
(an emblem already out refuses). Decks in the class: Flicker and **Prevent Damage** (its play moves; see below).
Files: `src/core/FreeTurns.h` (`AfterTurnCertArmed`, `EndStepLandStripBound`, `FreeTurnMayFollowAfterTurn`, the
after-turn audit), `src/core/GameState.h` (`deck_free_turn_etb_strip_only`, sizeof unchanged),
`src/runner/GoldFishRunner.{h,cpp}` (`DeckLockIsEtbLandStripOnly`), `src/ai/HeuristicArm.h`, `src/ai/TurnSolver.cpp`
(kill-only arming conjunct, `KillOnlySkippable`, the slack-0 diagnostic names the failing conjunct).

**Soundness checks.** Scenarios 843/843. `MTG_LEAF_KILL_ONLY_VERIFY=1` at d3 b0 (Flicker seed 9001 x6, PD x2): 11,554
forks, 0 mismatches. `MTG_FREE_TURN_REACH_AUDIT` after-turn UNSOUND 0 everywhere: the A/B batch 101,147,035 certified
of 108,330,242 checks (93.4%; the turn-start hand certificate holds on 36.5M of 231.8M, `hand_touched` 0). Census
game: same digest `70921957d7749f34` (win T7), units 853,339 -> 706,724 (-17.2%).

**Census (`perf15/cen4`, cert ON, Flicker d5 b20 s2002 x30 + d3 b10 s3003 x30, `MTG_FD_ORACLE=1
MTG_ENDSTEP_BLINK_STATS=2`).** searched-frame 0, overflow 0, etb-choose main-phase overflow 0, in-window unpinned
crossings fanned 0, **0 `[fd-diverge]`**, after-turn UNSOUND 0 (12,581,148 of 13,233,910 certified).

**A/B (`perf15/ab1`, one pooled batch, binary at `5f9746b83`, Release `MTG_PGO=0`, 8 threads, box shared).** The OFF
arm reproduces perf 14's shipped rows exactly (held-out d5 b20 s7007 `a3e4c7659e2feb68` / 26,803,473, s8008
`f3da4da124d751e3` / 30,718,189; d3 b10 s7007 `907d44c90c8695b3` / 13,918,879, s8008 `25aacdc0b0b8b6c4` /
15,107,009); Hinata's four gate rows identical to perf 13/14 in digest and units.

| row (60 games each) | units off | units on | ratio | turns (on - off) |
|---|---|---|---|---|
| Flicker gate d5 b20 s2002 | 30,651,836 | 23,450,662 | 0.765 | 0 |
| Flicker gate d5 b20 s3003 | 18,739,800 | 14,155,418 | 0.755 | -1 (gi 2: 7 -> 6) |
| Flicker gate d3 b10 s2002 | 14,429,949 | 11,001,372 | 0.762 | -1 (gi 33: 8 -> 7) |
| Flicker gate d3 b10 s3003 | 9,982,257 | 7,621,033 | 0.763 | 0 (byte-identical digest) |
| **Flicker held-out d5 b20 s7007** | 26,803,473 | 21,095,132 | 0.787 | -1 (gi 16: 7 -> 6) |
| **Flicker held-out d5 b20 s8008** | 30,718,189 | 22,415,829 | 0.730 | -2 (gi 10: 7 -> 6; gi 29: 6 -> 5) |
| **Flicker held-out d3 b10 s7007** | 13,918,879 | 10,788,365 | 0.775 | +1 (gi 30: 6 -> 7) |
| **Flicker held-out d3 b10 s8008** | 15,107,009 | 11,489,661 | 0.761 | 0 (byte-identical digest) |
| PD held-out d5 b20 s7007 | 2,267,648 | 2,258,381 | 0.996 | 0 (byte-identical digest) |
| PD held-out d5 b20 s8008 | 2,152,657 | 2,128,595 | 0.989 | 0 (digest moves) |
| PD held-out d3 b10 s7007 | 1,302,772 | 1,249,601 | 0.959 | 0 (byte-identical digest) |
| PD held-out d3 b10 s8008 | 1,166,390 | 1,110,463 | 0.952 | 0 (digest moves) |

Per deck: **Flicker -4 turns over 480 games (5 faster, 1 slower), units 0.765**; held-out alone -2 (d5 b20 -3,
d3 b10 +1), units 0.756 (d5 b20) / 0.768 (d3 b10). **Prevent Damage 0 turns over 240 games (0 / 0), units 0.979;
its digest moves on the two s8008 rows, so its smoke/regression GT moves under this commit (the parent's to accept).**

**The one slower game recovers at `--depth 8 --budget-ms 0` with the cert ON: s7007 gi 30 -> T6 in 71 s**
(`perf15/d8/r1`, searched-frame 0). It is a MULLIGAN BOTTOM shift, not a play decision the fold removed (`perf15/g30`,
single games at d3 b10 with `MTG_BOTTOM_TRIAL_TRACE`): the hand mulligans to 5 from Slime, Wall of Blossoms, 2x
Reflector Mage, Azorius Chancery, Thragtusk, Soulherder. OFF, the first (uncapped) trial, bottom id 34 (Slime +
Thragtusk), plays T7 and id 6 (Slime + Reflector) wins T6, so id 6 is kept and the game wins T6. ON, the cert changes
the searched play inside trial 34, which now wins T6; every later trial is capped at the incumbent (stop 5) and id 34
is kept. The kept hand then plays T7 at d3 b10 and T6 at d8 b0. Same seed and game as the hold-fetch candidate's
held-out slower game in perf 14 (also a recovery at d8 b0): this game's two bottoms are tied at T6 in the trials, so
any change to trial play can flip which is kept.

**The gate, units (seeds 2002 + 3003 pooled per shape, Hinata d5 b30 with its profile + `ignore_play_profile`,
71,142 units/game, all rows in the same batch).**

| shape | before (perf 14 shipped) | after (cert ON) |
|---|---|---|
| Flicker d5 b20 | 411,597 = **5.79x** Hinata | 313,384 = **4.41x** |
| Flicker d3 b10 | 203,435 = 2.86x | 155,187 = 2.18x |

ms in the same batch: 6.01x -> 4.73x (d5 b20), 2.79x -> 2.38x (d3 b10); not used for decisions because the box was
shared. 3x at d5 b20 still needs ~32% fewer units.

**Angles checked this pass and found null (for the record).** Units structure (census game, 107 decisions): one
searched decision per turn; the last ladder pass holds 83% of a decision's units, and decisions end below the 18,000
budget because the start gate refuses the next pass, so cutting a pass's work is mostly re-spent on the next pass.
(1) Generated vs evaluated: 450,684 per-pass list entries, 201,479 scored (45%); the rest are breakpoint variants
already declined before apply; enumeration itself is 3.0% of units, so lazy generation is an ms-only, generic
change. (2) Shared-prefix replay: NOT byte-identical: `ApplyPlanDirectBody` prices payment over the whole line
(`PlanPaymentPinScope`, `LineUnpaidCostScope`, `LineSeqScope`, `LineReducerCredit`), so a prefix's state depends on
the rest of the plan; `BpPrefixSnap` already covers the valid cases. (3) Per-plan profile: the dwarf call-graph report
did not finish in 80 min; perf 13's flat profile stands. Site split before the cert: rollout_step 28.6%,
greedy_fallback 25.0%, la_cand 23.6%, la_bp_wave 7.4%, fs_pre 7.0%, dead_cross 4.0%, enum_charge 3.0%. (4) Bottom
trials (census game, 21 trials, 95.6% of the game's units): the first trial is uncapped, 20 capped at stop 6 and none
won; units by trial turn T1 37.0%, T2 20.4%, T3 11.3%, T4 18.5%, T5 7.9%, T6 4.8%. A sound earlier stop needs a proof
that no line wins by `stop`; such proofs exist only at an unlimited budget, and a damage upper bound from T1-T3 is far
from tight (wins land T5-T7). Trial settings are USER-ruled off limits, so no policy change was considered. (5) Land
duplicates (perf 14 dump, 10,061 plans): 92.2% distinct by (land, casts, breakpoint axes); the other 7.8% are
breakpoint-variant repeats that are already cheap; the deck's lands all differ in type, entry or life cost.

**Next levers, not started.** (a) The other free-turn-gated turn-edge prunes (`NextTurnMayShareRound` sites in
TurnSolver) still use the turn-start hand certificate (~1% certified on Flicker); most are FS-line / leafless-probe
folds Flicker does not run (its ladder is H passes), so likely small. (b) Per-node work (perf 13's flat profile).

## Claude-play sweep
- commit: `a7c113233` (binary `build/scratch/claude/flicker-s8/mtg.sweep`; the hold-fetch default ON, before the Venser token fix)
- seeds: 99101..99118 games: 18 (Claude-play sweep: 18 Opus player agents, engine calls serialised on one lock at 1 thread)
- flags: 0 unresolved (1 raised, VERIFIED and FIXED in `02754e7af`)
- 99101 (VERIFIED, rules defect; FIXED `02754e7af`, A/B below): Venser +2 "Exile target permanent you own" never offered a TOKEN we
  own. `VenserBlinkTargetLegal` (SpellEffects.h) refused every definition-less permanent (every Bird / Beast token), in
  human play AND in the search, though CR 111.2 makes the token ours. It also left `FlickerTokenPointless` (the
  provider's token fold) as dead code. Repro: `--claude-play --seed 99101 --choices 1,0,1,0,0,0,0,0,0,10,0,0,1,0,0,1,0,0,1,-1,0,30,1,0,0`
  (T5 +2 target prompt). Not dominated: with Soulherder out, exiling a token buys a +1/+1 counter.
  Fix A/B (S8/S9, `build/scratch/claude/flicker-s8/vt/`): 200 held-out games (seeds 61001+gi, gi 0-199, d5 b20,
  profile, 1 thread), fix binary vs the a7c113233-equivalent arm: **net 0, 0 slower, 0 faster**; 7 of 8 chunk digests
  identical (chunk gi 75-99 plays a different line with the same win turns); units +0.17%. No slower game, so no d8 b0
  replay was owed. Full scenario suite on the fix binary: 863 passed, 0 failed.

| seed | search (d5 b20) | Claude | note |
|---|---|---|---|
| 99101 | 7 | 7 | the flag above |
| 99102 | 7 | 7 | |
| 99103 | 7 | 7 | |
| 99104 | 7 | 7 | |
| 99105 | 5 | 6 | Claude slower (its T2 fetch reshuffled) |
| 99106 | 8 | 8 | |
| 99107 | 5 | 5 | |
| 99108 | 7 | **6** | Claude KEPT the 7 the engine's default keep policy mulliganed (no keep table yet); keep policy is the USER's, not a defect |
| 99109 | 6 | 6 | |
| 99110 | 7 | 7 | |
| 99111 | 7 | 7 | |
| 99112 | 6 | 6 | |
| 99113 | 7 | 7 | |
| 99114 | 6 | 6 | |
| 99115 | 7 | 7 | |
| 99116 | 7 | 7 | |
| 99117 | 6 | 7 | Claude slower |
| 99118 | 7 | 7 | |

Every player also checked the state changes it saw against cards.json (blink returns, CR 603.3d end-step targets,
Soulherder counters, Panharmonicon doubling, Thragtusk ETB/LTB, fetch/shock life, Chancery bounce, Channeler modes) and
found no other defect. Several players noted that combat attacks with Birds of Paradise (0 power) and taps it. That is
legal, documented in Combat.cpp, and not a flag.

## Approved deferrals

USER 2026-12-19, verbatim: "3A. Those look good" -- group A of the Stage 6 deferral walk-through ("card text that does
nothing against the goldfish opponent"):
- **2.** Reflector Mage's cast-lock rider not modelled.
- **7.** Thassa's `{3}{U}: Tap another target creature` not modelled.
- **14.** Venser -1 is a no-op, never offered to the autonomous search (a human still sees it).
- **1.** Reflector Mage target pick = identity fold (largest opponent creature first).
- **20.** Channeler opponent bounce targets dropped from the search (superseded in practice by the item 29 ruling).

USER 2026-12-20, verbatim: "1. For the cache fix I agree that we should leave it off for now. My take is that, if it is a good idea in general, we should probably look at keeping it quality neutral by increasing the budget multiplier or whatever we need to do. Giving up a significant percentage of turns to make things faster is not worth it in isolation. 2. I suppose this is okay. The only weird part is the knowledge of the opponents hand, but I guess we are clairvoyant anyway... 3B. These are potentially deferrable, but I'm not totally sold on it unless we are very careful to make sure that we know immediately when these situations are encountered. (there is no way we can just keep running without addressing the problem) If not, I would rather implement them."
- **Cache pricing (`MTG_LADDER_GATE_HIT_PRICE`): stays OFF.** If it is pursued, the target is a QUALITY-NEUTRAL version
  (e.g. a larger budget multiplier for the priced gate, or whatever else keeps every held-out game's turn), not a
  speed-for-turns trade.
- **Q8 lock carve-out (`MTG_FLICKER_LOCK_CARVE`): kept ON.** USER notes the "opponent has no land in hand" condition reads
  the opponent's hand; accepted because the goldfish search is clairvoyant anyway.
- **Group B (items 4, 5, 6, Panharmonicon gaps): NOT accepted as plain deferrals.** Each must either be IMPLEMENTED or
  be made impossible to run past: the situation is detected the moment it can arise and the run stops (no warning that
  lets play continue). USER prefers implementing where that detection cannot be made airtight.

**Group B (items 4, 5, 6) -- what was done (2026-12-20, branch `flicker-panh`).** The `[panharmonicon] WARNING` is gone;
every gap is now either implemented or a HARD STOP (`EnterDoublerHardStop`, `src/core/SpellEffects.h`: one stderr line
naming the card and the gap, then `abort()`). Nothing in the Flicker 60 reaches a stop.
- **The review (one mechanism for every enter trigger, listed or not).** `CardDefinition::enter_doubler_reviewed`
  (derived at load, `CardDatabase.cpp` `EnterDoublerReviewFromJson`): a card is reviewed when all its keywords are on a
  reviewed list and either its oracle has no enter-trigger sentence ("when"/"whenever" + an "enter" word, bracket notes
  stripped; `EnterTriggerSentence`) or it is named in `src/cards/data/enter_trigger_doubler_review.json` with the reason.
  Reviewed today: the seven Flicker cards with an enter trigger (Thragtusk, both Walls, Acidic Slime, Reflector Mage,
  Aether Channeler, Azorius Chancery). Everything else with an enter trigger is unreviewed (301 of 1,074 cards). Three
  places stop on an unreviewed card beside a doubler:
  - deck setup, `GoldFishRunner::StampDeckTraits` -> `EnterDoublerDeckGate`: main deck plus the sideboard a game can
    reach (wish / Kaheera), so every entry point (runner, batch, analyzer, scenarios, viewer) refuses the deck;
  - the runtime net `EnterDoublerReviewNet`, at the top of `FireEtbWatchers` and in `FireOwnEtbTriggers`: an
    artifact/creature entering while a doubler and an unreviewed permanent share a controller. It reads the board, so a
    token, copy, wished-in or fixture-staged card is covered whatever its origin;
  - `scripts/analyze_deck.py --coverage-only` (`EnterDoublerReviewGaps`): a `partial` coverage gap, exit 1.
- **Item 4: route (b), every card.** Dragon Tempest, Scourge of Valkas, Lathliss, Puresteel Paladin, soulbond (Silverblade
  Paladin), Risen Reef, Celes, Breaching Dragonstorm, plus three more the audit found with the same shape (Sigarda's Aid,
  Amulet of Vigor, the snow / other-subtype enter watchers), the own-ETBs outside the wrapper (etb_dig cards, Tourach's
  kicked discard, kicked land-to-Island) and the imprints (Lens, Scepter, Anvil). No deck under `decks/` pairs any of
  them with Panharmonicon (Flicker is the only Panharmonicon deck), so each is a stop, not an implementation; implementing
  one means doubling it, testing it, and adding it to the review file.
- **Item 5: (a) where Flicker can reach it, (b) elsewhere.** A pending Aether Channeler / Brinelin record whose source
  leaves before or during the drain (a Channeler bouncing a second Channeler that entered with it, a Brinelin bouncing
  itself) still resolves (item 22 below). In `FireOwnEtbTriggers` an entrant that leaves between its own instances with
  instances left is a stop (the own-ETB body reads its entrant's slot throughout and cannot run sourceless); no reviewed
  card can remove itself. Review 2026-12-20: the loop re-finds its entrant by card number, so an entrant that left AND
  came back inside an instance would have been re-found as the new object and run the old object's remaining instances
  silently; a re-entry watch (`g_doubled_etb_reentry_watch`, flagged by the universal enter cascade) now stops that too.
  Implementing the general case with last-known information is not moderate (every own-ETB body reads its entrant's
  battlefield slot), and it is unreachable: the only ways in are a non-enter watcher removing the entrant mid-instance or
  an unreviewed card (champion, Vexing Devil, Fleshbag), which the net stops first.
- **Item 21 (USER 3D: fix): implemented.** `DrainPendingEtbBounces` takes an entry's consecutive Channeler records
  (same source, instances 0..n-1) as a group: every instance CHOOSES its mode and target first
  (`ChooseEtbChooseOneInstance`, each consuming its own pin digit / asking the human in turn, all from the same
  pre-resolution board, CR 603.3d / 700.2a), then they resolve in order (`ResolveEtbChooseOnePick`, a bounce re-checking
  its target, CR 608.2b). The search's per-instance digits are unchanged (one rank per instance, consumed in instance
  order); the TurnSolver digit layout's same-entry order fold stays complete (all instances now see one fixed list).
- **Item 22 (USER 3D: fix): implemented, Brinelin included (same drain, same rule).** Every pending record resolves
  wherever its source now is (hand, exile, library, graveyard; CR 113.7a). Review 2026-12-20: the first version
  (3559bdc6b) kept the records in ONE thread-local queue shared by every GameState on the thread and told "this state's"
  records from a discarded projection's by a per-object id (`ObjectIdentityTag`, fresh on every copy). That left the
  underlying defect in place: a projection that recorded an entry and was discarded before its drain left a record that
  the next drain on ANY state resolved if a card with that number was live there (a phantom trigger), a nested search's
  drain on a copy consumed the outer state's records, and a copy that legitimately carried a mid-resolution trigger fell
  back to the liveness rule. The records are now STATE: `GameState::pending_etb_bounces` (`PendingEtbBounce`, GameState.h;
  `sizeof(GameState)` 1952 -> 1976, the id is gone), recorded on the entering state and drained from it, so every copy
  owns its own and no drain can see another state's. The liveness test and the per-(source, instance) de-duplication
  (both guards against the shared queue) are deleted. A non-empty queue is mid-resolution: `AtCleanBoundary` rejects it,
  `BuildSimKeyBase` folds it value-gated (an empty queue folds nothing), and the four cache foreign-context guards read
  it off the state instead of the thread-local.
- **Item 6: route (b).** A non-empty cast-pinned tutor/name choice (`chosen_tutor`) on an entry with more than one
  instance stops in `FireOwnEtbTriggers`. Other per-cast pins (modal `etb_kx` axes, thread-local pins) are covered by the
  review: Aether Channeler, the one reviewed card with a per-instance choice, reads `g_etb_instance` per record.
- **Tests:** `test/unit/test_panharmonicon_hard_stop.cpp` 12/12 test cases pass (`mtg-test` built at ed46fc509; with `test_sea_bounce.cpp` 10/10 and `test_sea_gorger.cpp` 9/9, 1,948 assertions). Scenarios 840/840 PASS (in-state
  binary). Flicker 40 games (seed 9001, d3 b20, no profile, 2 threads), base `a89f4903b` vs this branch: avg 6.1500 both;
  total units 15,976,116 vs 15,976,137; all 40 game logs byte-identical. The +21 units are ONE game (gi 16): a London
  bottoming trial's T6 search (`MTG_DECISION_PROGRESS`), same chosen line. Attribution by elimination: items 4-6 alone
  (f9cbe490c) are byte-identical to base in units too; `MTG_ETB_DRAIN_STATS` over the 40 games counts 7,561,413 drained
  records, 0 whose source had left before the drain (the item-22 path never fires in Flicker), 0 repeated
  (source, instance) pairs, and 1,817,640 multi-instance Channeler entries -- so it is item 21 (both instances now choose
  from the pre-resolution board, which changes one search node's option work). The id version (3559bdc6b) and the
  in-state queue give identical units in every game, so the shared queue's leaks never touched Flicker play. Sea
  Creatures (Brinelin), smoke rows d0 s1001 200 games / d3 s1001 50 b10 / d5 s1001 100 b20 with its profile: units and
  every game log identical to base.

USER 2026-12-20 (second answer), verbatim: "3C: 8. It should be searched and then pruned as we have been working on. Otherwise these look good. 3D. I feel like we might be better off just fixing up some of these. I don't want too many deferrals that are like: "this was done wrong, but don't need to worry about it until later:."
- **Group C ACCEPTED except item 8:** items 3, 9, 10, 11, 15, 16 approved. **Item 8** (end-step blink default order,
  MV-descending): replace the fixed order with the searched-then-pruned dominance tiers built in perf passes 6-8, for
  both the in-window branch order and the beyond-horizon playout front (perf 9 agent).
- **Group D NOT deferred -- fix them:** 12 (blinked Aura/Equipment stays attached; Lens imprint of an animated land skips
  the exile watcher; game-log JSON omits END-step actions), 13 (viewer asks end-step targets at resolution instead of
  stack time), 19 (Venser exiling an Athreos-countered permanent skips ResolveAthreosExile), 21 (Channeler/Panharmonicon
  instances choose one after another instead of at stack time), 22 (a Channeler trigger whose source left is dropped).
  21 + 22 go to the Panharmonicon agent (same trigger mechanics as item 5); 12, 13, 19 to a follow-up rules agent.

USER 2026-12-20 (third answer, on group E), verbatim: "Same for group E. The more we can fix up now, the less trouble this will cause us later."
- **Group E NOT deferred -- fix both:** 23a (build the cross product of a tuple axis -- Channeler draw/Bird, Raggadragga,
  Brinelin, Venser emblem -- with the other subdecision axes: scry, tutor, sac_pins, ... instead of carrying the front
  tuple; measure its frequency and cost in Flicker as part of the fix) and 23b (count main-phase non-hand entries --
  put, reanimate, mid-main blink -- in the axis width).

No provisional deferral is awaiting sign-off any more. Being fixed: 4, 5, 6, 21, 22 (Panharmonicon agent), item 8 tier
order (perf 9), then 12, 13, 19 and 23a, 23b (follow-up agents, serial, once threads free up).

**Group D items 12, 13, 19 and items 10/15 for a human -- what was done (2026-12-20, branch `flicker-rules`).** USER,
verbatim: "3D. I feel like we might be better off just fixing up some of these. I don't want too many deferrals that are
like: "this was done wrong, but don't need to worry about it until later:."" / "Deferrals of clearly goldfish-inert effects
are one thing, but ignoring how the rules are meant to function is pretty much guaranteed to bite us sooner or later." /
"3B. ... unless we are very careful to make sure that we know immediately when these situations are encountered."
Every item is IMPLEMENTED; one sub-case is a hard stop (12a, a blinked Aura card), named below with its reason.
- **12a (blinked permanent = a new object).** `DetachFromLeaving` (SpellEffects.h) cuts every id-keyed link to a
  permanent that left: Equipment unattached (stays on the battlefield, CR 704.5n), Auras unattached and swept to the
  graveyard (CR 303.4d / 704.5m), the soulbond pair released (`SoulbondPartnerIndex` re-verified by number, so a returned
  partner read as still paired). `ApplyBlinkFiltered` (every blink: Displacer / Emiel's loop, Felidar, the end-step
  blinkers) calls it on the exile half, runs `ResolveAthreosExile` (the coin mark ends with the object) and sweeps
  orphaned Auras when it unattached one (only then: a blink with nothing attached is unchanged). Venser's +2 exile and the
  bounce (`ReturnPermanentToOwnersHand`: Aether Channeler, Reflector Mage, Sea) use the same helper (the soulbond link
  was missing there too) and the bounce clears the coin mark (`ClearAthreosMark`). Counters, damage, tapped-ness and
  every per-object flag were already reset (the return builds a fresh `Permanent`; checked: `ReturnExiledCardToBattlefield`).
  **SUPERSEDED 2026-12-31: a blinked Aura is modelled, the hard stop is gone.** Triple Triad reached it (a Triad-played
  opponent's Felidar Guardian beside our own Utopia Sprawl; its Stage 4 aborted). The returning Aura's host, and Utopia
  Sprawl's colour, are searched: `ChooseBlinkedAuraReturn` (SpellEffects.h), as a rank packed into Felidar's `chosen_x`, or
  the end step's ETB-choice digits for Venser. With no legal host the card stays in exile. The deck gate and the
  coverage gap went with it. History of the old stop:
  **Hard stop (fallback, with its reason):** blinking an AURA CARD (Felidar Guardian's "another target permanent", Venser's
  +2) would need the owner's host choice as it returns (CR 303.4f, or it stays in exile) -- a new SEARCHED axis on two
  cards, and no owned list holds a permanent-blinker and an Aura. `BlinkedAuraHardStop` aborts with a named error the moment
  one is exiled; `GoldFishRunner` `BlinkedAuraDeckGate` refuses such an owned deck before any game; `analyze_deck.py
  --coverage-only` (`BlinkedAuraGaps`) reports it as a `partial` gap.
  The 2026-12-30 full-smoke 2HG gate exposed a false positive: the setup-only reachable-rules probe unions the owned
  Flicker list with the dealt opponent pool, which can contain Rancor. Felidar Guardian targets a permanent we control
  and Venser targets one we own, so an opponent-owned Rancor is not a legal target merely because it is reachable.
  The union's trait scan now skips this
  same-controller deck gate; `SetupGame` still checks the owned list, and the runtime `BlinkedAuraGuard` still stops an
  actually blinked Aura. `test_flicker_rules.cpp` covers both the opponent-Aura pass and the owned-Aura refusal.
- **12b (Extraplanar Lens imprint).** The imprint now goes through `ExilePermanentFromBattlefield` (new generic single
  exile: detach, token ceases, exile, then `UnearthedLeftBattlefield`'s departure set -- revolt, LTB, refreshes,
  `ResolveAthreosExile`, `NoteCreatureExiledFromBattlefield`) and sweeps orphaned Auras; the entrant is re-found after.
- **12c (END step in the game log).** `GameEngine::EndStep` opens a LOG-ONLY "END" phase (`GameLogger::StartLogOnlyPhase`:
  nothing folds into the play digest while it is open, so every fingerprint / GT digest is unchanged) whenever the log is
  SAVED, mirrors the step's play events into it (`g_play_event_log_mirror`, ABILITY actions with card 0 and the event
  text; a local event sink is installed for the step when the viewer's is absent) together with the step's DRAW lines
  (every library -> hand card, `GameLogger::LogDrawLine`, read through the non-recording `Library::RawAt`),
  and commits it with the board after the step only when the step did something. Consumers checked: `ref_promote.py`
  (`PHASE_OF` skips unknown phases), the replay viewer (renders ABILITY text), the scenario harness (`ActionLines` shows a
  sourceless ABILITY's text). Fixture `flicker_rules_endstep_logged`.
- **13 + 10/15 (a human's end step).** `PerformEndStepTriggersHuman` (SpellEffects.h, entered from `PerformEndStepBlinks`
  only when `g_play_flicker_chooser` is set -- nulled in every search scope): (1) every blink trigger's target is asked
  first, from the beginning-of-step board, before any trigger or Venser return resolves (CR 603.3d); (2) when two or more
  of them will do something, the order is asked as `dig` "End step triggers (end-step trigger order)" -- which resolves
  next, repeatedly, -1 = the AI's order (the damage-trigger order's shape, tools/play/DECISIONS.md); (3) they resolve in
  that order, a blink whose target is gone or already blinked doing nothing (CR 608.2b). Viewer panel (`index.html`),
  claude-play note (`main.cpp`), DECISIONS.md rows updated. The autonomous path is the same code as before (returns
  first, per-ordinal ranks); the Flicker before/after below shows it unchanged.
- **19 (Athreos).** `ResolveAthreosExile` also finds the card in Venser's delayed-return store
  (`exiled_until_end_step`), so a coin-marked permanent exiled by Venser's +2 returns at once under Athreos's controller
  and the delayed return finds nothing. Audit of every battlefield -> exile route: the blink, Venser, the Lens imprint, a
  champion's exile, Skyclave Apparition, the until-leaves exile, Archdruid's Charm and Geist's end-of-combat token exile
  now run it (the others already did).
- **Residuals (stated, none reachable by a list under `decks/`):** (i) the blinked-Aura-card hard stop above; (ii) a
  coin-marked permanent that goes from the battlefield straight to a LIBRARY would keep its stale number in
  `athreos_coin_ids` (death, exile, blink and bounce now all clear it). The engine has no battlefield -> library route
  for a creature except a graveyard replacement (Progenitus' shuffle), and no Athreos list holds one; a robust
  alternative is a clear-on-enter in the universal enter path, not done here;
  (iii) the human order prompt covers the end-step triggers this resolver owns (Venser returns + the blinkers);
  other beginning-of-end-step triggers (none in Flicker) keep their fixed order.
- **Tests:** `test/unit/test_flicker_rules.cpp` (10 cases, all pass; the full `mtg-test` 4,952 / 4,952); scenarios 841 / 841 (with the new `flicker_rules_endstep_logged`); `audit_viewer_decisions.py`
  Flicker 12-game sweep: 5h PASS; Flicker 40 games (seed 9001, d3 b20, profile absent, 2 threads) before = after: avg 6.3750 = 6.3750, units
  17,852,221 = 17,852,221, 0 of 40 games with a different (win turn, units), 0 game logs differing outside the new END
  entries (101 END entries, 79 END DRAW lines); 12 games each (same settings, `--ignore-play-profile`) of Gods (Athreos), Accomplished Alchemist, Extra Turns and
  Eldrazi Displacer Flicker (Auras + creature blinkers; not stopped by the deck gate): avg 5.7500 / 5.0833 / 4.8333 /
  4.1667 and units identical before and after, 0 games and 0 logs differ.

**Items 23a/23b + residuals -- what was done (2026-12-20, branch `flicker-search`).** USER rulings in force: group E
"Same for group E. The more we can fix up now, the less trouble this will cause us later."; on search cost "Essentially
my take for flickering is that we should usually have 1 option and sometimes have 2 options. We should almost never have
more than that." / "So essentially our goal here is to make these decisions close to as easy for the search as they are
for the human." (folds keep the menus small; they never excuse an unfindable line).
- **23a (the cross product).** The SEARCHED CAST-TRIGGER TARGETS block of `AppendSubdecisionAxes` (TurnSolver.cpp) moved
  from among the axes to after the last eager axis (`post-prophets-combat`). It now fans EVERY plan without a tuple, a
  variant on any other axis included; only breakpoint rank variants (`bp_choice >= 0`) are skipped, because the deferred
  wave walker opens every tuple clone at rank 0 (int#4 section above). No earlier axis sees a tuple clone, so each
  combination is built once. Lazily held fans (put-back / Ponder / look-top / Prophets / pay-draw) whose base the tuple
  would vary are materialised first. The Ulamog rank's width is one helper (`UlamogCttWidth`) read by the block, the
  census and the materialisation. No new fold was needed: Channeler's two modes per instance, the same-entry order fold
  and the post-apply dedup keep each menu at 1-2 options per Channeler.
  - **How often it fired (census `MTG_TUPLE_CROSS_STATS`, diagnostic, old binary = HEAD 39dd17c2e + census only):**
    Flicker 40 games (seed 9001, d3 b20, profile absent, 2 threads): **115,832 plans had an unfindable tuple** (Azorius
    Chancery bounce variants 85,824; dig/no-dig twins 30,008), vs ~1.07M base plans that were crossed. New: 0 left
    front-only (125,436 such variants now crossed). Other decks (8 games each, same settings; plans now crossed that
    the old code left front-only, from the new binary's census): Boars 24 (combat pins x Raggadragga), Unpredictable
    Cyclone 1,648 (Brainstorm put-back 1,051, Ponder 198, fetch land-search pins 399, each x Ulamog), Extra Turns 529
    (land-search 110, dig 419), Blood Sun 1,917 (Karoo bounce x Ulamog); Sea Creatures and Keep Mana 0. Every deck's
    residual is 0. (The old binary's own census over-counts the Ulamog decks: it read any Ulamog plan as live even at
    width 1, and it could not see lazily held fans.)
  - **Fixtures.** `test_flicker_rules.cpp` "Flicker 23a: a Karoo bounce variant carries the Channeler's mode tuple" (T5:
    Island, Island, Plains; hand Channeler, Azorius Chancery, Forest; the enumeration holds Chancery-returns-the-other-land
    x Bird). The same board as a scenario under the census: old binary 49 front-only bounce plans (the T5 root frame
    among them), new 0. The menu is the same at every depth and budget, so the line is findable at d8 b0. No board was
    found where that crossed line is the only kill (none of the 40 Flicker games changed its win turn), so there is no
    win-turn scenario for 23a.
  - **Cost (Flicker d3 b20, 40 games, before -> after):** avg 6.3750 -> 6.3750; units 17,852,221 -> 17,874,885
    (+0.13%); 28 of 40 games' units moved, no win turn moved, 0 game logs differ; wall 22m36s -> 22m22s. d5 b40 40 games:
    avg 6.2750 -> 6.2750; units 32,979,557 -> 32,943,330 (-0.1%); 29 games' units moved, no win turn moved, 0 game logs
    differ; wall 41m16s -> 38m53s. No game got slower in turns, so there was nothing to root-cause at d8 b0.
  - **Other tuple-axis decks (8 games each, d3 b20, seed 9001, before -> after):** Boars 5.1250 = 5.1250, units 84,336 ->
    84,446; Sea Creatures 5.7500 =, units identical; Blood Sun 4.3750 =, units 6,748,065 -> 6,709,377 (-0.6%); Unpredictable
    Cyclone 4.0000 =, units 380,324 -> 403,086 (+6.0%: its lazy Brainstorm / Ponder fans are now materialised and crossed
    with the Ulamog rank); Extra Turns 5.0000 =, units 55,921 -> 56,344 (+0.8%); Keep Mana 5.6250 =, units identical. No
    win turn moved in any deck; 0 game logs differ.
- **23b (non-hand entries).** `NonHandEntriesOf` counts the main-phase entries that are not a hand cast -- Aether Vial,
  Bronze, put-from-hand, a graveyard cast, Eternalize, Pod, a graveyard play, Garth, a blink activation, a Felidar-style
  ETB blink, a reanimation, a tutor to the battlefield -- in the Channeler, Hullbreaker/Brinelin, Raggadragga widths and the
  Channeler digit layout. Counting alone did not make the Vial line findable: a non-cast entrant's recorded enter choice
  (`pending_etb_bounces`) was drained only after a CAST, so a Vial-put Channeler chose at the next turn's untap, outside
  the plan's pin and a turn late (the Bird stayed summoning-sick). Both worlds now drain after the Vial put (after the legend
  rule, as a cast does) and in the trailing activation pass (each iteration and after it). Fixture
  `flicker_channeler_vial_put_bird` (Vial at 3, Channeler put on T5, opponent at 3): T6 kill; old code T7, at d3 b100 and
  at d8 b0.
- **Residual: Athreos coin mark through a library (CR 400.7).** `ClearAthreosMark` now runs on the graveyard -> library
  replacement (Progenitus) and on every battlefield entry (`FireEtbWatchers`, the universal enter cascade), so no stale
  number survives. Unit test "a coin mark never survives a trip through a library" (fails on the old code: the re-entered
  creature returned from the graveyard under the stale mark).
- **Residual: the human end-step trigger order covers only Venser's returns and the blinkers -- ASSESSED LARGE, not
  changed; raised for the USER.** (DONE 2026-12-21: every kind, see "Human end-step trigger order, all kinds" below.) `GameEngine::EndStepBody` resolves about fifteen beginning-of-end-step trigger kinds in
  a fixed order, each its own function kept in lockstep with `TurnSolver::SimulateEndAndStartNextTurn`: Zhur-Taa ping,
  Athreos coins, `exile_at_end` tokens, Unearth exiles, delayed sacrifices (Soulstoke), delayed returns (Ilharg), Berserk
  destroy, Firecat self-sacrifice, Ocelot Pride token, Pyrohemia, the blinks + Venser returns (the only ones with a human
  order prompt, `PerformEndStepTriggersHuman`), Manabond, Maze's End, Abiding Grace, Reaper from the Abyss, Sire discard,
  Wilderness Reclamation. Generalising the prompt needs a trigger-item model for the human path (one record per pending
  trigger with its source, intervening-if snapshot and resolver), each kind's intervening-if re-checked at resolution, and
  a fixture per kind; the autonomous order stays. Decks holding two or more of these kinds outside Flicker: Creature Burn
  (Ball Lightning / Hellspark / Spark self-sacrifices, Hellspark unearth), Red Elementals (self-sacrifices, Soulstoke,
  Thunderkin, unearth), Morph (Berserk + Firecat), Shadowborn (Reaper + Sire). In each the kinds commute today (no order
  changes the result), so a human loses no line, only the CR 603.3b choice itself.
- **Item 5 (viewer audit: a `dig` with no card).** A sweep that logs every decision (`logs/flicker/fs-digwho.py`, 12
  games, seed 9001) shows ONE `dig` source in Flicker: "End step triggers (end-step trigger order)", the order prompt
  `PerformEndStepTriggersHuman` asks when two or more end-step triggers will act (seen: Teleportation Circle + Venser's
  return, turn 7). The surfacing is right (CR 603.3b). The gap was the tool's: the source names no card, and the
  manifest called the prompt "not an expected type". `scripts/audit_viewer_decisions.py` now attributes `dig` to every
  `endstep_blink_target` card (`expected_for_card`) and soft-gates it (`STATE_GATED_TYPES`: needs two live triggers at one
  end step). Rerun: expected types now include `dig`, observed include it, "5h PASS".
- **Tests:** `mtg-test` 4,954 / 4,954 (also on the final binary, after the `UlamogCttWidth` refactor, which plays
  identically to the measured one: same units in all 8 games of each of the six other decks); scenarios 842 / 842 (with
  `flicker_channeler_vial_put_bird`).

## Human end-step trigger order, all kinds

(2026-12-21, branch `flicker-trigorder`.) USER rulings in force: "Deferrals of clearly goldfish-inert effects are one thing,
but ignoring how the rules are meant to function is pretty much guaranteed to bite us sooner or later." / "Same for group
E. The more we can fix up now, the less trouble this will cause us later." / "3D. I feel like we might be better off just
fixing up some of these. I don't want too many deferrals that are like: "this was done wrong, but don't need to worry
about it until later:."" So the residual above (the human order prompt covered only Venser's returns and the blinkers)
is fixed for every beginning-of-end-step trigger a person controls.
- **The model (`src/core/EndStepHuman.h`, `PerformEndStepHuman`).** `GameEngine::EndStepBody` calls it INSTEAD of the
  fixed sequence when `EndStepHumanOrders()` (`g_play_flicker_chooser` set, not a tap speculation; null in every search
  scope). (1) COLLECT one trigger item per pending trigger from the board as the step BEGINS (CR 603.2 / 603.3): kind,
  source, the object a delayed trigger tracks; an intervening-if trigger exists only if its condition holds then (CR
  603.4: Ocelot Pride's family, Pyrohemia, Reaper's morbid). (2) Every stack-time choice, in the AI's order, before any
  trigger resolves (CR 603.3d, 601.2b-c), with its unchanged prompt: Athreos's coin target, each blink's target or none,
  Abiding Grace's mode and target, Reaper's target. (3) THE ORDER (CR 603.3b): the existing `dig` "End step triggers
  (end-step trigger order)" (which resolves next, repeatedly, -1 = the AI's order), asked only while two or more
  DIFFERENT live triggers remain (kind, source and target; identical triggers are interchangeable, so two Ball Lightnings
  never ask). (4) Resolution in that order: each kind runs the SAME per-trigger body as the fixed sweep (extracted, shared
  helpers: `ResolveEndStepUnearthExile`, `ResolveEndStepDelayedSacrifice`, `ResolveEndStepDelayedReturn`,
  `ResolveEndStepAttackedDestroy`, `ResolveEndStepSelfSacrifice`, `ResolveEndStepTokenTrigger`,
  `SacrificeNoCreatureSourceAt`, `PutAthreosCoinOn`, `MorbidDestroyAt`, `ExileEndStepTokenAt`,
  `ResolveEndStepUntapAndBankOnce`; Manabond and Sire take a per-call copy count), with the intervening-if checked again
  (Pyrohemia does nothing once a creature is on the battlefield; Ocelot, Reaper) and every target re-checked (CR
  608.2b): an object that LEFT the battlefield during the step is gone even if a blink brought it back as a new object
  (CR 400.7) -- recorded through `t_endstep_left_objects` (a human-only pointer read in `FireLeavesBattlefieldTriggers`)
  plus a board diff after each trigger (a token exile or a Pyrohemia sacrifice fires no leave trigger); a Grace return
  whose card left the graveyard does nothing.
- **Kinds covered (16, every one `EndStepBody` resolves):** Athreos's coin, a Twinflame copy's exile, unearth's exile,
  the delayed sacrifice (Soulstoke / Thunderkin), Ilharg's delayed return, Berserk's destroy, the self-sacrifices (Ball
  Lightning, Spark / Hellspark Elemental, Blistering Firecat), the end-step token makers (Ocelot Pride, Resplendent
  Angel, Brightcap Badger, The Mycotyrant), Pyrohemia, Venser's returns, the blinks (Teleportation Circle, Soulherder,
  Thassa), Manabond, Abiding Grace, Reaper from the Abyss, Sire of Insanity, Wilderness Reclamation. Not triggers, so not
  ordered: the end-of-turn loyalty fold, Zhur-Taa's mana-ability ping (both before the triggers, as before), the Maze's
  End off-main win (checked after each Manabond and after the last trigger) and the legend-rule SBA.
- **One prompt, not two.** The Venser + blinker prompt (`PerformEndStepTriggersHuman`, SpellEffects.h) is deleted; its
  logic is the blink and Venser kinds of the general model (same prompts, same labels). The Reaper, Athreos and Grace
  prompts moved from resolution to stack time (same type and source text, so a saved reference's answers still align by
  identity; an order prompt a reference predates is answered with its default = the AI's order).
- **The AI's order = the autonomous order.** The items are collected in `EndStepBody`'s fixed order, so a person who
  takes every default plays the step the engine would (unit-tested per kind). Defaults differ from the fixed resolver in
  one deliberate way: a target is now chosen as the trigger goes on the stack, so in a mixed board (Reaper beside a blinker
  aimed at the same creature) Reaper's default target may be blinked first and the destroy does nothing -- the rules
  result; the fixed resolver picks at resolution. No list holds such a pair.
- **Autonomous play unchanged (proof).** Before = HEAD `d0c90999d` built Release (`mtg.trig-before`), after = this change; seed 9001, d3 b20, 2 threads, saved game logs (so the log-only END phase runs too): Flicker 12 games (profile absent) avg 6.4167, units 4,688,934 = 4,688,934; Creature Burn 80 games avg 4.7500, units 768,610 = 768,610; Red Elementals 80 (`--ignore-play-profile`: its value_play depth refuses `--depth`) avg 4.3500, units 410,832 = 410,832; Morph 80 avg 3.8875, units 375,379 = 375,379; Shadowborn Apostle 80 avg 4.6750, units 1,938,891 = 1,938,891. **0 games with a different (win turn, units), 0 of 332 game logs differ.** The logs exercise the kinds: self-sacrifices 78 / 99 / 8 (Creature Burn / Red Elementals / Morph), unearth exiles 10 / 8, delayed sacrifices 36 (Red Elementals), Reaper 1 and Sire 3 (Shadowborn), end-step blinks 47 (Flicker). Scripts: `logs/flicker/trig-ident-run.sh`, `trig-ident-cmp.py`.
- **Tests.** `test/unit/test_endstep_human.cpp` (new, 4 cases, 597 assertions): one subcase per kind (Athreos, token exile, unearth, delayed sacrifice, delayed return, Berserk, self-sacrifice, Ocelot Pride, Pyrohemia, Venser, blink, Manabond, Abiding Grace, Reaper, Sire, Reclamation) -- with every default the human end step leaves exactly the autonomous end state and raises no order prompt; two Ball Lightnings raise none (interchangeable); Hellspark unearthed asks once and ends in exile either way; Sire + a blinked Wall of Omens (order decides the hand: 0 cards blink-first, 1 card Sire-first); Pyrohemia + Venser's return (the intervening-if re-checked: Venser first keeps Pyrohemia) and Ocelot without life gained (no trigger); Reaper's target blinked first is a new object (the destroy does nothing) vs Reaper first (the Wall dies, the blink has no target). `test_flicker_rules.cpp`'s two human end-step cases now drive `PerformEndStepHuman` and pass unchanged. Full `mtg-test` 4,958 / 4,958; scenarios 843 / 843. `audit_viewer_decisions.py` (`ENDSTEP_TRIGGER_PARAMS`: `dig` attributed to every end-step trigger card, soft-gated except Manabond's own yes / no), 12-game sweeps: Flicker (empty profile), Creature Burn, Red Elementals, Morph, Shadowborn Apostle all "5h PASS" (`dig` observed in every sweep). Reference replay (`viewer_protocol_check.py --strict`, the 168 references of Creature Burn, Red Elementals, Morph, Shadowborn, Gods, Keep Mana, Maze's End, Lifegain Heliod Combo, Critter Lifegain, Boars, Prevent Damage, Eldrazi Displacer Flicker): before 90 ok / 78 repaired, after 87 ok / 81 repaired, 0 drift either way; the three that moved (Red Elementals s5_gi4, s7_gi6, s9_gi8) meet the order prompt they predate (an unearthed Hellspark's two triggers) and replay to their recorded win turns with its default.
- **FIXED 2026-12-21 (branch `flicker-pyro`): the autonomous intervening-ifs are read as the step BEGINS (CR 603.4).**
  The fixed sweep used to check Pyrohemia's "if no creatures" and Ocelot Pride's family's "if you gained life this
  turn" (incl. Resplendent Angel's 5) at their own positions, after the earlier sweeps, and scanned the board for their
  sources there: a creature an earlier trigger removed (Firecat / Ball Lightning self-sacrifice, Soulstoke sacrifice,
  token exile) made a Pyrohemia with no trigger sacrifice itself; life an earlier trigger gained (an Athreos-returned
  creature entering beside Soul Warden) armed an Ocelot trigger that never existed; a Pride sacrificed earlier lost a
  trigger it had. Now `SnapshotEndStepIfTriggers` (SpellEffects.h) records which of these triggers exist (source
  m_number + definition) at the top of the step, beside the Grace / blink / morbid snapshots and BEFORE the Zhur-Taa /
  tap-pinger sweep (a mana / tap ability used with priority, after the triggers have triggered); the executor
  (`EndStepBody`), the rollout twin (`SimulateEndAndStartNextTurn`) and the human end step (`PerformEndStepHuman`
  collects these two kinds from it) all use it, and each resolution re-checks the condition (Pyrohemia: no creature
  now; Ocelot: the monotone counter). Audit of every `EndStepBody` kind: the only intervening-ifs are Pyrohemia,
  Ocelot's family and Reaper (already snapshotted, `SnapshotEndStepMorbidTriggers`); Berserk's "if it attacked" and
  Ocelot's city's-blessing clause are resolution-time conditions (correct as they were); the rest have no "if".
  Tests: `test_endstep_human.cpp` +5 cases (executor, rollout and human-defaults each): Pyrohemia kept when Ball
  Lightning's own sacrifice / a delayed sacrifice + token exile resolve first; snapshot + re-check in both directions
  (creature enters before resolution -> kept; creature at the snapshot leaves -> no trigger); Ocelot with no gain at the
  snapshot makes no Cat, a Pride entering after the snapshot has no trigger, a Pride sacrificed first still makes its
  Cat, life gained by an Athreos return beside Soul Warden arms nothing. Play: no list holds Pyrohemia or an Ocelot-family
  card together with an earlier end-step kind, so identity is expected and measured: Prevent Damage 40 games (seed 9001,
  d3 b20, suite profile + `--ignore-play-profile`) avg 5.5500, units 1,373,272 = 1,373,272; Flicker 12 games avg
  6.4167, units 4,688,934 = 4,688,934; 0 games and 0 of 52 game logs differ, against both the pre-change binary and
  `d0c90999d` (scripts `logs/flicker/pyro-ident-run.sh`, `pyro-ident-cmp.py`). Full `mtg-test` 4,962 / 4,962;
  scenarios 843 / 843.

USER 2026-12-19 on the Bird "visible clock" prune (item 24's follow-up), verbatim: "Yeah, I think we should only bother
if there is a cost to cut. I will say that in real play I almost always use draw, hence why I mentioned the prune in the
first place. The Bird is pretty weak, overall. (the best effect in real play is probably the control one in bouncing
opponents creatures that is not relevant in real play, but the draw is good as a flexible alternative when you don't need
the bounce)" -> build it only if the perf profile shows a Channeler cost to cut.

## Stage 4/5 verdicts

(pending)

### Suite entry: NO 3x exception (USER ruling, 2026-12-21)

USER 2026-12-21, verbatim: "To be clear, I don't want to make an exception for the suite entry without a lot more effort. Exceptions should be very rare as my goal is to have almost all decks notably faster than Hinata after the keep table is active."

- The recommended one-off 3x exception is **rejected**. Flicker (5.98x Hinata in units at d5 b20, 2.97x at d3 b10) does
  not enter the suite until its cost is brought down. Getting it there is the first goal, ahead of both generators.
- Mulligan/keep policy stays untouched (USER 2026-12-05: "Search cuts cut the cost of mulligan trials so I reject that
  premise."). The route is search/perf work on the bottom trials (79.5% of units) and on per-node cost.
- The target is not just "under 3x": after the keep table, Flicker should be notably faster than Hinata.

USER 2026-12-21, verbatim (same topic): "And getting just close to Hinata in normal play is not great because Hinata is extremely slow. That is why it is used as a benchmark with 3x when bottoming costs tend to be over that. I don't want a whole lot of decks as slow as Hinata is."
- Flicker's real games (excluding bottom trials) run about **1.2x Hinata**. That is a target too, not an acceptable floor.
  The cost push covers per-game play cost as well as the bottom trials.

### Stage 4a provider, part 2: d8 b0 recovery of arm G (2026-12-21)

Arm G = `MTG_FLICKER_AL_BASE=0 MTG_FETCH_RANK_PIPS=1` (DeckProvider base + colour-need fetch ranking), binary
`prov2/mtg.hooks`, scratch `build/scratch/flicker/prov2/d8g` (two box_lane jobs, 2 threads each, MTG_RSS_CAP_GB=8).

| game | AL base d5 / d8 b0 | G d5 / **G d8 b0** | recovers? |
|---|---|---|---|
| seed 9001 gi 6 | 6 / 6 | 7 / **6** | yes (92 min, 41.6M units) |
| seed 3003 gi 24 | 6 / 6 | 7 / **6** | yes |
| seed 3003 gi 55 | 7 / 7 | 8 / **7** | yes (AL is also T7 at d8 b0) |
| seed 9001 gi 25 | 6 / 6 | 6 / **6** | yes (plain DeckProvider base stayed T7 at d8 b0) |

0 `[fd-diverge]`. Every G slower game recovers, so arm G (-22 turns / 220 games, 25 faster / 3 slower, units 1.000x)
meets the adoption bar. **USER decision pending:** ship FlickerProvider on the DeckProvider base with the pip-ranked
fetch (then delete the Stage 4a levers per logs/flicker/provider2-handoff.md step 3).

### Provider base + Flicker fetch ranking (USER ruling, 2026-12-21)

USER 2026-12-21, verbatim: "1. I assume that yes we do want the generic base and with its own fetch ranking. The ranking shouldn't be too difficult as you can just prioritize fetching shocks (or Spara's Headquarters if no mana is needed this turn) and getting the first Green White Blue in that priority order and then the second green white blue. Naturally what you fetch should depend on need for this turn and lands you have in hand."

- FlickerProvider moves to the DeckProvider (generic) base; the AntiLifegain base and the Stage 4a per-hook levers go.
- The fetch ranking is Flicker's OWN (not the engine-wide pip ranking of arm G): shocks first (Temple Garden, Breeding
  Pool), or Spara's Headquarters when no mana is needed from the fetched land this turn; colour order G, W, U for the
  first source of each colour, then the second G, W, U; driven by this turn's need and the lands in hand.
- Measured against arm G (pip rank) and the current AL base; if it measures worse, root-cause and propose an amendment.

### Hold-fetch fold (`MTG_FLICKER_HOLD_FETCH_FOLD`): USER ruling, 2026-12-21

USER 2026-12-21, verbatim: "3. That seems to make sense to adopt then. It's unfortunate it had one slower game, though, but its only at depth 3 which is less crucial and there are likely some clairvoyance lines causing issues. Possibly we should do a larger test at play settings first."
- Adopt in principle, after a LARGER held-out test at play settings (d5 b20): the fold arm vs no-fold on top of the
  USER's fetch ranking, fresh seeds, then default ON if net <= 0 and every slower game recovers at d8 b0.

USER 2026-12-21, verbatim (fetch ranking): "We should be pruning fetch targets not just ordering the,." On flicker-fetch
`cdf51c9f8` every autonomous fetch path offers ONE target (FetchTopPickOnly / provider width), the ranking choosing it;
open follow-up: whether a dominance prune keeping 2 where neither target dominates is wanted
(docs/design/handoff-flicker-2026-12-21.md, open question 3).

### Hold-fetch fold: gi 85 root cause, the amendment, re-measured (S8, 2026-12-27)

**Root cause of 61086 gi 85 (T6 with the fold vs T5 without, at d5 b20 AND d8 b0).** S7's lead (Misty and Heath
treated as interchangeable at T1) was not it: the fold matches twins per distinct hand land, and the two arms already
differ in the opening hand. Flicker has no keep table yet, so the mull-to-5 bottom is chosen by playing every
candidate bottom out as a full game (`MTG_BOTTOM_TRIAL_TRACE=1`): bottoming Misty Rainforest + Teleportation Circle
(trial id 19) wins T5 without the fold and does not win by T5 with it, at d5 b20 and at d8 b0, so the fold arm keeps the
next-best bottom (Forest + Circle, T6). Replaying the id-19 hand in both arms (`--claude-play --choices 0,0,1,1,3
--choices-then-auto`; OFF T5, ON T6) diverges at T2's first main, and the line the fold deletes is OFF's **T4: hold
Windswept Heath (the only land in hand) and cast Birds of Paradise**; Heath is played on T5 for Acidic Slime and the
lock. Holding the fetch keeps the library unshuffled through T4's end-step draw (Aether Channeler) and T5's draw
(Acidic Slime). The twin "play Heath; cast Birds" cracks Heath at T4, and the crack SHUFFLES the library (CR 701.19),
so its later draws differ. The fold's proof covers the "never plays a land this turn" branch with "any 'play L; cast X'
dominates it", which holds for a plain land but not for a fetch: the fetch's shuffle is a second effect the held line
avoids. The search sees the real library order, so this is the clairvoyance effect the USER suspected, but it is the
engine's own game model, and the line was unfindable at every budget.

**The amendment (commit 88be04e5d; `FlickerHoldLandFoldArmed` (F1)/(F2), `FlickerFetchTopInvariant`).**
- (F1) A fetch is admitted only when the hand also holds a plain land the fold admits. Then "play L; cast X" plays no
  fetch, shuffles nothing, keeps every fetch in hand, and dominates the never-played branch exactly as for plain lands.
- (F2) The fetch played later this turn: its twin cracks before X and the held line after X. The library is identical at
  both cracks and the shuffle keys on the same ordinal, but `FlickerFetchOrder` re-reads `need` and the pip state, which
  X moves. A fetch is admitted only when its top target is the same under every need/pip state: every legal target
  enters untapped (Spara's Headquarters flips the tier with need), and the top by (shock, colour slots, name) makes every
  colour any other target makes (pip gain is monotone in the colour mask).
- Unit tests: `test/unit/test_flicker_fetch_rank.cpp` (two new cases: the invariance test, and admission with the gi 85
  T4 shape declined, a plain Forest beside it armed, and Spara in the library declined).

**Re-measure (same 400 held-out seeds as S7: d5 b20, seeds 61001+gi, gi 0-399, profile, one pooled 1-thread batch,
`build/scratch/claude/flicker-s8/ab/`).** Only the amended ON arm was re-run. The OFF arm is S7's, and it is reusable
because the amendment touches only flag-ON code: a 25-game OFF control chunk in the same batch reproduced S7's OFF chunk
exactly (digest `5fae0d664420f15e`, 4,899,888 units).
- Amended ON vs OFF: **400 pairs, net 0, 0 slower, 0 faster; all 16 chunk digests identical to OFF**; 251,800 vs
  252,015 units/game (**-0.09%**); ms 46,786 vs 48,240 (box-contended, not gated).
- Amended vs the first version: 61086 gi 85 T5 (was T6), 61159 gi 158 T7 (was T6 -- the first version's one faster
  game, which came from the same unsound shortcut). The first version's -3.7% came almost entirely from the unsound part
  (fetch-only hands).
- **61086 gi 85 at d8 b0, amended fold ON: T5, recovered** (its bottom trials now match OFF's exactly).
- Bar: net 0 <= 0 and no slower game, so **the default is ON** (the USER's 2026-12-21 ruling covers it;
  `EnvOn("MTG_FLICKER_HOLD_FETCH_FOLD", true)`). It is a sound fold that saves very little; it plays identically to OFF
  on this sample.

### Item 8 end-step blink order: USER ruling (2026-12-21)

USER, verbatim: "My take here is that we should evaluate the situation and make a call on the order. If the lock is
near completion then we should include a target that advances it and if it is far off we should drop that route.
Thragtusk should probably always be one of the options if it is out, but for the walls it depends a bit on how much we
need cards. If we have land drops and cards to drop it may be relatively low value to flicker. Similarily the bird
token is worth considering when we have no Thragtusk and it increases our clock. Otherwise it is dropped."

Reading: neither `mv` nor the committed tier order is adopted as such; the end-step blink targets get a situational
prune in `FlickerProvider` (lock target when the lock is near completion; Thragtusk always when out; walls only when
cards are needed; the Channeler Bird only with no Thragtusk out and when it adds to the clock), applied to the in-window
branch order and the playout front alike, searched over what it admits. To do (Codex): concrete definitions shown to the
USER, build, measure against `mv` / committed on the Perf pass 10 shapes, d8 b0 recovery. Open: `mv` as the interim
default until then (committed order stays until answered). Handoff: `docs/design/handoff-flicker-2026-12-21.md`.

### Fetch ranking order: USER ruling (2026-12-21)

USER, verbatim: "If we have no shock that works for a colour then it means we have them in hand. We don't particularly
need more than 2 of each colour so I don't think there is much of a concern there. My take here would be to priortize
castability first, shocks second and next colour in the list third."

So the ranking is castability this turn first (N1/N2/N3; Spara's Headquarters when nothing is needed), then a shock,
then the next colour in the G, W, U list. This replaces the as-built `cdf51c9f8` order (colour slots before shocks);
the fetch A/B running at the handoff measured the as-built order, so the re-ordered ranking needs its own measurement.

### Fetch prune width: USER ruling (2026-12-21)

USER, verbatim: "I wouldn't bother with 2. We should keep 1 and prefer a shock rather than the triome if we are
concerned about needing the mana. If we are drawing and don't need the mana to pay now we could even wait until after
the draw to play the land so that we know what we need. (Noting here that we need to be careful to avoid this adding
costs)"

Width stays 1. A shock is preferred over Spara's Headquarters whenever mana may be needed this turn. Proposed: when a
draw comes this turn and the land's mana is not needed to pay for it, delay the land drop / fetch until after the draw,
with no added branching. It must be cost-neutral (gate units) before adoption.

USER 2026-12-22 on an interim `mv` default, verbatim: "My answer is that we shouldn't waste time on a stopgap solution.
We should just spend our time building the situational order." No interim switch; building the situational prune is
the priority.

### Item 8 situational order: as built, three amendments, measured (2026-12-27) -- FOR THE USER

`MTG_FLICKER_SITUATIONAL_BLINK` (FlickerProvider::EndStepBlinkOptions, DecisionProviders.cpp) implements the USER's
item-8 ruling above and **defaults ON** (a USER rule defaults on; `=0` restores the committed tier-filtered list). It
works on the normal legal, tier-filtered end-step blink list, so it only RESTRICTS and ORDERS what the search branches
over; **decline (no blink) is always kept**, and when every target is dropped the list is decline alone.

**The rule as built (the USER's sentences, in order):**
- *"If the lock is near completion then we should include a target that advances it and if it is far off we should drop
  that route."* Acidic Slime is offered (rank 1) only when the lock is NEAR: the free-turn rule is armed, the opponent
  plays lands, the visible opposing lands are 1 .. 2 x (our creature-enter trigger instances), and either no opposing
  creature remains or exactly one does and a bounce follow-up exists (see (c)). A known land in the opponent's hand does
  not cancel "near". Otherwise the Slime is dropped.
- *"Thragtusk should probably always be one of the options if it is out"*: Thragtusk is always kept, ranked first.
- *"for the walls it depends a bit on how much we need cards. If we have land drops and cards to drop it may be
  relatively low value"*: a draw creature (`etb_self_draw`) is kept (rank 2) only when we NEED cards = our hand has no
  land, or no non-land spell we could cast with the next land drop (exact colour matching over our lands + the land).
- *"the bird token is worth considering when we have no Thragtusk and it increases our clock. Otherwise it is
  dropped."*: Aether Channeler is kept (rank 2) when its draw mode is needed (as for the walls), OR no Thragtusk is out
  and the Bird token adds to the clock (`EtbChooseTokenAdmits` at this trigger count), OR its bounce mode is live this
  end step. Otherwise it is dropped.

**The three amendments** (each from a measured loss; each is an interpretation of the rule above, for the USER to
confirm or correct):
- **(a) Unnamed options keep the base order.** Only the USER's named classes move ahead. Every other option, decline
  included, shares one rank, so the committed order holds among them (clean targets, then decline, then dirty ones).
  Why: the first build ranked decline AHEAD of unnamed clean targets, so a search tie went to "no blink". Seed 98017
  gi 16 (Soulherder + Birds of Paradise) declined the Birds blink at T2's end step and lost Soulherder's +1/+1 counter:
  T6 instead of T5 (98041 gi 40 the same).
- **(b) Soulherder's counter is clock.** With an exile watcher on our side (Soulherder, `creature_exiled_self_counters`),
  every blink grows a creature, which is the USER's own criterion for the Bird ("it increases our clock"). The base
  filter already drops a paying low-tier target (Birds) whenever a tier-1 target (wall, Slime) is offered; if this rule
  then drops every tier-1 target, nothing that pays Soulherder is left. So when no surviving target pays the watcher,
  the best-ranked dropped target that does pay is kept (exactly one, searched beside decline).
- **(c) A battlefield Reflector Mage / Aether Channeler counts as the lock's bounce follow-up**, not only one in hand.
  This is an end-step blink decision, so a blinker is out and re-triggers that creature's enter at a later end step.
  Why: seed 98155 gi 54 (d3 b10) dropped the Slime as "far from the lock" at T5's end step; the OFF line blinks it
  (strips a land), casts a second Slime T6, and Soulherder blinks the BATTLEFIELD Channeler at T6's end step to bounce
  the last creature: lock + free turn, T6. With (a)+(b) only it was T7, and still T7 at d8 b0 (not recoverable).

**Measurements** (held-out, paired vs the same seeds with the flag OFF; Flicker d5 b20 seeds 98001 gi 0-99, d3 b10
seeds 98101 gi 0-99, one pooled 1-thread batch per row with Hinata d5 b30 x60 for the gate; sum of per-game win-turn
deltas, an unwon game counted as 9; negative = faster):

| build | d5 b20 (play) | d3 b10 | Flicker d5 real units/game | gate units / ms vs Hinata |
|---|---|---|---|---|
| OFF (committed tier order) | -- | -- | 47,468 | 0.596x / 0.481x |
| rule as first built | +4 (7 slower / 3 faster) | +1 (7 / 6) | 45,191 | 0.568x / 0.410x |
| + (a) + (b) | -3 (0 / 3) | -7 (1 / 8) | 45,499 | 0.572x / 0.315x |
| + (a) + (b) + (c) = shipped | **-2 (1 / 3)** | **-8 (0 / 8)** | 48,040 | **0.604x / 0.439x** (PASS) |

Recovery (the adoption bar: every slower game must recover at `--depth 8 --budget-ms 0`): the shipped build has ONE
slower game, d5 b20 seed 98018 gi 17 (T8 vs OFF T7; it was T7 under (a)+(b), so (c) moved it). It diverges at T2's
first main, before any end-step blink choice (shipped: Azorius Chancery alone; OFF: Wall of Omens, then Chancery), so
(c) reaches it only through the rollouts' valuation of later end steps at b20. **At d8 b0 it wins T7: recovered**
(13.6 min, 163 MB). The (a)+(b) build's one unrecovered game (98155 gi 54) is no longer slower. Both cells are net
faster, and the gate passes on the shipped config. Shipped units are +1.2% over OFF (gi 17's 490k-unit game alone is
+2.6k units/game); the first two builds were 4-5% cheaper than OFF.

**For the USER:** do (a), (b) and (c) read your rule correctly? They stay ON (your rule) unless you correct them.
Binaries/logs: `build/scratch/claude/flicker-s5/{probe2,amd,amd2,recov,recov2}/`.

### Item 8: USER ruling on (a)(b)(c) -- the decline prune, built and measured (2026-12-28)

USER, verbatim (2026-12-28): "2. Most of the time we should prune "Don't Blink", particularly if we are careful to
avoid doing this before combat. If it is after combat why would we prune it? c) seems okay, but (a) and (b) are mostly
addressed just by pruning "don't blink". Note that there may be a few corner-case exceptions including having no target
to blink, but as long as we do indeed bliink after the attack phase there is no drawback to doiing so."

**Reading (the coordinator's, applied as written; the USER can correct it):**
1. At the END-STEP blink (after combat) DECLINE is dropped whenever at least one offered target can be blinked with no
   drawback. Decline stays only in the corner cases: no target, or every offered target has a real drawback. The rule
   touches only `FlickerProvider::EndStepBlinkOptions` (Soulherder, Thassa, Teleportation Circle end-step triggers); a
   pre-combat blink (Venser +2, `VenserPlus2Targets`) is a different decision and is unchanged.
2. (c) stays (a battlefield Reflector Mage / Aether Channeler counts as the lock's bounce follow-up), and so do the USER's
   item-8 restrictions and ordering (Thragtusk always kept and first; the Slime only near the lock; walls and the
   Channeler by need / clock).
3. (a) and (b) are removed. If the item-8 drops leave no drawback-free target while one is legal, the dropped
   drawback-free targets come back in the BASE order instead of declining ("no drawback" to blinking); that fallback
   replaces (b). (a) has nothing left to do: decline is absent whenever a drawback-free target is offered, and otherwise
   the base order (clean targets, decline, dirty targets) holds among the unnamed options.

**Drawback-free** (`FlickerBlinkNoDrawback`, DecisionProviders.cpp), checked against cards.json for every main-deck
creature: a clean nontoken creature of ours whose every parameter key is a reviewed enter / leave behaviour
(`blink_fungible_sig != 0`: Thragtusk, both walls, Aether Channeler, Birds of Paradise, Reflector Mage, Soulherder,
Thassa). NOT drawback-free: a token (exiled, it ceases to exist, CR 111.7: Channeler's Bird, Thragtusk's Beast), anything
with counters (Soulherder's +1/+1 counters) or attachments (lost on the zone change, CR 400.7), an animated permanent, a
noncreature (Circle can take Panharmonicon: kept conservative), an unreviewed card, and an Acidic Slime whose mandatory
enter trigger (CR 603.3d) would have to destroy one of OUR permanents (fewer opponent artifact / enchantment / land
targets than its trigger instances while an own destroyable one is out; an own indestructible pick is a no-op). No other
main-deck card has a mandatory enter that hurts us.

**Consequence worth knowing:** with the fallback, an item-8 drop (Slime far from the lock, a wall when cards are not
needed, an idle Channeler) now bites only when ANOTHER drawback-free target is offered. Offered alone, such a target is
blinked rather than declined.

**Measured** (`a0ae8b088`; `build/scratch/claude/flicker-s9/i8new/` + `i8shp/`, read with `i8ab.py`; the 12-27 seeds:
d5 b20 98001 gi 0-99, d3 b10 98101 gi 0-99; new and OFF arms + Hinata d5 b30 x60 / d3 b10 x30 in ONE pooled 1-thread
batch on the new binary; the shipped (a)+(b)+(c) arm on the pre-change binary `flicker-s8/mtg.vt`, which differs from
the new one only in this function; sum of per-game win-turn deltas, unwon = 9, negative = faster):

| arm | d5 b20 vs OFF | d5 b20 vs shipped | d3 b10 vs OFF | d3 b10 vs shipped | d5 units/g (all) | d5 REAL units/g | d3 units/g |
|---|---|---|---|---|---|---|---|
| OFF | -- | -- | -- | -- | 231,461 | 47,437 | 143,201 |
| shipped (a)+(b)+(c) | -- | -- | -- | -- | 209,221 | 48,083 | 138,279 |
| **decline prune + (c)** | **-3 (1 slower / 4 faster)** | **-1 (1 / 2)** | **-9 (0 / 9)** | **-1 (0 / 1)** | **173,187** | **37,635** | **117,768** |

OFF and shipped reproduce the 12-27 table (47,468 / 48,040 real units/game). The decline prune is **-21% real units**
against either and -25% / -17% total units (bottom trials included) against OFF / shipped.

**The one slower game, 98028 gi 27 (d5 b20: T7 vs T6 under both OFF and shipped): RECOVERED, T6 at `--depth 8
--budget-ms 0`** (72 s, 146 MB). It diverges at the MULLIGAN: there is no keep table yet, so the mull-to-6 bottom is
chosen by full-game trials played under the config being tested; the new rule's trials bottom Hinterland Harbor, OFF's
bottom Spara's Headquarters, and the kept six then play out differently. No end-step blink decision of the kept game is
involved, and no measured game shows (a) or (b) still carrying a result.

**Cost gate on the new config** (same pooled batch; `suite_gate.py --probe` and suite_gate v6 from branch
`costbar-sanity` 6fcf1d44dc, not landed): **units 0.473x Hinata** (GATED, PASS; shipped was 0.604x), **wall 0.235x**,
CPU 0.235x; wall/cpu 1.00 on both decks (not descheduled), so the wall number is trustworthy and v6's default WALL gate
passes as FINAL; `--contended` also PASS (0.473x units, 0.235x wall under the 0.8x sanity line).

Adoption bar met: both cells net faster than OFF and than the shipped (a)+(b)+(c), every slower game recovers at d8 b0.
Shipped config is now: SITUATIONAL_BLINK ON = the USER's item-8 restrictions + (c) + the decline prune.
HeuristicArm.h's slot comment still names (a)(b)(c); left stale only to avoid a full rebuild (a nit for the next header
edit).

### Landing quality correction (2026-12-30)

On the final integration source before correction, full smoke's
`flicker2hg_smoke_d5_s1001` game index 4 changed from a turn-eight win to
unwon (opponent at one life after turn eight). The exact replay remains unwon
with `MTG_TRUNC_PASS_KEEP=0`, but `MTG_NOWIN_LINE=0` restores the accepted
turn-eight win: it plays a second Reflector Mage on turn six, then
Panharmonicon on turn eight. Thus the generic graded no-win line, introduced
later in the Grozoth stream, caused this Flicker loss. Its experimental default
is now OFF, with `=1` retained as an opt-in. Exact outputs are
`build/scratch/codex/final-landing/{flicker_tpkoff_probe,flicker_nowinoff_probe}.out`.
The exact pre-upstream integration binary at 1b4b00f278 also loses this game,
so the drift predates the final upstream rebase (`old_2hg_probe-wins/`).
The corrected source still needs Release rebuild and full-smoke verification.
