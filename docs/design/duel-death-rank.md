# MTG_DUEL_DEATH_RANK (D-7): default ON, and the two census flips

**USER ruling (2026-12-26, verbatim):** "Yes, staying on seems to make sense here. We should try to survive as long
as possible. Though I would look at why this made things worse in a game."

**What changed:** `MTG_DUEL_DEATH_RANK` / heurarm `DUEL_DEATH_RANK` is DEFAULT ON (`EnvOn(..., true)`, `=0` disables),
commit 878de135e on `wip/duel-deathrank` (off wip/ctl-integrated e01ddc579). A duel side's rollout that dies on the
projected opponent's turn publishes `kOppDeathBase - <death turn>` instead of `kInvalid`, so among no-win candidates
alive-at-horizon > dies later > dies earlier (TurnSolver `SimulateToEnd`; the ranking is SolveWithLookahead's root
loop). The sweep-17 unit test pins it off for its hold-alone block.

## Census and what it actually measured

Census: wip/duel-stage3-stack a7036f467, PGO binary sha256 7bb45463..., 200 paired deals over EE / Stompy / Merfolk /
Cyclone / MBurn (`build/scratch/duel/stage3_stack/`). Result: 2 flips, CPU 1.00x.

**Only SIDE A had DR.** The manifest put `b_flags` at the job's top level, but BatchRunner reads it only inside `"duel"`,
so side B played on defaults (DR off) in every `__DR` (and `__AH`) job. Any future manifest must put side-B flags inside
`"duel": {"b_flags": {...}}`. Per deck, the DR seat moved: MBurn -1 (flip 1), Cyclone +1 (flip 2), nothing else.

## Both flips are deterministic (not execution-context variance)

Isolated replay of the four jobs on the census binary (2 threads, lane): every digest and winner is byte-identical to
the census (`build/scratch/duel/deathrank/r1.err`). A second, traced replay (`MTG_NCK_TRACE=1`) of the MBurn DR game
is identical too (`t1.err`).

## Flip 1: CEN__MBurn__Merfolk__09 (MBurn = A, DR on), base MBurn won T5, DR lost round 6

- **First divergence:** MBurn's T1 (the opening hand is Mountain, Swiftspear, 2x Rift Bolt, Light Up the Stage,
  Mountain). Base: Mountain, Swiftspear in main 1, attack for 1. DR: Mountain, Swiftspear in **main 2**, so it gives up
  the free haste point. Merfolk (B, DR off) makes identical decisions until the boards differ. From there the games are
  unrelated (B plays Hexcatcher T3 rather than Adept, double-blocks Swiftspear T3, and so on).
- **Mechanism:** NC-K (K=8 joint samples) at T1. Win turn per candidate on each sample (`[nc-k]` trace):

  | candidate | k0 | k1 | k2 | k3 | k4 | k5 | k6 | k7 |
  |---|---|---|---|---|---|---|---|---|
  | Mountain + Swiftspear main 1 (attacks) | 4 | 6 | 4 | 4 | 4 | **no win** | 4 | 10 |
  | Mountain only (Swiftspear main 2) | 4 | 6 | 5 | 4 | 4 | **8** | 4 | 10 |
  | idle pass | 5 | 7 | 5 | 5 | 5 | **5** | 5 | 9 |

  Seven of eight samples' own searches proposed Swiftspear in main 1 (agree0=7). `nck::Pick` ranks by samples WON
  first, so 8/8 beat 7/8 and sample k5 alone flipped the play (`pick=1 changed=1`).
- **Why DR is involved at all:** in the base game every T1 line on every sample was "no win", so NC-K had nothing to
  aggregate (cands=1) and the majority answer played. With DR on, the rollout's own-turn plans (RolloutPreCombatSolve ->
  SolveWithLookahead at depth >= 1) prefer the line that survives longer, so rollouts survive and reach wins. The win
  turns then become finite, and the aggregate starts to discriminate on them. DR is doing what it was built for. The
  flip is NC-K reading one sample's noise.
- **k5's scores are inconsistent among themselves:** the idle pass wins T5, the land-only line T8, and cast-and-attack
  not at all. Not making the land drop cannot really be three turns faster than making it. The per-sample
  restricted-root scoring (depth 4, ~90K units each) is noisy, and "samples won first" lets one noisy sample outvote
  seven. The extra point of damage is the only thing that separates cand 0 from cand 1. Neither line needs hidden
  information, so this is a non-clairvoyant loss of 1 point on T1. The game result after that is the chaotic
  downstream of a different board.
- **Verdict:** a real, deterministic flip on the DR side's own decision. It is **not (a)**: the death-turn score is never
  compared against a valid line here, and every candidate in question WINS on most samples. It is **not (b)**: B had DR
  off, and its play did not move until the boards differed. It is **not (c)**: it reproduces byte-identically in
  isolation. The root cause sits outside the lever: NC-K's per-sample scores are noisy, and the samples-won-first
  aggregate is fragile to that noise. DR only made T1 win turns finite, which exposed it. No DR change fixes this. Note
  also that `nck::Aggregate` counts every no-win sample as `max_turns + 1`, whatever the death turn, so the K
  aggregate ignores DR's ordering entirely.

## Flip 2: CEN__Cyclone__Merfolk__05 (Cyclone = A, DR on), base Merfolk won round 4, DR Cyclone won round 5

- **First divergence:** Cyclone's T1. DR cycles Street Wraith in main 1 (pays 2 life) where base waited until T2. DR's
  sample searches now find T5 wins for the cycle line ("no win" for everything in base). The DR game goes on with
  Ponder T2, Remand held up T3 (it counters Merfolk's Hexcatcher, which in the base game countered Seething Song T4),
  then Cyclone -> extra turn -> Emrakul T4, and the kill in round 5.
- **Verdict:** a GAIN for the DR side, not a Merfolk regression. Merfolk had DR off, and its decisions are identical
  until Cyclone's changed board. Deterministic (isolated replay identical).

## Follow-ups (not done here; neither is a DR defect)

1. **NC-K sample noise / aggregate fragility** (flip 1). On one sample, the idle pass scored T5, the land drop T8, and
   cast-and-attack no win. A fix would either make the per-sample restricted-root scores consistent or make the
   aggregate robust to a single outlier sample. That is NC-K valuation work: user-owned, and needs its own A/B.
2. **DR inside the K aggregate.** No-win samples all count as `max_turns + 1`, so "survive longer" does not reach the
   K = 8 choice. Whether the aggregate should break ties among no-win samples by death turn (as the K = 1 root does)
   is a valuation question for the USER.
3. **Both-sides measurement.** The census never ran DR on side B. A re-run with `"duel": {"b_flags": ...}` (or simply
   the new default) on a fresh seed set would measure the default as it will actually ship.
