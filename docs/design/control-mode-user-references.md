# Control mode: user-played references and reactive cast timing

Status: DESIGN NOTE (2026-12-02), deferred, nothing built. Parent design: `docs/design/control-scoring-mode.md`
(sections cited as parent §n). Related: stage 3 (`docs/design/control-mode-stage3-search.md`), the searched
in-replay decisions (`docs/design/control-searched-decisions.md`), stage 4 co-simulation (parent §7, "Stage 4").

## 1. The two USER points (2026-12-02, verbatim)

> "One thing we should add in the future is a way to test the implementation by having it compare to the user
> similar to the play viewer creating references. Maybe something like the user playing against a gauntlet deck."

> "I'll admit that one problem with this design in general is that the flexibility of casting a control spell when
> you need it is better than what we have. I'm not sure if there is a good way to fix this, because when we cast the
> spell is somewhat dependent on what is in our hand and what the user is doing."

## 2. The timing gap, as the replay has it today

* The control deck plays its own goldfish game, and its control spells are injected into each gauntlet game at the
  rounds that goldfish game happened to cast them (parent §7 stage 2). The schedule is OPEN-LOOP: it never sees the
  gauntlet board. Only the in-replay choices (Wave counters and targets, removal targets) react to the board.
* The gap has been measured once: in the v1 EE run the Wave was castable by turn 3 in 41 of 200 games and cast by
  turn 3 in 27; it was never cast in 28 of the 115 games where it was castable. Taking the Wave line whenever it was
  available bounds E at 5.783 vs 5.992 (stage-2 report §14.7). That bound covers the Wave only, and only "cast it as
  early as possible", not "cast it when the opponent's board calls for it".
* Two things decide the right cast round, as the USER says: our hand and mana (known from our own recorded game) and
  the opponent's board (known in the replay at every round). Neither alone is enough; the replay has both, but at
  different times, and casting a control spell changes our own game (mana not spent on development, cards not drawn
  off Enchantress), so the two cannot simply be joined after the fact.

## 3. Ways to close it, cheapest first

### 3.1 Castable windows (stage-2 extension, no new runner)

* From the control deck's recorded game, log each control card's CASTABLE WINDOW: the rounds where it was in hand
  with mana to cast it (the executor already knows both; stage 2 logs only the round it was cast).
* In the replay, an effect may be cast at any round in its window. Two arms, as elsewhere: a CLAIRVOYANT choice per
  gauntlet deck (the upper bound) and a non-clairvoyant RULE on the gauntlet board (e.g. hold a sweeper until the
  board's attack potential reaches a threshold; cast the Wave the turn before the first lethal-ish attack).
* The coupling with our own clock: re-run the control deck's own game with the cast PINNED to the chosen round
  (same seed, deterministic), which gives the true W and the rest of the schedule for that choice. Cost: one own
  game per (game, effect, distinct round chosen), cheap next to the gauntlet cells.
* Limitation: the rule sees the gauntlet board only at our cast points and does not plan several turns ahead; it
  is a bracket (rule vs clairvoyant), not the answer.

#### 3.1a Branch tree of our own game (USER 2026-12-02: "Unless maybe we have a way to determine multiple different cast timings and consider both approaches against each opponent, but that also seems like it could be tricky to pull off.")

* Branch our own recorded game ONLY at control-card decision points (castable and not yet cast): typically 1-3 per
  Enchanted Evening game (Wave, Opalescence). Each branch is a real re-run of our game on the same seed with a
  one-turn PROVIDER pin ("cast X now" / "X not this turn"; a provider restriction, the search stays free
  elsewhere), so the mana and development the control spell costs are real in every branch.
* Every branch's schedule replays against each gauntlet deck. Branches share their prefix up to the split, and the
  chain-E prefix cells are already per prefix, so only post-split cells are new.
* Choice between branches is PER PAIR (one of our games x one gauntlet game), never an average over timings (USER
  2026-12-02: "just averaging the result is really not going to do the trick. You kind of need the optimization per
  gauntlet game, since the scores are different in each."). E per pair = opt over branches of that branch's chain E
  (each branch with its own W); averaging stays outside (pairs, decks, our games). Both ends of a bracket:
  CLAIRVOYANT (best branch for that gauntlet game; it also knows that game's future draws, so an upper bound) and a
  RULE over the branch tree that sees only that gauntlet game's board up to each split round (e.g. cast the Wave now if their next attack is
  lethal or near it, else hold): legitimate, since at that round the board is visible.
* Containment: at most two options per point and two or three points per game (about 3-4 schedules per game);
  estimated 1.5-2.5x the replay after prefix sharing. A report/calibration-tier tool (section 6), and a label source
  for the surrogate; not a mulligan-generation scorer.
* Pilot (proposed, after v2): the Wave only, two branches (as recorded vs earliest castable round) on the 115 games
  where it was castable, both choice rules. Compare with the audit's no-re-run bound (5.992 -> 5.783, stage-2
  report 14.7): how much survives once our game pays for the Wave, and how much a non-clairvoyant rule recovers.

### 3.2 Stage 3: our search values control

* The control deck's search optimises E with a model of the delay (parent stage 3). It then holds or casts by the
  value the model puts on the effect, but against a modelled opponent, not the real gauntlet board.

### 3.3 Stage 4: co-simulation (the real fix)

* Two single-player games advanced in lockstep through an effect channel (parent §6.3 C, §7 stage 4). Our search
  sees the gauntlet board at every decision, so the cast round depends on both our hand and what the opponent is
  doing, which is the USER's point. No two-player rules engine is needed.
* Its control-side decision node is the one designed in `control-searched-decisions.md`.

## 4. User-played references for control mode

The same idea as the play viewer's references, but for a control deck against a gauntlet deck.

* **What the USER plays:** the control deck (Enchanted Evening first), in the viewer, against one gauntlet deck on a
  fixed seed pair. The gauntlet side is played by the engine exactly as the replay plays it (its search, its
  blocking rule from design §5.6.1), and sees our permanents the way the replay's injected effects do.
* **Infrastructure:** this IS the stage-4 runner with a human on one side. The viewer drives our game; the gauntlet
  game is advanced in lockstep and its board is shown. So the reference mode and co-simulation share one runner;
  building either builds most of the other.
* **What a reference records:** the seed pair, every decision (as viewer references do today), and per round our
  casts and the gauntlet deck's damage / kill round. Saved under `references/<ControlDeck>/vs-<Gauntlet>/` and
  covered by every reference hard rule in CLAUDE.md (commit-only, never from a temp dir or worktree, autosave push).
* **What it validates:**
  * the replay's estimate for that pair (stage 2's E for the same seeds) against the user's actual result;
  * how much the user's reactive timing gains over the open-loop schedule on the same seeds (a direct measure of
    section 2's gap, per gauntlet deck);
  * the non-clairvoyant rules (Wave policy, blocking rule, a 3.1 timing rule) against the user's choices at the
    same decision points, the way the viewer audit compares search to the user today;
  * gauntlet play under blocking (does the attacker hold-back look sane to a human opponent).
* **Which pairs first:** the ones the USER flagged: EE against creature decks (Wave on turn 3, Opalescence on turn
  4-5), and Breaching on the play (haste granters first).
* **A smaller first step, before the runner:** a viewer mode that loads a REPLAY CELL (one gauntlet game with our
  injected schedule) and lets the user step through it and mark where they would have cast differently. Cheap, no
  lockstep, and it collects 3.1's timing labels.

## 5. Open items

* Whether 3.1 is worth building before stage 4, or whether stage 4 goes first because it also delivers section 4.
* The viewer's gauntlet-board display and what of the opponent's hidden zones the user may see (the replay's
  non-clairvoyant rules see none).

## 6. Volume vs fidelity: 1v1 validates, it does not generate (discussion 2026-12-02)

USER, verbatim: "I suppose it could be possible to have a thing where we have a set number of control spells instead
and cast them when its convenient, but that is tricky because non-control spells are absent and we don't need to hold
mana for them. We could choose the optimal against each gauntlet deck, but that would be close to just playing 1v1
except that the opponent doesn't control us or block. I can't see a huge advantage to that approach. I mean maybe we
are moving toward the point where we just will need to implement 1v1, but I feel we need some other options,
particularly when it comes to screening costs and mulligan profile generation. Generating those from a huge set of
1v1 games does not seem practical at all."

Proposed structure (not ruled): three tiers, each calibrated by the one above it.
* **Volume (scored mulligan tables, screens): a surrogate E.** The stage-3 mapping (parent §7.5; stage-3 doc
  "level 2", a per-game feature model) used as the SCORER of rollouts and screen games, not only as the search's
  evaluator: E from our own game's record without replaying the gauntlet, at about goldfish cost. Fitted to and
  validated against the stage-2 replay on held-out games. A cheaper stepping stone: score each rollout against a
  random k of the 65 gauntlet decks (unbiased for the equal-weight mean; k = 4-6 is 10-15x cheaper; the noise
  averages out over a mulligan bucket's games). Castable windows (3.1) can feed the surrogate cheaply, since the
  window comes from our own game.
* **Report and calibration: the stage-2 replay** (exact for the open-loop schedule).
* **Validation, low volume: co-simulation / 1v1 / user references** (sections 3.3 and 4): measures what the open
  loop misses and flags where the lower tiers would rank two choices differently.
* **Why the open-loop gap hurts paired decisions less than the headline E:** a bias shared by both arms of a screen
  or both hands of a keep comparison mostly cancels. The exception is a choice whose value IS the flexibility
  (instant-speed removal, counters, a Wave held for the right turn); those are under-credited, and a swap or keep
  decision that turns on one needs the validation tier's sanity check.

### 6.1 Is the branch tree actually cheaper than co-sim / 1v1? Unknown -- measure it (USER 2026-12-02)

USER, verbatim: "But the problem here is that it isn't clear how much faster this would be than 1v1 play. It might
be necessary to build that at some point as a comparison."

Rough count, not measured:
* **Replay today:** v1 ran ~870 gauntlet cells per own game (pass 1: 173,596 cells over 200 games) at ~2.5 core-s
  per cell; all passes 207.5 core-h, i.e. ~1 core-h per own game across 65 decks. Branching (3.1a) multiplies it
  by an estimated 1.5-2.5x.
* **Co-sim pair (3.3):** one own game + one gauntlet game in lockstep, no prefix cells, but the own game is replayed
  once per gauntlet game (65x per own game). With an own game in the tens of core-s, that is the same order as the
  replay's ~1 core-h per own game, possibly less. The own-game cost is the unknown.
* **The replay's real advantage is REUSE:** cells are cached per schedule prefix and gauntlet game, so a card swap
  or a timing branch recomputes only post-divergence cells; co-sim and 1v1 recompute everything per change.
* **1v1's real cost is the opponent model in the search** (parent §6.3): each side's lookahead considering the
  other's responses. A co-sim where each side searches as if the opponent were passive and reality interrupts is
  about two goldfish games.
* **Order proposed:** build co-sim (stage 4) as the comparison point: the smaller build, the runner section 4's
  references need anyway, and it turns this section's estimate into a measured per-pair cost. Real 1v1 with
  opponent modelling on top of it, as the low-volume ground truth.
