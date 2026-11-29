# Control mode: searched control decisions in the replay (Wave counters, removal targets)

Status: DESIGN (2026-11-29), deferred, nothing built. This is the plan for replacing the FIXED rules the
control-scoring replay uses for the control player's in-game choices (how Parallax Wave spends its fade counters,
which permanents Force of Vigor / Oblivion Ring / generic removal hit) with a SEARCHED decision that a provider may
only restrict or order. Parent design: `docs/design/control-scoring-mode.md` (the "parent doc", sections written
as parent §n). The replay as built: `docs/design/control-mode-stage2-report.md` (the "stage-2 report"). The
harness: `docs/design/control-inject-harness.md` and `src/core/ControlInject.{h,cpp}`. The control deck's own
search under E: `docs/design/control-mode-stage3-search.md`.

**Summary.**
* **Who decides today.** Inside each replayed gauntlet game, the injected effect picks its targets by `Sel::Big`
  (`Choose()` in `ControlInject.cpp`: largest power for a creature class, largest mana value otherwise), and a
  `wave` spends counters by one of four named policies (`greedy`, `reserve1`, `reserve2`, `biggest`; `ApplyWave`).
  The driver replays a Wave game once per policy and scores each pair on the arm that delays most
  (`best_arm` in `scripts/control_replay.py`): a clairvoyant one-ply max.
* **Recommendation: shape B first** (section 2): a control-side DECISION NODE inside the replay, at each point where
  the control player has a choice. It enumerates the options (a provider orders and stages them, never picks),
  evaluates each by short playouts of the gauntlet game from a state copy on SAMPLED hidden zones (non-clairvoyant),
  and applies the best. Shape A (more harness arms) stays as the clairvoyant ORACLE for validation on small samples.
  Shape C (parent stage 4 co-simulation) reuses B's option enumeration, provider and node unchanged; only the
  evaluator differs.
* **A modelling fix comes first** (section 3.2): the replay's Wave + Opalescence loop starts today whether or not
  the Wave still has counters. The USER's reason for reserve2 ("the only way to get Opalescence online") is
  therefore invisible to any decision, searched or fixed, until the loop requires a live Wave with a counter to
  spend.
* **Cost** (section 5): with the gauntlet's shipped search as the playout policy, a searched Wave cell costs tens of
  times a fixed-policy cell, out of reach on a 235-506 core-hour replay. With trial games played by the cheap
  no-lookahead policy (the "depth-0 runner", which still re-plans after every effect) it is a small multiple of
  today's four-arm cost. Which evaluator is good enough is measured against the oracle (section 6).
* **USER questions:** section 8 (C1-C7). RULED 2026-11-29: C3, C4, C6, C7 and the Enchanted Evening own-permanent
  prune. OPEN: C1, C2 (rewritten in plain terms), C5 (rewritten). New hard requirement from the C5 answer: the
  gauntlet re-plans after every injected effect, in the real game and in every trial playout (section 2.3). New open
  design item O1 from the C7 answer: gauntlet decks casting creatures in main 2 once removal exists (section 8.1).

## 1. The problem, in the USER's words

The S9 ruling on the Wave's counter policy (stage-2 report section 11), verbatim:

> "Interesting. I definitely don't think greedy is a good idea. As a player of the deck reserve2 is probably the
> closest to how I play, because that is the only way to get Opalescence online. The only exception would be to
> prevent lethal. That said, the biggest attacker is not always the right call (creatures with nasty abilities are
> a real problem) and some creatures (1/1s with no abilities that are not pumped or buffed as an example) are
> typically not worth the exile at all until Opalescence is online. Holding back on irrelevant creatures can help
> save the Wave for creatures that are more troublesome. But yeah, there is some ways in which the decision is not
> necessarily accurate enough without search. At some point we'll have to try searched and use it with heuristic
> prunes. The fully heuristic idea is possible if we have no other alternatives, but I still lean toward the
> pruning idea even for this."

The S12 ruling on Force of Vigor / Calming Verse targets, verbatim:

> "Unfortunately this kind of depends on what you are playing against. For creature decks you are probably better
> off hitting two creatures that do the most damage. (whether from their lord bonus, other ability or P/T) Lands
> make sense for decks that are spell-based. Blood Sun would be a good example, though hitting Blood Sun itself is
> also worth it if they don't have too much mana out."

> "For S12 it is a similar problem. Ideally we want searched with heuristics there as well."

The S13 ruling on casts that hit only our own permanents (in the control deck's own goldfish games, Force of Vigor
was cast 50 of 60 times with only our own permanents as targets, e.g. our own Wild Growth, and Calming Verse often
hit nothing), verbatim:

> "S13: For this case I guess it is kind of okay. In the real rollout we want to cast this on a different turn where
> there are targets to hit, but the fact they were useless on that turn is still part of the information that should
> go into their value. Hitting our own stuff is useless in most decks, so the default prune should be to treat it as
> not cast as you mentioned."

The repo rules that bind the design (CLAUDE.md): no greedy pick inside the search window (heuristics live only in a
`DecisionProvider`, only to RESTRICT or ORDER); a budget may re-price work, never make a line unfindable at a large
budget (a lossy restriction ships as a budget-staged wave, not a gate); "do nothing more" is always an option at
every searched root; collapse wasted search unconditionally where the fold is sound.

## 2. Who searches, against what objective

### 2.1 The objective at a replay decision

A replay cell is one gauntlet game g with one schedule prefix k applied (stage-2 report section 13). Inside it the
control player wants the gauntlet's kill round `K'` as LATE as possible; the gauntlet's own search wants it early,
and keeps doing exactly what it does today (it re-plans after each change). The pair score is
`E(g) = min_k max(T_k, W - D_k)` with `D_k = K'_k - K`, so a larger `D_k` never hurts.

**Default objective: maximise the expected CAPPED kill round, `min(K', cap)`, a lock counting as `cap + 1`**, where
`cap` is the cell's existing early-stop cap (S14: `min(15, K_s + max over consumers of (W - T_1))`). It is
independent of any one control game's W, so one cell still serves every control game whose schedule shares the
prefix, and the prefix trie survives. The per-consumer exact objective (the delay that matters is only up to
`W - T_k` for THIS W) would split every cell by W: more exact, much more expensive (C4).

### 2.2 The three shapes

**(A) Harness-level branching (what exists, generalised).** Replay each admitted option as its own arm and keep, per
pair, the arm with the latest kill. Today that is one choice (four policies) for the whole Wave lifetime. The
general form branches at every decision point: a tree of arms, `prod_i O_i` leaves for `O_i` options at point i.
* It is a max over full playouts of the REAL gauntlet game: it knows that game's future draws and the gauntlet
  search's future replies. That is an upper bound on any real player, not a decision (section 4).
* Cost is exponential in the number of decision points; with in-process snapshots at each point a branch replays
  only from its point, which helps by a constant.
* Buildable now (one more policy is a few lines). Its role in this design: the ORACLE for small validation samples.

**(B) A control-side decision node inside the replay (recommended first build).** At each control decision point
(section 3) the hook in `ControlInject` becomes a node:
1. The provider enumerates the legal options, identity-folds them (sound), orders them, and assigns each to a wave
   (section 4). "Do nothing" is always in wave 1.
2. For each admitted option and each of S hidden-zone samples (section 3.4), copy the gauntlet `GameState`, apply the
   option, and play the gauntlet game on from there to its kill or the cap, with the key's remaining effects
   applied, later control decision points played by the LEAF policy, and the gauntlet's moves made by the playout
   policy (C5).
3. Apply the option with the best mean capped kill round (ties: provider order) to the REAL game, which then
   re-searches as today. The cell's recorded `K'` is still the real gauntlet search's game: the evaluator's fidelity
   decides only which option is chosen, never what is measured.

Search-window rules, mirrored from `TurnSolver::Solve()`'s `GreedyPermit`:
* The node has a control-side HORIZON h (decision points). Within it every admitted option is branched; the
  provider never returns one option out of several. Default h = 1 (this point); a larger budget deepens it (later
  points branched inside the playouts, an expectimax over samples).
* Only beyond the horizon may a fixed rule decide: the LEAF policy, by default reserve2 with the lethal exception
  (section 4.1), the USER's own description of how the deck is played. It needs a closed-enum permit like
  `GreedyPermit` (`ControlLeaf`) that aborts if remaining control depth > 0.
* The gauntlet's moves inside the playout are the environment, not our choice. Using its depth-0 runner there is
  the permitted `D0Runner` site of the gauntlet's own engine; nothing in the gauntlet's real game changes.

**(C) Stage-4 co-simulation (parent §5.3, stage 4).** The control deck's game runs beside the gauntlet's; the Wave is
a real permanent in our game; its activations are decisions of OUR search, evaluated by the O(1) delay model (parent
§5.5) or by the same gauntlet-copy playouts as B. B builds the pieces C needs: the option enumeration on the
gauntlet's public board, the provider interface, the decision node, the state-copy playouts with the injection
context cloned, and the non-clairvoyant sampling. What C adds: the control deck's own timing (when to cast, section
3.5) decided against the real gauntlet board, and our own game reacting to what the Wave took.

**Which is buildable first: B**, on top of the stage-2 replay, with A as its oracle. It changes only the replay's
decisions, so the schedule logs, baselines, cache keys and report stay as they are (plus the intent bits of 3.3).

### 2.3 HARD REQUIREMENT: the gauntlet re-plans after every injected effect (USER, C5)

The USER (C5 answer, verbatim): *"One thing that is tricky is that the gauntlet deck does need to replan after being
hit by a spell, which complicates things. We cannot rely on commit-the-line fully when we can be interrupted."*

The gauntlet's engine normally solves a turn once and then executes the committed line. After an injected effect
that changed anything, that line is stale: the gauntlet must drop it and solve again from the disrupted state. This
binds both places the gauntlet plays:
* **The real replay game (built today for the existing points).** `src/core/GameEngine.cpp` calls
  `m_ai.DropCommittedLineForCtrlInject()` (`src/ai/AIEngine.h`: clears the committed line and its pins) after
  `ctrlinject::OnRoundStart` (turn-start effects), after `ctrlinject::OnAfterUntap` (tap-down), after
  `ctrlinject::OnBeginCombat` (beginning-of-combat effects and the Wave) and after a counter in
  `ctrlinject::OnSpellResolving`. A turn-start effect also lands before the gauntlet's own first solve of that turn,
  so that solve already sees it. **Every new application point must do the same:** the declare-attackers point and
  the opponent's end step of section 3.2 drop the committed line whenever the hook changed anything, and the
  gauntlet re-solves at its next decision (after declare attackers: its combat damage and main 2; after the end
  step: its next turn, which it solves from scratch anyway). A decision node that chooses "do nothing" changes
  nothing and drops nothing.
* **Every trial playout inside a decision.** Today the hooks are gated off in rollouts (`!m_ai.InRolloutForCtrlInject()`),
  because only the real game is disrupted. A decision's playout must instead run the hooks on its own state copy
  (the cloned injection context of section 7 step 4), and apply the same drop-and-re-solve rule at every point where
  an effect lands, including later points of the same Wave and the key's later effects. The depth-0 playout honours
  it the same way: the depth-0 runner also solves a whole turn (with no lookahead beyond it) and commits that plan,
  so its committed line is dropped after each injected effect and it solves the rest of the turn again from the
  post-effect state. A playout that kept executing a pre-effect plan would value every option as if the gauntlet
  could not react, which over-credits exactly the options that disrupt most.
* **Test:** a unit test per application point that the committed line is empty after a changing effect and the next
  action comes from a fresh solve, in the real game and in a playout copy.

## 3. Decision points and option sets

### 3.1 Scope: target and spending decisions only; cast TIMING belongs to the control deck's search

The replay takes the control game's schedule as given: what was cast and in which round. The decisions here are the
ones the card leaves open AFTER the cast: whom to target and, for the Wave, when to spend its free instant-speed
activations. Whether to cast Force of Vigor this turn or hold it for a turn with targets is the control deck's own
search (section 3.5).

| card / effect | decision in the replay | options | "do nothing" |
|---|---|---|---|
| Parallax Wave (alone) | at each application point: which creatures to exile, how many counters to spend | subsets of the targetable creatures of size <= counters left (folded) | spend none (always offered) |
| Wave + Opalescence loop | none while the loop runs (every creature exiled for good; S10) | - | - |
| Force of Vigor (an instant) | up to two target artifacts / enchantments; under Enchanted Evening any two permanents; and WHEN in the gauntlet's turn of its round (3.2) | the empty set, singles, pairs (folded), each at turn start / after declare attackers / end step | the empty set (the card says "up to") |
| Oblivion Ring | one target nonland permanent (mandatory ETB) | each targetable gauntlet nonland permanent, plus "one of ours" | "one of ours" = no effect on the gauntlet |
| Calming Verse | none (no target; all enchantments, under EE all permanents) | - | - |
| generic removal (other decks: `destroy`/`exile`/`bounce`/`tap` with `big`) | which permanent; for an instant also when in the gauntlet's turn (3.2) | each targetable candidate of the class, x the points its speed allows | none in the replay for a mandatory target; holding to a later ROUND is a cast-timing option (3.5) |
| counters (`counter*`) | which spell of the round (Q8's trouble threshold today) | each gauntlet spell reaching resolution, or none | let everything resolve |

Information for the USER: the Wave's candidate filter today (attack-capable, power > 0) is itself a lossy
restriction. Exiling a 0-power mana creature, or a lord that cannot attack this turn, is never considered. The
searched node widens the candidates to every targetable gauntlet creature and leaves the rest to ordering.

### 3.2 The Wave's application points, and the modelling fix they need

Points today (harness doc §12): the gauntlet's turn start (before untap; denies the creature for the whole turn,
mana and lord bonuses included) and its beginning of combat (catches a haste creature). **RULED (C6), added in the
first build, for the Wave and for instant-speed removal and related effects:**
* **After attackers are declared** [EXT: a hook after `DeclareAttackers`; an exiled or destroyed attacker is removed
  from combat]. The attack is then known exactly, which is where "prevent lethal" is decided best.
* **The gauntlet's end step** [EXT: a hook at the gauntlet's end step, still inside the same round]. Used when the
  gauntlet did not attack or had no suitable target earlier in its turn (a creature cast in main 2, a permanent that
  did not matter until now). Anything done here is credited to the same round t, so `T_k` is unchanged.
* Both new points drop the gauntlet's committed line when they change anything (section 2.3).
* Response to a pump spell or Aura (the pump fizzles) stays a later addition.

**Instant-speed removal holds for the attack (RULED, C7).** An instant (Force of Vigor; a generic instant removal
effect, by the card's own speed in `cards.json`) is applied in the gauntlet's turn of its credited round, at one of:
turn start, after declare attackers, end step. The provider's ORDER (P7, section 4): the after-declare-attackers
point first, unless the target has an ability that acts before combat (an upkeep or draw trigger, a mana ability
that funds a main-1 spell, a static that matters in main 1, an ETB already pending), in which case turn start comes
first; the end step for a target that never attacked. All points stay admitted (ordering, not a gate). A
sorcery-speed effect keeps its single turn-start point. Holding across ROUNDS stays out (it would make `T_k` a
per-pair quantity; section 3.5).

**The modelling fix (a correctness fix, not a lever).** Under Opalescence the loop needs counters: one for the Wave's
own self-exile (plus one to exile a single Sterling Grove first, since it shrouds the Wave). One is enough to start:
the self-exile returns the Wave with five, and the next pass uses those. A Wave on one counter loses it at our upkeep,
cannot activate that turn, and is sacrificed at the next upkeep, returning everything. So the loop starts on the round
Opalescence arrives only if the Wave is still alive then with at least one counter AFTER that round's upkeep (two with
one Grove), that is two before it (three): the reason the USER keeps two counters back. Today the mapping writes the
loop as `exile:t-15:creature:all` from the first round both are ours, whatever happened to the Wave's counters, so
no decision can see a reason to reserve. Needed [EXT]: the Wave + Opalescence key continues the SAME `wave` effect
of the earlier prefix, switching it to `counters=inf` at Opalescence's round only if that precondition holds, and
otherwise letting it fade (S10's loop then never starts). Without this, the searched node would measure reserve2 as
strictly worse than spending, as every arm does today.

### 3.3 Prefix consistency: one decision sequence per game (intent bits)

The trie shares cells across control games: prefix k's game equals prefix k+1's game up to `T_{k+1}` (causality;
S15's "implied" cells depend on it). A decision made in prefix k cannot know that Opalescence is effect k+1 unless
something in the KEY says so. If prefix k+1's cell were allowed to look ahead and prefix k's not, the two would make
different Wave decisions before `T_{k+1}`, and `min_k` would pick the better of two games no single player played:
clairvoyance about our own plan.

**Default: the information the control player really has, its own hand, enters the key as INTENT BITS.** Per
decision round, one bit per lock-completing card the deck names (for Enchanted Evening: Opalescence; with a Wave in
play) recording "in our hand at this round". The control game logs it [EXT: one field on the `[ctrl-sched]` line per
round, from the control game's own hand]. Every prefix of one game's schedule carries the same bits up to its end,
so its cells make the same decisions and causality holds. Inside a playout, a set bit means the leaf evaluation
includes the follow-up at the round the control game actually cast it (an approximation: that round also depends on
our later mana draws, disclosed). The bits split keys only where the hand differs, which is the point.

### 3.4 Non-clairvoyant playouts: sampled hidden zones

At a decision the control player sees the gauntlet's battlefield, graveyard, exile, hand SIZE, library size, and any
revealed card. It does not see the hand's contents or the library order. Each playout sample:
* takes the multiset of the gauntlet's hand plus library. That multiset carries no hidden information: it equals the
  decklist minus every public zone, which the control player can compute. Reading it from the live zones is only
  convenient;
* shuffles it with a DECISION RNG seeded from (seed, gi, round, point, sample), a stream separate from the game's,
  and deals the hand size back to the hand and the rest to the library;
* plays on. The real game's RNG and zones are untouched.

The sample ignores that the gauntlet's hand was KEPT by its mulligan policy (a kept hand is not a uniform draw), a
small bias that is disclosed. S = 1 on the REAL hidden zones is the clairvoyant variant, the reading the USER
accepted for the scored target choice under Q3/Q8 ("perhaps that is okay when using our clairvoyant mode"). C2 asks
which variant is the score.

### 3.5 The control deck's own timing, and casts that hit only our own permanents (S13)

The USER: "In the real rollout we want to cast this on a different turn where there are targets to hit". That is a
CAST decision of the control deck's own game. It belongs to the stage-3 search (`control-mode-stage3-search.md`) and
to co-simulation, which sees the real gauntlet board. The replay cannot move a cast to another round without
changing the schedule's `T_k`.
* **In the score (built, S13):** a cast whose only victims are our own permanents is dropped from the schedule, i.e.
  treated as not cast. The card and mana it cost stay in our W, so its uselessness on that turn still counts against
  the deck, as the USER asks ("still part of the information that should go into their value"). Those empty
  observations also stay in any per-card value table or learned model as zero-delay data for that card and round.
* **In the control deck's search (stage 3 onward), the default prune:** a target set made only of our own permanents
  goes in the LAST wave of its decision (admitted only at a large budget), not removed. A per-deck provider flag
  turns that off for a deck whose plan hits its own permanents (an Oblivion Ring reset, a self-Calming Verse). The
  USER set the default ("the default prune should be to treat it as not cast"); staging it as a last wave rather than
  a gate keeps the completeness rule. **RULED for Enchanted Evening (2026-11-29):** *"Yes, we should not target our
  own permanents, at least in this deck."* (the Force of Vigor own-permanent prune). It is being implemented in
  Enchanted Evening's own play by a separate change, not by this design.
* **Holding a one-shot removal spell inside the replay:** within the gauntlet's turn of the credited round, an
  instant holds for the attack (3.2, RULED C7). Holding it to a later ROUND is not modelled; that is the control
  deck's cast timing.

## 4. The heuristic prunes: restrict or order, never pick

Each prune lives in a control-side `DecisionProvider` (the control deck's, e.g. the Enchanted Evening provider) and
returns the option list ordered and split into waves. The node always evaluates wave 1; later waves are admitted as
the decision's unit budget allows; at budget 0 (unlimited) every wave is admitted. Sound folds apply in every wave.

| # | prune (USER source) | form | sound or lossy | how completeness is kept |
|---|---|---|---|---|
| F1 | identical creatures / permanents (same name, P/T, counters, attachments, tapped state, sickness) are one option; an exile SET is unordered within one point | fold | sound | default ON, no A/B (identity fold) |
| P1 | keep two counters (reserve2) unless spending prevents lethal (S9) | options that leave < 2 counters go to wave 2, EXCEPT when the visible attack is lethal this turn; then the cheapest subsets that bring it below lethal are wave 1 | lossy as a gate (spending into the reserve on a lethal-adjacent but not lethal board can be right) | wave 2, admitted at larger budgets |
| P2 | skip vanilla, unbuffed small creatures until Opalescence is online (S9) | a creature with power <= 1, no abilities, no counters, no Aura / Equipment and no lord bonus is ordered last and goes to wave 2 while no Opalescence is ours | lossy as a gate | wave 2; it lifts once the loop is online (then exiles are permanent and free) |
| P3 | rank threats by damage contributed, lord bonus and abilities included, not raw power (S9, S12) | order only | ordering is lossless | changes which options a small budget reaches first |
| P4 | creature decks: hit the two biggest damage contributors; spell-based decks: lands; a key mana-dependent permanent (Blood Sun) when its controller has little mana out (S12) | order the Force of Vigor / O-Ring option list by matchup class | ordering is lossless; restricting to the class would be lossy | the off-class options go to wave 2 |
| P5 | target sets of only our own permanents (S13; RULED for Enchanted Evening, 3.5) | last wave (section 3.5) | lossy as a gate | last wave; per-deck opt-out |
| P6 | "do nothing" | always wave 1, never pruned | - | the hard rule |
| P7 | instant removal holds for the attack unless the target acts before combat (C7) | order the application points: after declare attackers first; turn start first for a pre-combat ability; end step for a non-attacker (3.2) | ordering is lossless | every point stays admitted |

P1-P5 and P7 default ON (C3 RULED), each confirmed by validation 2-3 (section 6) before it ships.

How the orderings are computed, from information the control player has:
* **Damage contributed (P3)** is the drop in the gauntlet's visible attack damage this turn when the creature is
  removed, with statics recomputed (its own power if it can attack, plus every pump it grants others), plus an
  offline TROUBLE VALUE for abilities: the mean delay from removing that card, measured per gauntlet deck over its
  baseline games (the same per-card quantity parent Q8 defines for counter targets, an average that knows nothing
  of the current game). The trouble table is the prune's prior; the search decides.
* **Lethal (P1)** is the visible attack-capable power (with the declare-attackers point: the declared attack) against
  our life in the gauntlet game. Hidden pumps make it imperfect; it only orders.
* **Matchup class (P4)** is per gauntlet deck, offline: the share of its baseline damage dealt by combat
  (`[ctrl-game]` damage curve and kill kind). Above a threshold it is a creature deck, otherwise spell-based. "Little
  mana out" is the controller's untapped-or-tappable land count against the permanent's own cost. Ordering only.

## 5. Cost

Reference: the first real Enchanted Evening replay plan (stage-2 report 13.4) is 234.6 core-hours for pass 1 of
`--defer` and 506.5 core-hours for the full schedules with the "without kind X" keys, at the gauntlet's shipped
settings, with the four Wave arms counted in it.

**Shape A (tree of arms).** Per Wave cell with n decision points of `O` admitted options, about `O^n` leaves, each
replaying from its point (snapshots) or from the start. With O = 3 and n = 4 that is 81 partial games per cell, about
40x a single arm. Usable only as the oracle on a few hundred pairs.

**Shape B (decision node).** Per decision-carrying cell, the multiplier over ONE fixed-policy cell is about

    M = 1 + n_dec x O x S x (c_playout / c_game)

with `n_dec` the points that have at least one candidate (about 3-6 for a Wave), `O` the options in the admitted waves
(3-5 after folds), S the samples (4-8), and `c_playout / c_game` the cost of a playout from the point to the kill
relative to a whole real game.
* Playouts by the gauntlet's SHIPPED search: about 0.5 (half a game remains), so M is about 1 + 4 x 4 x 6 x 0.5 = 49.
  Today's Wave cells already pay four arms, so the Wave share of the plan grows by about 12x. Out of reach.
* Playouts by the gauntlet's depth-0 runner: the ratio is to be measured (it should be a few percent of a searched
  game), giving M of roughly 2-5, about the same as today's four arms. This is the only evaluator that keeps the replay
  within one long run, which is why C5 defaults to it and section 6 validates it.
* Non-Wave decisions (Force of Vigor, O-Ring, generic removal) are one point per effect, so `n_dec` = 1.

**Sharing that survives.**
* The prefix trie and the cell cache: a cell stays deterministic (decision RNG seeded per point), and the objective is
  W-independent (2.1). Intent bits (3.3) split keys only where the control hand differs.
* S15's implied cells and parents-first: they hold because of prefix consistency (3.3).
* Baseline screening and dropping effects at or after W: unchanged.
* The early-stop cap: the playouts stop at the same cap.
* In-process snapshots: B's playouts ARE state copies at a decision point. Building B builds the snapshot machinery
  that stage-2 report §6 lists as an [EXT] lever.
* What does not survive: the four-arm `best_arm` reading for a searched cell (one arm, its own decision).

## 6. Validation

The searched decision must be at least as good as the best fixed rule, on held-out seeds, deck by deck.
1. **Byte identity with the field absent.** A job without the new field (proposed: `policy=search` on `wave`,
   `sel=search` on a target selector) plays byte-identically: smoke `play-changed = 0`, and every existing
   stage-2 cell digest (the `[ctrl-inject]` lines and `.wins`) reproduces, so the cache keys stay valid. Unit tests:
   "do nothing" present at every node; at budget 0 the waves' union equals the full option set; the decision RNG
   never touches the game's RNG (a cell run twice is identical; a fixed-policy cell is unchanged by a searched
   neighbour in the same batch).
2. **Dominates reserve2.** Per gauntlet deck d, the searched `E_d` is no worse than the reserve2-with-lethal arm's
   (net <= 0, "+1 is not neutral"), and the equal-weight E improves. Paired per pair (same cells, same seeds).
3. **Dominates the per-matchup arm, out of sample.** For each gauntlet deck, choose the best fixed policy on one seed
   half (for example the play-parity seeds) and score it on the other. The searched E must be no worse than that
   held-out per-matchup E on each deck. Choosing and scoring on the same 20 games would hand the fixed policy a
   selection bonus.
4. **Bounded by the oracle.** On a small sample (about 100 pairs over 10 gauntlet decks), shape A's full tree gives the
   clairvoyant upper bound. Report the gaps: clairvoyant tree, searched clairvoyant (S = 1, real zones), searched
   sampled, held-out per-matchup arm, reserve2, greedy. Only the ordering of these numbers is required. The sampled
   search is not expected to reach the tree.
5. **Evaluator fidelity.** On a sample of decisions, the option the depth-0 playouts rank first against the option the
   shipped-search playouts rank first: agreement rate, and the delay lost where they disagree.
6. **Completeness at large budget.** The same sample at budget 0 / large S and h: no pair's E is worse than at the
   shipped decision budget in aggregate per deck, and every option was evaluated. A pair that is worse at large budget
   is a defect in the evaluator to root-cause, not a reason to keep the budget small.
7. **Prune counterexamples.** For P1, P2, P4, P5: the pairs where the oracle's best option sits in wave 2. Each one
   means fixing the ranking, never silently dropping the prune.

**What the current readings mean.** The stage-2 report's best-of-four E is the four policies' clairvoyant upper
bound: it knows each pair's future draws and the gauntlet's replies. The greedy-only E is a non-clairvoyant fixed
policy, and the USER has said greedy is not how the deck is played. Until B exists, the honest single-policy score is
the reserve2 arm. A per-matchup reading (one policy per gauntlet deck) is nearly non-clairvoyant if chosen on held-out
seeds. All of them are distorted by the section 3.2 gap: no arm can show the value of reserving for Opalescence yet.

## 7. Staged plan

1. **Readings, no engine change** (after the running Enchanted Evening replay; `scripts/control_replay.py` is another
   session's file at the time of writing): report the reserve2 arm as the single-policy E, the held-out per-matchup E,
   and best-of-four as the bound (C1).
2. **The Wave + Opalescence counter precondition** (3.2) [EXT], plus `reserve2` with the lethal exception as a fifth
   harness policy (the leaf policy). Re-plan; the Wave + Opalescence keys change and their cells are re-measured.
3. **Intent bits** (3.3): the control-hand field on `[ctrl-sched]`, the key extension, and the schedule test fixture.
4. **The decision node** (2.2 B): the provider interface (enumerate, fold, order, waves), the decision RNG, the state
   copy with a cloned injection context (playouts must apply the key's remaining effects; today the hooks run only in
   the real game), the drop-and-re-solve rule inside playouts (2.3), the sampled determinisation, the playout policy
   (C5), the `ControlLeaf` permit, the unit budget. Default off; validation 1.
5. **Oracle and fidelity sample** (validation 4, 5, 7), then the large-budget check (6).
6. **The Enchanted Evening replay with searched decisions**: `plan` first, then one pooled run; validations 2 and 3.
   Adoption of the prune defaults is the USER's (C3).
7. **Force of Vigor, O-Ring and generic removal** on the same node (`sel=search`), with P3/P4/P7 and the per-deck
   trouble table; the after-declare-attackers and end-step points for the Wave and instant removal (C6, C7), each
   with the committed-line drop (2.3). The declare-attackers point can land earlier, with step 4, for the Wave.
8. **Co-simulation (parent stage 4)** reuses the provider and node, adds the control deck's own reactive timing.

## 8. Questions for the USER (each with the default taken; nothing waits on them)

* **C1 (OPEN). Until the searched decision exists, which Wave reading is the score?** Options: the clairvoyant
  best-of-four (today's default), the reserve2 arm, or one policy per gauntlet deck chosen on held-out seeds.
  Recommendation and default for the next report: reserve2 as the score, with the other two printed beside it, since
  you said reserve2 is closest to how you play. (Section 3.2 applies to all three until the counter precondition
  lands.)
* **C2 (OPEN, rewritten 2026-11-29 in plain terms). When the replay tries each Wave or removal option to see which
  delays the opponent most, may that trial use the opponent's REAL upcoming draws?**
  *USER answer (2026-11-29), verbatim:* "I don't know what this is referring to." (The question has been rewritten
  below so it stands on its own.)
  * What happens: at a decision (say, "exile this creature now, or keep the counter"), the replay copies the
    opponent's game, applies each option to a copy, and plays each copy forward a few turns to see when the opponent
    would kill us. Those trial games need the opponent's future draws.
  * Option (a), **shuffled draws (non-clairvoyant):** each trial reshuffles the opponent's unseen cards (its hand plus
    library, which a real player cannot see) several times and averages. The choice uses only what a player at the
    table could know: the board, the opponent's hand size, and its decklist.
  * Option (b), **actual draws (clairvoyant):** each trial uses the opponent's real hand and the real order of its
    library. The choice then knows, for example, that the opponent draws a bigger creature next turn, so it saves the
    counter for that. Cheaper (one trial per option instead of several), but no real player can do it, so it makes
    the deck look better than a real pilot would. You accepted this kind of foresight for removal TARGETS under Q3 /
    Q8 ("perhaps that is okay when using our clairvoyant mode").
  * Default: (a) is the score, and (b) is reported beside it as the "with foresight" upper bound. Reason: (b)
    over-credits exactly the hold-or-spend decisions this work exists to get right, because with foresight holding
    back is never a gamble.
* **C3 (RULED). Prune defaults.** P1 (reserve2 unless lethal), P2 (vanilla small creatures last before Opalescence),
  P4 (matchup-class ordering) and P5 (self-only targets last) are ORDERINGS with a later wave, so nothing is
  unfindable at a large budget, but they do change results at the shipped budget. Default proposed: ON, once
  validation 2-3 shows the searched decision with them at least as good as reserve2 on every gauntlet deck.
  *USER answer (2026-11-29), verbatim:* "Okay, that sounds fine." -> ON as proposed (P7, added with C7, follows the
  same rule). The own-permanent prune for Enchanted Evening: *USER (2026-11-29), verbatim:* "Yes, we should not
  target our own permanents, at least in this deck." (section 3.5).
* **C4 (RULED). Objective inside a cell.** Maximise the expected capped kill round, independent of any one control
  game's W, so cells stay shared across games; the exact alternative values a delay only up to `W - T_k` for each
  consuming game and splits every cell by W at a large cost multiple.
  *USER answer (2026-11-29), verbatim:* "Yes, that is the idea." -> the shared form (section 2.1).
* **C5 (OPEN, rewritten 2026-11-29 in plain terms). In those trial games, how carefully does the opponent play?**
  *USER answer (2026-11-29), verbatim:* "I don't know what fast-play mode is referring to. One thing that is tricky
  is that the gauntlet deck does need to replan after being hit by a spell, which complicates things. We cannot rely
  on commit-the-line fully when we can be interrupted." (The replanning point is now a hard requirement, section
  2.3; the question is rewritten below.)
  * The trial games only decide WHICH option to pick. The game that is actually scored is always played by the
    opponent's full normal search.
  * Option (a), **full search in the trials:** the opponent plays each trial exactly as in the scored game. Most
    faithful; about 49x the cost of today's fixed-policy replay cell, which puts the Enchanted Evening replay far past
    one long run.
  * Option (b), **reduced search** (depth 3, 10 ms budget): in between.
  * Option (c), **no lookahead (the "depth-0 runner"):** each opponent turn in a trial is played by the cheap built-in
    policy that picks a whole turn's plays from the current board without looking at later turns, the same policy the
    search already uses past its horizon. It still re-plans after every effect we inject (section 2.3). Cheapest:
    about 2-5x a fixed-policy cell, roughly today's cost with four policy arms.
  * Default: (c), adopted only if validation 5 shows it picks the same option as (a) on a sample of decisions often
    enough, and loses little delay when it does not. Otherwise (b).
* **C6 (RULED). Application points for the Wave.** Besides the gauntlet's turn start and its beginning of combat
  (built): after attackers are declared, and in response to a pump spell or Aura?
  *USER answer (2026-11-29), verbatim:* "Yes, this sounds like a good idea for most removal and related effects like
  Parallax Wave. In theory the end of the opponents turn is another place that can be useful if they don't attack or
  have a suitable target." -> after declare attackers for the Wave and instant removal, plus the gauntlet's end step
  when it did not attack or had no suitable target (section 3.2); response-to-pump later.
* **C7 (RULED). Holding a one-shot removal spell inside the replay.**
  *USER answer (2026-11-29), verbatim:* "I think it makes sense to hold for their attack if we can and we are not
  removing the creature because it has a nasty ability that could kick in before the attack. In real games instant
  speed is usually better. Though on the flip side, this is where the idea of utilizing the second main better
  becomes important for decks. You don't want to open your creature to removal if possible." -> instant-speed removal
  is applied after the gauntlet declares attackers, unless the target has an ability that acts before combat (then at
  turn start); ordering P7 (sections 3.2, 4). Holding across rounds stays out. The second point is open item O1.

### 8.1 Open design item (not a question yet)

* **O1. Gauntlet decks should prefer casting creatures in main 2 once they face removal** (from the C7 answer: "You
  don't want to open your creature to removal if possible."). A creature cast in main 1 that does not attack this
  turn is exposed to our instant-speed removal for no gain. This is OPPONENT-AWARE play on the gauntlet side: today
  the gauntlet goldfishes and does not know control effects exist, and the replay must not teach it about our
  schedule. It belongs with stage 4 co-simulation / 1v1, not with the replay decision. Until then the replay
  slightly over-credits instant removal against decks that would sandbag creatures to main 2. To be designed when
  stage 4 starts; it will need the same "do nothing more" and no-greedy rules as every gauntlet search root.

## 9. Provenance

Written 2026-11-29 from the parent doc (sections 4, 5.3-5.5, 7, 9 Q3/Q8), the stage-2 report (sections 1, 6, 11
S9-S15, 13), the harness doc (sections 3, 12), `src/core/ControlInject.{h,cpp}` (`Choose`, `ApplyWave`,
`WaveUpkeep`), `scripts/control_replay.py` (`best_arm`, `default_arm`), and the `cards.json` entries for Parallax
Wave, Force of Vigor, Calming Verse, Opalescence, Enchanted Evening, Oblivion Ring and Sterling Grove. No engine run
was made. The cost figures in section 5 are projections from the stage-2 plan, not measurements. Updated
2026-11-29 with the USER's answers to C2-C7 (section 8), the re-planning requirement (2.3; `src/core/GameEngine.cpp`
and `src/ai/AIEngine.h` `DropCommittedLineForCtrlInject` read for it), the new application points (3.2) and O1.
