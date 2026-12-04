## 4. Where a duel's cost goes, and how to cut it

### 4.1 The anatomy (measured; `[duel-cost]` per side per duel, see the table in section 2)

* **S1 has no mid-turn re-solve at all.** Every channel message (life, destroy, exile, bounce, tap) is applied
  between turns, right before the owner's next turn (sorcery speed), and the owner then searches that turn afresh.
  So the re-solve causes are only: (1) FRESH turn starts (no plan queued: a goldfish game searches these too);
  (2) LIVE turn starts (a plan WAS queued and is dropped because the other side acted: the duel's only EXTRA
  re-solve); (3) the defender's searched blocks (a probe per declaration, inside the attacker's turn). Instant-speed
  windows (S2) would add mid-turn re-solves; none exist yet.
* **The dominant cost is EE's MULLIGAN, not the duel.** EE has no keep table, so its mulligan plays out every
  candidate bottom as a full game. The same holds in its solo game. MULL_SHARE
* **The extra re-solves are cheap.** LIVE_SHARE
* **Caches across a re-solve.** The per-decision transposition table is per search call (cold at every root, in
  goldfish too). Every per-GAME cache (the game-line cache, the rollout game cache, the plan / breakpoint caches,
  memos; `TurnSolver::ClearPerGameCaches`) is thread-local and cleared only at the start of a game. Each duel side
  runs on its own helper thread for the whole duel (plan 3.1), so these caches stay WARM across that side's
  re-solves. They key on the full state (both players' life, the whole battlefield, projections included: the
  `TranspositionTable` state key folds every permanent and both life totals), so a changed opponent board misses
  rather than aliases.

### 4.2 Lossless cuts, costed from the data

| cut | what | sound because | measured saving |
|---|---|---|---|
| L1. Share the mulligan across duels | EE's (and each gauntlet deck's) mulligan is a pure function of (deck, profile, seed, game index, play/draw, play setting): it runs on the goldfish state before the duel starts (the pairing contract). Compute it once per seed and reuse it in every arm and every pairing of that seed. | Determinism of the batch (per-game results are thread- and order-independent); the duel only starts after the keep. Needs the post-mulligan state, the AI's post-mulligan members and the logger's digest state carried together, or the digest moves. | L1_SAVING |
| L2. A keep table for EE | The bottoming playouts are what makes EE's mulligan expensive; a keep table (the mulligan-profile route) replaces them with a lookup. | Not a duel change: the same keep table would ship for EE's goldfish/control game. It is "lossless" only relative to the shipped keep policy; adopting a keep table is the USER's mulligan decision. | the mulligan share above, minus a lookup |
| L3. Skip a provably unchanged re-solve | Keep the queued line when no message reached the side, the other side's public state is exactly what this side's state held for it at the end of its last turn (tapped flags aside), and the defender's last blocks were the RulePlan the lookahead predicted. | Then the search would be re-run on the same state with the same model: the queued line is the line it would find (the goldfish game replays it). | SKIP_SAVING |
| L4. Cheaper mid-turn re-solves | Not applicable in S1 (no mid-turn interrupts). In S2 a mid-turn re-solve has less of the turn left, and its root is a state the turn-start search already visited: keeping the turn's per-game caches warm (L0, already true) is what makes it cheap. | -- | -- |
| L0. Warm per-game caches | Already in place (each side on its own thread for the whole duel). | Full-state keys. | (no change) |

### 4.3 Model-based options (LOSSY unless proven otherwise; listed after the lossless ones on purpose)

* **M1. A two-sided value leaf, fitted on duel outcomes, as the search's horizon evaluation.** Each side's search
  already ends in a horizon evaluator (the rollout, or the deck's value sidecar). In a duel the right leaf value is
  "P(I win the race from here)", a function of both boards, both life totals and both hands' sizes. Fit it on duel
  outcomes (the value-leaf infrastructure: features of the leaf state -> outcome), use it as the horizon leaf of BOTH
  sides' searches, re-run duels with it, refit: an iteration, not a learned policy. It keeps the existing search
  (all decisions inside the window are still searched). LOSSY as a leaf (any leaf is an approximation), in the same
  sense as every value sidecar; it changes what the search finds at a finite depth, so it needs its own A/B against
  the rollout leaf, and the USER's adoption.
* **M2. The race-aware objective (plan 6.1), the opponent's clock from its projected board.** Not a model of play,
  but an opponent model inside each side's search: a line that kills on round W is worth nothing if the opponent's
  projected board kills first. The first experiment shows this is what S1 most needs (section 3): without it a
  side never spends its control on the opponent's attackers before they kill it. It uses only public information
  (the projected board), so no clairvoyance is added. Lossy only in the sense that the opponent's clock is an
  estimate (its hidden hand is not modelled).
* **M3. Learned policies played against each other** (the USER's original idea): the most general and the least
  ready (no goldfish-playing policy exists). Not recommended before M1/M2.
