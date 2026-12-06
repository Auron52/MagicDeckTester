# Duel S1: experiment results, cost anatomy, and how to make 1v1 affordable

Status: 2026-12-04. Branch `wip/duel-s1`. Plan: `docs/design/duel-s1-plan.md`. Spec:
`docs/design/true-1v1-scoping.md` (branch `wip/true-1v1-scoping`) section 3.1. Driver: `scripts/duel_compare.py`
(`make` / `report`; the report logic is `scripts/duel_report.py`). Raw report of the run below:
`logs/duel/exp2-report.md`.

The USER, 2026-12-04, verbatim (the full set is in `logs/duel/duel-s1-handoff.md`):

> "For 1v1 we need to be careful about adding lossy heuristics but at the same time try to find ways to get a fully
> accurate result without it being extremely slow. [...] We'll need to find an option that is performant enough
> (though it won't be fast) while being relatively accurate. This is definitely a tricky task."

> "it would be nice to have a mode that can work for control decks that doesn't require expensive 1v1 games in the
> mulligan profile."

> "it should beat most creature decks, except insane ones like Breaching Dragonstorm. I would expect an over 50% winrate
> at least against the decklists we currently have. Probably higher like 60% or so. Its weakness is decks that don't
> need a board beyond lands to win, have significant removal for enchantments or counterspells."

> "One thing I should note, though, is that without a mulligan profile it is somewhat expected that the other decks
> would win out more often. So EE will be punished by its lack of a profile."

## 0. Summary

exp3 FINAL (2026-12-04 22:12 UTC; all 5,259 jobs, segments iter1+iter2 merged, 5,200 duels; frozen binary
`build/frozen/duel/46072c4bd2af/mtg`, i.e. WITHOUT the channel fix and the thread pool of dddef8a13): EE duel win
share, equal weight over the 13 exp2 decks, **B 28.8%** (identical to exp2's B, pair for pair), **R 30.3%**, **Ra 30.2%**;
over all 16 decks B 26.8%, R 28.6%, Ra 28.5%. Against the USER's >50% / ~60% anchor this is still a LARGE MISS.
**Keep-table asymmetry (USER 2e), next to every anchor number: all 16 opponents ship a keep table, EE has none.** The Bnk
arm (the opponent's keep table OFF; stompy, giants, merfolk, critter) measures it: B 21.0% -> Bnk 24.5% on those four
(+3.5 pp: giants +7.0, merfolk +4.0, critter +3.0, stompy 0), real but small next to the 20-30 pp gap to the anchor.
R per deck (paired vs B, se): merfolk +8.0 (3.7), spirits +5.0 (3.3), dragons +4.0 (2.8), critter +3.0 (3.3),
giants -4.0 (2.8), others within +-2. New decks: Cyclone B 51.0%, R 61.0% (+10.0, se 3.3), Ra 62.0%; Burn 5% -> 6%,
One-Drop Burn 1%, Modern RW Burn 1% (all arms). CPU per duel: R/Ra are 2-9x cheaper than B in the table below only
because B's jobs ran first and so COMPUTED each shared EE mulligan (the shared route books the mulligan on the job that
computes it); the side-turn CPU of R is within a few % of B. Why EE loses (section 3b): half the losses are the passive
lookahead (R's target), a quarter are opponent development no public-board model sees, and own land damage decides
half of them.

exp3 per deck (`build/scratch/duel/exp3/summary_final.txt`, `logs/duel/lossrc/exp3_summary.py`):

| deck | B win% (n) | R win% (n) | Ra win% (n) | Bnk win% (n) | R-B pp (se) | Ra-B pp (se) | Bnk-B pp (se) | CPU s/duel B / R / Ra |
|---|---|---|---|---|---|---|---|---|
| antilife | 18.0 (100) | 16.0 (100) | 16.0 (100) | - | -2.0 (2.5) | -2.0 (2.5) | - | 10.7 / 4.6 / 4.6 |
| breaching | 0.0 (100) | 0.0 (100) | 0.0 (100) | - | +0.0 (0.0) | +0.0 (0.0) | - | 2.6 / 2.5 / 2.6 |
| burn | 5.0 (100) | 6.0 (100) | 7.0 (100) | - | +1.0 (1.0) | +2.0 (1.4) | - | 31.7 / 4.2 / 4.1 |
| creature_giving | 56.0 (100) | 57.0 (100) | 55.0 (100) | - | +1.0 (4.1) | -1.0 (3.9) | - | 19.6 / 13.9 / 12.7 |
| critter | 11.0 (100) | 14.0 (100) | 13.0 (100) | 14.0 (100) | +3.0 (3.3) | +2.0 (3.2) | +3.0 (1.7) | 27.3 / 7.5 / 7.1 |
| cyclone | 51.0 (100) | 61.0 (100) | 62.0 (100) | - | +10.0 (3.3) | +11.0 (3.5) | - | 16.0 / 14.5 / 14.3 |
| dragons | 29.0 (100) | 33.0 (100) | 33.0 (100) | - | +4.0 (2.8) | +4.0 (2.8) | - | 18.5 / 6.8 / 6.8 |
| elementals | 13.0 (100) | 14.0 (100) | 14.0 (100) | - | +1.0 (1.7) | +1.0 (1.7) | - | 11.7 / 7.0 / 7.1 |
| giants | 53.0 (100) | 49.0 (100) | 47.0 (100) | 60.0 (100) | -4.0 (2.8) | -6.0 (2.8) | +7.0 (4.6) | 18.3 / 6.6 / 6.8 |
| merfolk | 9.0 (100) | 17.0 (100) | 17.0 (100) | 13.0 (100) | +8.0 (3.7) | +8.0 (3.4) | +4.0 (2.4) | 20.3 / 4.7 / 4.8 |
| mill | 100.0 (100) | 100.0 (100) | 100.0 (100) | - | +0.0 (0.0) | +0.0 (0.0) | - | 57.1 / 24.3 / 24.0 |
| modernrwburn | 1.0 (100) | 1.0 (100) | 1.0 (100) | - | +0.0 (0.0) | +0.0 (0.0) | - | 3.5 / 3.3 / 3.3 |
| onedropburn | 1.0 (100) | 1.0 (100) | 1.0 (100) | - | +0.0 (0.0) | +0.0 (0.0) | - | 3.2 / 3.0 / 3.0 |
| pd | 51.0 (100) | 52.0 (100) | 54.0 (100) | - | +1.0 (3.3) | +3.0 (3.0) | - | 18.2 / 10.5 / 10.6 |
| spirits | 19.0 (100) | 24.0 (100) | 24.0 (100) | - | +5.0 (3.3) | +5.0 (3.3) | - | 10.7 / 4.4 / 4.4 |
| stompy | 11.0 (100) | 12.0 (100) | 12.0 (100) | 11.0 (100) | +1.0 (2.7) | +1.0 (2.7) | +0.0 (3.2) | 43.9 / 4.8 / 4.9 |

B: equal-weight mean over 16 decks = 26.8%
R: equal-weight mean over 16 decks = 28.6%
Ra: equal-weight mean over 16 decks = 28.5%
Bnk: equal-weight mean over 4 decks = 24.5%

## 1. What ran (exp2)

* ONE pooled `mtg --batch` on 24 threads (`build/scratch/duel/exp2`, 6,308 jobs, binary
  `build/frozen/duel/2343bbe4705e/mtg`): 13 gauntlet decks x 100 pairs (50 per EE parity, sampling seed 20261204)
  drawn from the control-mode cache (v2 arm (d), `ee-v2-d-results.json`: EE's 200 control games x each deck's 10
  opposite-parity baseline seeds). Arms A, B, Bnb, Bnr on all 1,300 pairs; Brule on the first 50 pairs of each deck
  (650). Plus the 458 solo goldfish games the pairs are made of, one job per game. exp2 differs from exp1 in one
  thing: each side's mulligan runs on the GOLDFISH state (the pairing contract), so the kept hands equal the cached
  games' (checked: 5,850 / 5,850 duels, both sides).
* It ran in SEGMENTS: the duel binary's RSS grows ~3 GB per 10 minutes (section 5), so the parent ran it under
  `MTG_RSS_CAP_GB=34` in a `--resume` loop (`build/scratch/duel/exp2_loop.sh`: run2 + iter1-4, each killed by the
  cap after ~1.5 h, iter4 finished rc 0). Per-game stderr lines were merged across the segments with
  `scripts/duel_merge_segments.py` (5,850 `[duel]` lines, 11,700 `[duel-cost]` lines, no game printed twice). A
  resumed run prints `cpu=0` for every REUSED job (the partial records carry ms / units / digest, not CPU), so the
  merged `batch.out` takes each job's line from the segment that played it (ms / units / digest checked equal on all
  6,308).
* Side A = Enchanted Evening at its shipped setting (d5 b20, default route, NO keep table: its mulligan plays out
  every bottom). Side B = the gauntlet deck at its baseline setting. **All 13 gauntlet decks ship a keep table; EE
  does not** (the asymmetry the USER flagged; every comparison below carries it). max_turns 15; a pair is an EE WIN
  iff EE wins by round 12 (control mode's horizon). No duel reached round 12 undecided, so "by 12" = "by 15".
* Arms: A = control mode made explicit (no blocks, the gauntlet's effects reach EE as damage only, both sides lose
  only to the other side's damage); B = the two-way S1 duel (searched blocks, full channel); Bnb = B without the
  gauntlet's blocks; Bnr = B without the gauntlet's removal / bounce / tap on EE; Brule = B with RulePlan blocks.
* Identity: every solo game's digest equals the control-mode cache (EE 199/199 resolved; each deck 20/20, elementals
  19/19).

## 2. (a) Cost

| arm | duels | CPU s / duel mean | median | p90 | max | EE side | gauntlet side | x (EE solo + gauntlet solo) |
|---|---|---|---|---|---|---|---|---|
| A | 1300 | 58.6 | 9.3 | 149.2 | 1434.9 | 56.8 | 1.9 | 0.88 |
| B | 1300 | 59.8 | 10.6 | 152.3 | 1762.2 | 57.9 | 1.9 | 0.90 |
| Bnb | 1300 | 58.6 | 8.8 | 144.9 | 1547.7 | 56.9 | 1.8 | 0.88 |
| Bnr | 1300 | 59.5 | 10.2 | 150.7 | 1420.4 | 57.7 | 1.9 | 0.90 |
| Brule | 650 | 62.1 | 11.0 | 137.3 | 1504.7 | 60.4 | 1.7 | 0.87 |

EE's solo goldfish game (its control game, d5 b20) costs 69.0 s CPU. A duel costs ~0.9x (EE solo + gauntlet solo):
cheaper than EE's own solo game because the duel ends on round 4-6 while EE's solo game runs to its kill turn 6-7.
Per deck (B): 0.43x (breaching, round 3) to 1.19x (creature_giving, round 6); the gauntlet side is 0.0-14.4 s (mill).

**Where it goes (share of all duel CPU, both sides; `[duel-cost]`):**

| arm | setup (= the mulligan) | FRESH turns | LIVE turns (the duel's extra re-solves) | of which SKIPPABLE | block search |
|---|---|---|---|---|---|
| A | 87.4% | 12.3% | 0.2% | 0.0% | < 0.1% |
| B | 86.6% | 13.0% | 0.5% | 0.0% | < 0.1% |
| Brule | 89.3% | 10.4% | 0.3% | 0.0% | 0 |

* **The duel's cost IS EE's mulligan** (no keep table: every candidate bottom is played out as a full goldfish game).
  The interaction itself (LIVE re-solves + block search) is under 1% of a duel at S1 fidelity (no mid-turn windows).
* **L1, the shared mulligan (built in this slice, measured in section 6):** the mulligan is a pure function of the
  side's seed and play settings, and exp2 ran ~30 duels per EE seed (5,850 duels over 196 EE seeds), so sharing it
  removes ~29/30 of 86.6%: a projected ~84% of all duel CPU, i.e. a duel at ~10 s instead of ~60 s.
* **L3 (skip a provably unchanged re-solve) is worth nothing here** (0.0%): drop it from the plan.
* The cost section's model-based options (two-sided value leaf; race-aware objective; learned policies) stand as
  written in the plan; with L1 in place the next cost is FRESH turns (13%), i.e. ordinary search, which only a
  cheaper search or leaf can cut.

## 3. (b) Control mode's per-pair error, and EE against the USER's anchor

Share of pairs EE wins (by round 12 = by 15 here). `cm` = control mode's race_win on the same pair (chain E, v2
arm (d)); `B-cm` = paired difference (se); `disc` = discordant pairs (cm win & duel loss / cm loss & duel win).
Keep-table asymmetry on every row: the opponent has a keep table, EE has none.

| deck | cm | A | B | B-cm (se) | disc | duel median round | USER anchor | verdict |
|---|---|---|---|---|---|---|---|---|
| stompy | 21% | 8% | 11% | -10.0 (4.8) | 17 / 7 | 4 | creature deck: EE favoured | large miss |
| burn | 29% | 8% | 5% | -24.0 (4.5) | 25 / 1 | 4 | among EE's worst, sometimes winnable | worse than "sometimes" |
| dragons | 56% | 34% | 29% | -27.0 (4.7) | 28 / 1 | 5 | creature deck: EE favoured | large miss |
| critter | 26% | 9% | 11% | -15.0 (5.0) | 21 / 6 | 4 | creature deck: EE favoured | large miss |
| creature_giving | 13% | 28% | 56% | +43.0 (5.2) | 1 / 44 | 6 | -- | CHANNEL GAP: its gifted creatures never reach EE (plan 6.2) |
| antilife | 18% | 11% | 18% | +0.0 (4.7) | 11 / 11 | 4 | creature deck: EE favoured | large miss |
| mill | 33% | 100% | 100% | +67.0 (4.7) | 0 / 67 | 7 | boardless: EE's weakness | CHANNEL GAP: mill never reaches EE's library (plan 6.2) |
| spirits | 29% | 14% | 19% | -10.0 (4.6) | 16 / 6 | 5 | creature deck: EE favoured | large miss |
| merfolk | 30% | 8% | 9% | -21.0 (4.8) | 24 / 3 | 4 | creature deck: EE favoured | large miss |
| giants | 65% | 50% | 53% | -12.0 (4.1) | 15 / 3 | 6 | creature deck: EE favoured | near 50%, below 60% |
| elementals | 29% | 8% | 13% | -16.0 (5.1) | 22 / 6 | 4 | creature deck: EE favoured | large miss |
| pd | 69% | 61% | 51% | -18.0 (5.6) | 26 / 8 | 6 | -- | near 50% |
| breaching | 2% | 0% | 0% | -2.0 (1.4) | 2 / 0 | 3 | "insane": a loss | consistent |
| ALL (equal weight) | 32.3% | 26.1% | 28.8% | -3.5 (1.3) | 208 / 163 | | > 50%, ~60% | LARGE MISS |

* **EE's duel win share is 28.8% overall (B), and 19.9% over the 11 decks without a channel gap** (mill and
  creature_giving win or lose for reasons the channel does not carry yet). The USER expects > 50% and ~60%. By the
  USER's rule this is a model defect, not a finding about the deck.
* **What the losses look like:** EE's solo kill turn W is 6-7 in 82% of the pairs (5: 7%, 8+: 11%); the gauntlet
  decks kill EE on round 4 (median; 5-6 for dragons, giants, pd, creature_giving; 3 for breaching). Every one of the
  925 B losses is a pair whose solo EE game wins by 12. EE on the play wins 32.2%, on the draw 25.5%.
* **The likeliest root cause (plan 6.1):** each side's search keeps the goldfish objective (earliest own win) and its
  lookahead's opponent is PASSIVE: it never attacks inside the search. So EE never sees a line that dies on round 4,
  and has no reason to spend Parallax Wave / Oblivion Ring / Opalescence on attackers before they kill it. The race
  lookahead (arm R, built in this slice, default off) is the test of that; the re-run measures it.
* **The keep-table asymmetry is real but cannot explain a 30-40 pp miss on its own.** Its size is what the Bnk arm
  (the opponent's keep table detached) measures in the re-run.
* **Arms that isolate a duel feature:** Bnb (gauntlet never blocks) 28.5% vs B 28.8%: the gauntlet's blocks are
  worth ~0.3 pp to it. Bnr (no gauntlet removal / bounce / tap on EE) 29.9%: its interaction costs EE ~1.1 pp. A
  (control mode made explicit: no blocks, damage only, one-way life) 26.1%; A vs cm -6.2 pp (se 1.2): the gap
  between control mode's closed-form race and a played-out one-way race on the same pair.
* **Blocks searched (B) vs RulePlan (Brule)** on the 650 pairs that ran both: EE win share 26.3% vs 26.0%, paired
  +0.3 pp (se 0.8), 30 pairs differ (creature_giving 9, merfolk 4, pd 4, spirits 3, others 0-2); CPU per duel 62.4 s
  vs 62.1 s (x1.01; 3.4 searched block declarations per duel, block search CPU < 0.1% of a duel). Searched blocks
  cost nothing measurable and move little at S1's fidelity; that is consistent with the USER's ruling (search them,
  prune the obvious cases) and is no argument against it.

## 3b. Why EE loses: root cause of 40 sampled B losses

Method (2026-12-04, sixth agent). 40 of exp2's 925 B-arm EE losses, sampled per opponent with a fixed seed
(`build/scratch/duel/lossrc/pick.py`, seed 20261204): stompy 7, burn 6, merfolk 6, critter 6, elementals 6, spirits 3,
dragons 3, antilife 3. Each was re-played with a FULL per-side trace (a new diagnostic: `mtg --batch --game-trace-dir D`
now makes each duel side keep a full GameLogger and write `<job>_gi<g>_{A,B}.{json,txt}`; the mulligan is then computed
on the side thread, which the sharing identity gate showed changes nothing). All 40 re-played duels have EXACTLY
exp2's digests, winners and rounds. Renderer: `build/scratch/duel/lossrc/summ.py <job>...` (per turn: actions, hand,
own board, the opponent's projected board, life); self-damage tally: `lossrc/selfdmg.py`.

Categories (one primary per game):
* **(i) passive-opponent lookahead -- an answer was there and went unused** (what the R arm addresses). EE held a
  castable Parallax Wave / Oblivion Ring / the Enchanted Evening + Calming Verse wipe, or had a Wave on the
  battlefield with fade counters, and instead spent its mana on goldfish development (Wild Growth, Utopia Sprawl,
  Enchantress's Presence, Exploration, Idyllic Tutor), cast the goldfish combo half (EE, Opalescence), ATTACKED with
  its only blockers, or exiled one attacker of several -- while the opponent's visible board was its death.
* **(ii) the opponent developed a kill the public board did not show**: Natural Order / Craterhoof / World War Hulk
  into Worldspine Wurm the turn it attacks; burn spells. No public-board lookahead sees these.
* **(N) no answer castable in time**: the threat was visible but EE's hand and mana held nothing that stops it.
* **(iii) keep / mana**: stuck on 2-3 lands, or a mulligan to 5.
* **(E) the opponent's enchantment removal** (Reverent Silence, Fiery Justice): the weakness the USER names.

| opponent | n | (i) clear | (i) weak | (ii) | (N) | (iii) | (E) | survive the kill without own land damage |
|---|---|---|---|---|---|---|---|---|
| stompy | 7 | 2 | 0 | 5 | 0 | 0 | 0 | 4 |
| burn | 6 | 0 | 0 | 6 | 0 | 0 | 0 | 6 |
| merfolk | 6 | 2 | 2 | 0 | 1 | 1 | 0 | 1 |
| critter | 6 | 2 | 1 | 0 | 2 | 1 | 0 | 2 |
| elementals | 6 | 5 | 0 | 0 | 1 | 0 | 0 | 5 |
| spirits | 3 | 2 | 1 | 0 | 0 | 0 | 0 | 1 |
| dragons | 3 | 1 | 1 | 0 | 0 | 1 | 0 | 2 |
| antilife | 3 | 0 | 0 | 0 | 1 | 0 | 2 | 0 |
| **all** | **40** | **14** | **5** | **11** | **5** | **3** | **2** | **21** |

Example games (job names in exp2; replay any with the manifest in `lossrc/`):
* (i) `B__elementals__e123_g04`: T4 EE casts Wave and exiles ONE Flamekin Harbinger, leaving Brushfire Elemental and
  Mossborn Hydra with four fade counters unused; dies next turn at -1 to 15. `e154_g13`: holds Wave from T1, T3 has 4
  mana and casts Enchantress's Presence at 7 life facing four elementals; dies at 0. `e164_g15`: T3 casts Enchanted
  Evening (the goldfish line, Verse next turn) instead of Wave; dies at -2 before the Verse. `e147_g14`: T4 casts
  Opalescence and attacks with both Presences (its only blockers) holding Wave; dies at -1.
* (i) `B__merfolk__e176_g13`: holds Oblivion Ring T2-T3 and casts Sterling Grove / Presence at 8 life facing Lord of
  Atlantis; dies at -1. `e096_g17`: casts Wave on T2, never activates it, dies at -11 with five counters.
* (i) `B__critter__e120_g07`: Wave in hand from T1, cast T4 and never activated against Serra Ascendant; ORing held;
  dies at -4. `e172_g07`: at 1 life attacks with every Opalescence creature holding ORing and Verse.
* (i) `B__spirits__e085_g18`: EE is on the battlefield and Verse in hand (the one-sided wipe), 7 mana; casts Wave +
  Idyllic Tutor, does not activate Wave, dies at -9. `B__stompy__e001_g04`: Wave on the battlefield with counters,
  casts Calming Verse instead of exiling Worldspine Wurm; dies at exactly 0.
* (ii) `B__stompy__e017_g08`, `e041_g08`: two Natural Orders on round 3 into Craterhoof + Ghalta, 23 damage from a
  board of three mana elves. Burn: all six die on round 3-4 mostly to spells (Bolt, Shard Volley, Skullcrack).
* (N) `B__critter__e199_g18`: two Enchanted Evenings and no Verse. (iii) `B__critter__e004_g09`: two lands.
  (E) `B__antilife__e025_g18`: Reverent Silence destroys EE's whole board.

Findings that cut across the categories:
* **Own land damage decides about half of the losses.** EE pays 3.6 life on average to its own fetches and shock lands
  by round 3-4 (always Temple Garden untapped: 1 for the fetch + 2 for the shock, typically 3 on turn 1). In 21 of 40
  losses EE would have survived the killing attack without it (all six burn losses died at 0 to -5). In goldfish life
  is free, and EE's provider does not offer the tapped shock (USER ruling 2d; plan 6 item 9). It does not turn many of
  these into wins by itself (EE's kill turn is 6-7), but it buys the turn a lock piece needs.
* **CHANNEL DEFECT (fixed in the worktree, not in the frozen exp3 binary): a Parallax Wave exile or a bounce of a
  projection crossed as DESTROY.** Projections are numbered from 700000, above the spawn base 500000, and every engine
  "is this a token" test of the form `is_token || number >= kFirstOppSpawnNumber` read a projection as a spawn, so
  `FadeExilePermanent` / `ReturnPermanentToOwnersHand` made it cease to exist and `Diff` reported "gone without a
  trace". In the owner's state the creature then died: dies triggers fired (Worldspine Wurm's three 5/5 tramplers,
  `B__stompy__e132_g03`), the card went to the graveyard, and a Wave exile never came back when the Wave left (which
  mostly FAVOURS EE). Fix: `GameState::IsSpawnNumber` (500000 <= n < 700000) at the 11 token tests; unit test "the
  engine's own exile and bounce of a projection cross as exile and bounce". Oblivion Ring's exile was unaffected.
* **Held fetchlands (missed land drops).** In 3 of 40 EE skipped a land drop while holding a fetchland
  (`critter__e004` T2, `elementals__e123` T2, `critter__e199` T3); in `e123` that delayed Wave by a turn. Likely the
  accepted clairvoyance (EE sees its library order; a fetch shuffles it), so it is an engine-model artifact that
  matters more in a duel. Not yet root-caused.
* **The keep-table asymmetry is not what decides these games**: EE's kept-hand size barely moves its duel win share
  (all 1,300 B duels: 7 cards 29%, 6 cards 30%, 5 cards 26%), and only 3 of 40 losses are keep / mana losses. Its
  size is measured by the Bnk arm in exp3.

**The same pairs under R (exp3, traced R replays in `build/scratch/duel/lossrc/r1/`).** Of the (ii) games none moves
(as expected). Two (i) games now WIN (`dragons__e162`, `dragons__e007`). `R__stompy__e001_g04` is the channel defect
in action: under R the lookahead DOES see Worldspine Wurm's attack and EE exiles it with Wave on its round-4 turn,
but the exile crosses as a destroy, Stompy gets three 5/5 Wurm tokens and EE dies at exactly 0 (a correct exile
leaves EE at 15). `R__critter__e172_g07` stays a loss: at EE's round-4 turn the visible board does not threaten
lethal (Serra Ascendant is still a 1/1 below 30 life; Ajani's Pridemate grows with each life gain), so R's
"attack with the current board" opponent sees no danger -- the development gap again. `R__critter__e120_g07` shows R
doing what it should: Wave exiles Pridemate and Serra Ascendant on round 4, then Ocelot Pride, Soul Warden and a Cat
token with Oblivion Ring on round 5, and EE lives two rounds longer -- and still dies at -1 on round 7, having paid
about 6 life to its own fetches and Temple Gardens. R plus a searched shock / fetch (USER ruling 2d) is the pair.

Reading: about half of the losses (19 of 40; 14 clear) are the passive-opponent lookahead, which R tests. About a
quarter (11) are kills no public-board model can see (Stompy's Natural Order, Burn's spells); these need an opponent
that DEVELOPS in the lookahead (spec 2.4: the sidecar clock on a seeded guess of its hand) and, for Wave, an
instant-speed response window (plan 6 item 7). Note that R's opponent model attacks with the CURRENT board only, so
it misses (i) games whose lethal needed one more creature or a landfall pump (`elementals__e154`: Akoum Hellhound's
landfall) -- exp3 measures how many it catches.

## 4. (c) Predictability from EE's solo game, and the cheap score

Target: arm B's EE win (by 12) per pair; models fitted offline and scored HELD OUT by EE game (10 folds).

| model | log loss | Brier | accuracy | AUC | max per-deck abs bias | mean per-deck abs bias |
|---|---|---|---|---|---|---|
| control mode race_win (no fit) | 1.972 | 0.285 | 71.5% | 0.670 | 67.0 pp | 20.4 pp |
| S0 LOWER race_win (no fit) | 2.057 | 0.297 | 70.2% | 0.632 | 71.0 pp | 17.8 pp |
| constant (base rate) | 0.601 | 0.205 | 71.2% | 0.500 | 71.2 pp | 22.3 pp |
| logit: control mode (cm_win, K-E, play) | 0.511 | 0.169 | 76.3% | 0.737 | 68.2 pp | 17.7 pp |
| logit: control mode + S0 LOWER | 0.506 | 0.166 | 77.1% | 0.755 | 68.0 pp | 17.4 pp |
| logit: EE solo features + gauntlet K / board | 0.470 | 0.155 | 77.8% | 0.803 | 50.4 pp | 12.8 pp |
| logit: all of the above | 0.456 | 0.149 | 79.3% | 0.817 | 50.2 pp | 12.6 pp |
| logit: all + deck (the CHEAP SCORE) | 0.319 | 0.103 | 85.8% | 0.917 | 0.9 pp | 0.3 pp |

* Control mode's raw race_win is worse than a constant on log loss (it is confidently wrong on the channel-gap decks
  and on the creature decks). Fitted, it reaches AUC 0.74.
* The cheap score (EE solo-game features + the gauntlet game's K and board + a per-deck intercept) reaches AUC 0.92
  held out, and per EE game it correlates 0.75 with the duel share (control mode 0.41; 196 EE games with >= 3 pairs,
  6.6 pairs on average). Its per-EE-game MSE vs the duel share (0.0244) is BELOW the duel's own sampling noise
  (~0.032), i.e. the model error is not separable from duel noise at 6.6 pairs per game; control mode's per-game
  model error sd is 0.246, which a duel estimate matches with ~3 duels per EE game.
* **Caveat that decides how much this is worth:** the cheap score is fitted to THIS duel model, which misses the
  USER's anchor by 30-40 pp (section 3). It predicts S1's duel well; whether it predicts real play is exactly as good
  as S1 is. Refit it after the race lookahead (and the channel gaps) move the duel toward the anchor. The per-deck
  intercept carries most of the gain (AUC 0.82 -> 0.92), so on a new deck it needs that deck's duels first.

## 5. The RSS growth

STATE (2026-12-04 ~21:30 UTC, sixth agent): the growth is caused by the THREAD CHURN; a per-worker side-thread pool
removes it with identical play; the exact owner is not yet named.

* **Thread churn, not the allocator, not the duel's own data.** One-thread probe (`build/scratch/duel/poolprobe/`,
  `duelleak` Merfolk vs Goblins d3, 20 duels, live heap after each duel): fresh threads per duel (the shipped route)
  grow +1.2 MB per duel, 18.9 -> 42.6 MB under jemalloc (`stats.allocated`) and 18.2 -> 45.9 MB under glibc malloc
  (`mallinfo2().uordblks`, `duelleak_glibc`). So it is NOT jemalloc accounting. With the pool
  (`MTG_DUEL_THREAD_POOL`, below) the heap moves with what the live threads' caches hold (27-65 MB) and shows no trend
  (39.7 MB after 20 duels). All 20 duels have the same winner and round with and without the pool, and every exit-time
  cache counter (`[rollout-game-cache]`, `[solve-memo]`, `[game-line-cache]`, `[inwin-cache]`, ...) is identical.
  (exp2/exp3 sides run EE at d5 b20, whose per-thread caches are far larger: ~16 MB per duel in the 24-thread heap diff.)
* **Re-reading the valgrind run** (`tlsprobe/vg.txt`, 2 duels d2): "0 still reachable" was not "released at exit":
  4.35 MB in 57K blocks are "possibly lost" (in use at exit, only interior pointers left), from the side threads'
  search code (manaoracle PayOption copies, CollectActions, plan enumeration, FSLineWin, SolveWithLookahead,
  PayRefineSnap, McTier1Insert). Many different caches, one common fate: they outlive their thread and are never
  freed. The lead is thread_local storage whose destructors did not run (its interior pointers survive in the cached
  thread stack). Not proven.
* **The fix built (worktree, not in the frozen exp3 binary): `MTG_DUEL_THREAD_POOL`, DEFAULT ON** (`=0` restores a
  fresh thread per side). Each calling batch worker keeps its finished side threads (at most 3: two sides plus a
  computed mulligan) and hands them to its next duel, which is exactly what a goldfish worker does game after game: every
  per-game cache is cleared at the start of the side's game (HandleMulligan, or the shared mulligan's explicit
  `TurnSolver::ClearPerGameCaches`). Owed before trusting it at scale: the duel identity gate on the new binary
  (sharing manifest, `scripts/duel_ident.py`) and the 24-thread RSS probe (`rss_probe.sh`, after exp3 frees the box).
* NEXT to name the owner (not needed for the fix): valgrind with `-g` on 5 duels pool off vs on, compare the
  possibly-lost stacks; break on `__call_tls_dtors` in a side thread to see whether the caches' destructors run.
* The allocator is **jemalloc** (linked by CMake), so glibc arena retention is ruled out. jemalloc's own stats on a
  24-thread duel batch (`build/scratch/duel/rss1/noshare`) at 7 min: allocated 9.2 GB, resident 10.2 GB: the growth
  is LIVE allocations, not fragmentation.
* jemalloc heap-profile diff t=150 s -> t=600 s (`build/scratch/duel/rss1/heap`, +295 duels, +4.8 GB): all on the
  duel SIDE threads' search path: the payable-mana cache (`McTier1Insert` 2.4 GB), manaoracle pay structures
  (`SnapPayFields`, `PayOption`, `BuildSources`, a map) ~1.5 GB, plan enumeration, TT stores.
* Reproduced on ONE thread by a standalone probe (`build/scratch/duel/tlsprobe/duelleak.cpp`, links libmtg-core.a):
  Merfolk vs Goblins d3 b20, jemalloc stats.allocated 18.9 -> 149.8 MB over 20 duels. Unchanged with
  `MTG_TIER2_OVERFLOW=0`, `MTG_LEGACY_MANA_CACHE_ACROSS_GAMES=0`, `MALLOC_CONF=tcache:false`.
* Valgrind memcheck (jemalloc intercepted, 2 duels d2, `tlsprobe/vg.txt`): NO leak at exit beyond the card DB load
  (0 still reachable, 29 KB definitely lost). So the memory is released by process exit, while jemalloc reports it
  live mid-run: the owner is freed at thread exit or static destruction, or jemalloc mis-accounts frees made by C++
  TLS destructors after its own per-thread state was torn down. Not resolved yet.

## 6. Gates on the second slice (shared mulligan, race lookahead)

Binary `build/frozen/duel/46072c4bd2af/mtg` (HEAD:src of ceba1cfdf; first build of the second slice, clean, no
compile fixes needed).

* **Unit suite:** 4424 / 4424 (`scripts/unit_par.sh`, 96 shards, 24 cores), Duel* 10 / 10 included.
* **Goldfish identity** vs the frozen v4 binary (`build/scratch/duel/identity/{base,new_s5}`): 12 / 12 jobs, 62 games,
  identical digest / avg / units. The two hooks (GameEngine's rollout opponent turn, TurnSolver's
  SimulateEndAndStartNextTurn) are inert outside a duel side thread.
* **Shared-mulligan identity** (`build/scratch/duel/s4/ident`, 54 mini duels + 13 solo games, `scripts/duel_ident.py`):
  old binary vs new with `share_mulligan: false`: 0 differences (54 duels, 67 jobs); new unshared vs new shared:
  **0 differences** -- not even the cold-cache change (the duel's turns no longer inherit the bottoming playouts'
  warm per-game caches) moved a line. Mulligan routes: 23 computed, 85 shared. CPU: duel sides 448.8 s -> 176.3 s
  (0.39x), all jobs 0.41x, on a set with only 2.3 duels per EE seed; exp2-sized runs (~30 duels per seed) save more
  (projection in section 2).
* **Race lookahead, EE game 72 vs stompy gi 3** (`build/scratch/duel/s4/race72/run`, arms B and R, logged): R does
  NOT change the game: EE's digest is identical in B and R and EE dies on round 4 either way, from 14 life to -13 in
  ONE attack (27 damage). Stompy Surprise is an elf-ramp deck into Natural Order / Craterhoof Behemoth / Ghalta; it
  dealt no damage in rounds 1-3, so at EE's round-3 turn the projected board's "attack with everything" clock was
  nowhere near lethal and no Wave line could look better. This is the known gap of the opponent model (it never
  develops: no haste, no pump, no tutor from hand), not a lookahead defect. The lookahead ran (`la=4787/5792`:
  4,787 opponent combats, 5,792 block declarations scored) and was CHEAPER than B here (EE side 1.2 s vs 1.5 s, 36k
  vs 46k units): lines that die are cut early. No need to drop the lookahead's blocks to RulePlan.

## 6b. Gates on dddef8a13 (channel fix + side-thread pool; seventh agent, 2026-12-04)

Binary `build/frozen/duel/ff2713ec727e/mtg` (HEAD:src of dddef8a13), full-core Release build, no compile fixes needed.
* **Units:** 4425 cases; 2 real failures, both fixed by test renumbering (5442930d4): the Parallax Wave tests in
  `test_enchanted_evening_lock4.cpp` numbered their spawn bodies 700001+, which `IsSpawnNumber` now reads as duel
  projections (real spawns count up from 500000). TRAP: the other failures (8 `evasion:*` cases) came from running the
  FROZEN copy of `mtg-test`: `ResolveHeuristicDefaultsPath` resolves `src/cards/data/cards.json` by walking up from the
  EXECUTABLE, so a binary under `build/frozen/` reads the PRIMARY checkout's cards.json. Run units from the worktree's
  own `build/Release/mtg-test` (it passes them). The batch binaries are unaffected (`--cards-json` is explicit and
  `heuristic_defaults.env` is identical in both trees), but keep it in mind for any frozen-binary run.
* **Goldfish identity** vs frozen v4 (`build/scratch/duel/identity/new_s6`): 12 / 12 jobs identical (digest, avg,
  units).
* **Duel identity** (sharing-gate manifest, 54 duels + 13 solo, `scripts/duel_ident.py`): pool ON vs pool OFF
  (`MTG_DUEL_THREAD_POOL=0`) **0 differences** (not even units); new vs the exp3 binary 46072c4bd2af: 22 lines differ,
  ALL in `units` only (every digest, winner, round and life identical): the channel fix changes search work inside the
  lookahead (a projection the search exiles no longer "ceases to exist"), and this set has no real Wave exile / bounce
  message, so no play moved.
* **24-thread RSS probe** (`build/scratch/duel/s6/rss`, the rss1 no-share manifest, 1,208 duels, 24 threads, 32 min):
  RSS 4.1 GB at 2 min, 5.0 GB at 10 min, a peak of 8.0 GB at 18 min, then 5.0-5.5 GB to the end (no trend). The
  same manifest on the pre-pool binary (`rss1/noshare`) was at 9.8 GB after 7.3 min and still climbing (exp2's run2
  reached 35 GB at 1 h 41 min). The pool BOUNDS the growth; the remaining swing is the 24 live duels' search memory
  and the capped process-wide caches (plan cache 1.5 of 2.4 GB at 10 min). exp4 keeps the RSS cap + resume loop as a
  safety net only.

## 8. Model fixes after exp3 (seventh agent, 2026-12-04; commits 953b4d69d, 6c86d86eb)

Each is a duel-only switch (a thread-local set on a duel side thread after its mulligan; false on every goldfish,
control and mulligan thread, so goldfish play is unchanged by construction), with a manifest key per side.
* **(a) Searched land life** (USER ruling 2d; `land_life`: `searched` DEFAULT | `rule`). In a duel the fetchland's
  land drop fans EVERY target (the provider's `OnPlayFetchWidth` top-1 is skipped), so EE can fetch a basic Forest /
  Plains instead of Temple Garden; a hand Temple Garden's pay vs tapped is two land options (Blood Sun's
  `LandShockPayPinned` route); and a FETCHED Temple Garden carries the same pin (`FetchedShockPayPinned`, pin carried
  to `EnterLand` through `FetchedShockPinScope`; checked on the post-fetch life). It only ADDS options (completeness;
  "do nothing" untouched). Without the race lookahead (arm B) nothing prices EE's life, so ties keep the old order
  (pay first); under R the opponent's attacks price it. Known gaps: holding the fetch (saving the 1 life) is not
  offered at life > 3 (`ConsiderFetchHold`), and a top-of-library (Courser) fetch gets the width but not the pin.
* **(d) Vexing Devil's choice is the defender's** (USER ruling 2c; `vexing`: `defender` DEFAULT | `rule`; set on the
  Devil CASTER's side). `DuelDefenderLetsDevilThrough`: the defender declines the 4 damage (the Devil stays a 4/3)
  when its public board has a Parallax Wave or a creature with power >= 3 or toughness >= 5, OR the round is >= 4, OR
  taking 4 would leave it at <= 8 life; otherwise the passive rule. The thresholds are the agent's default (open USER
  question). An opponent model (the other player's choice), not a pick among the searching side's options.
* **(e) Block prune for obvious cases** (USER ruling 1b; `block_prune`: `on` | `off` DEFAULT, set on the DEFENDING
  side). LOSSY, so off until the USER decides on the measurement. A side's possible combat tricks are read from its
  decklist (instant / flash nonland cards with a combat effect: damage, pump, creature removal / bounce / tuck, Boros
  Charm, flash creatures; Force of Vigor is not one) and judged possible from its untapped lands (alternative costs
  always payable). With none possible on either side, every declaration that leaves an attacker with a safe single
  block (the blocker survives: toughness > its combat damage, no deathtouch, not a reflector) unblocked is removed; the
  finite-budget cap (64) then applies after the prune. Real blocks and the race lookahead's. `[duel-cost] ... prn=<real
  removed>/<lookahead removed>`.
* Not built this session: (b) an opponent that DEVELOPS in the lookahead (spec 2.4: the opponent deck's value
  sidecar / horizon rollout on ONE seeded determinisation of its hidden zones) and (c) the instant-speed response
  window (plan 6 item 7). Both are larger designs; see the handoff.
* Unit tests (`test_duel.cpp`): fetch fan + fetched-shock pins with their life outcomes, the hand shock pin, the
  post-fetch life threshold, flag-off inertness; the Devil's defender rule per clause; the prune's safe / unsafe /
  trick-possible cases and the trick classifier (Lightning Bolt yes, Force of Vigor no).

## 8b. exp4: the model fixes measured (ninth agent, 2026-12-05)

exp4 (DONE 2026-12-05 01:24 UTC; frozen binary `build/frozen/duel/d30c65016996/mtg`, 8,600 jobs, 100 duels per deck
per arm; summary `build/scratch/duel/exp4/summary.md` by `logs/duel/lossrc/exp4_summary.py`). Arms: B (no race), R
(race lookahead; searched land life, Devil defender rule, no block prune: the exp4 defaults), Ra, Bnk (opponent keep
table off), RL0 = R with the OLD land rule (`land_life: rule`), RP = R with the block prune on, RV0 = R with the
passive Devil rule (the two Devil decks only).

**EE duel win share, equal weight over 16 decks: B 27.6%, R 29.2%, Ra 29.8%, RL0 29.3%, RP 28.9%.** Against the USER
anchor (>50%, ~60% vs the current creature lists) this is still a LARGE MISS. **Keep-table asymmetry (USER 2e): all 16
opponents ship a keep table, EE has none.** Bnk measures it on four decks: 25.8% vs B 22.0% on those four (giants +8,
merfolk +4, stompy +2, critter +1), real but small next to the 20-30 pp gap.

| deck | B | R | RL0 | RP | RV0 | R-B (se) | RL0-R (se) | RP-R (se) | RV0-R (se) |
|---|---|---|---|---|---|---|---|---|---|
| antilife | 17 | 16 | 16 | 16 | - | -1.0 (2.2) | 0.0 (0.0) | 0.0 (0.0) | - |
| breaching | 0 | 0 | 0 | 0 | - | 0 | 0 | 0 | - |
| burn | 7 | 7 | 6 | 7 | - | 0.0 (1.4) | -1.0 (1.0) | 0.0 (0.0) | - |
| creature_giving | 54 | 59 | 62 | 59 | - | +5.0 (4.8) | +3.0 (3.3) | 0.0 (0.0) | - |
| critter | 12 | 14 | 15 | 14 | - | +2.0 (3.2) | +1.0 (2.2) | 0.0 (0.0) | - |
| cyclone | 57 | 65 | 58 | 67 | - | +8.0 (3.7) | -7.0 (2.9) | +2.0 (1.4) | - |
| dragons | 28 | 31 | 35 | 31 | - | +3.0 (3.3) | +4.0 (3.5) | 0.0 (0.0) | - |
| elementals | 13 | 14 | 13 | 13 | - | +1.0 (2.2) | -1.0 (1.0) | -1.0 (1.0) | - |
| giants | 54 | 49 | 49 | 48 | - | -5.0 (2.6) | 0.0 (2.5) | -1.0 (1.0) | - |
| merfolk | 11 | 14 | 17 | 14 | - | +3.0 (3.3) | +3.0 (2.2) | 0.0 (0.0) | - |
| mill | 100 | 100 | 100 | 100 | - | 0 | 0 | 0 | - |
| modernrwburn | 1 | 1 | 1 | 1 | 1 | 0 | 0 | 0 | 0.0 (0.0) |
| onedropburn | 3 | 4 | 4 | 4 | 1 | +1.0 (1.0) | 0.0 (0.0) | 0.0 (0.0) | -3.0 (1.7) |
| pd | 56 | 55 | 52 | 52 | - | -1.0 (3.3) | -3.0 (3.0) | -3.0 (1.7) | - |
| spirits | 17 | 20 | 23 | 20 | - | +3.0 (3.3) | +3.0 (1.7) | 0.0 (0.0) | - |
| stompy | 11 | 18 | 18 | 17 | - | +7.0 (3.3) | 0.0 (1.4) | -1.0 (1.0) | - |

Readings:
* **R vs B: +1.6 pp** (exp3: +1.8). Cyclone +8, stompy +7, giants -5. The race lookahead alone does not move EE toward
  the anchor.
* **Searched land life (R) vs the old rule (RL0): -0.1 pp net.** Cyclone +7 for the search; dragons, spirits,
  merfolk and creature giving 3-4 better with the OLD rule; burn unchanged (6 vs 7). Paired flips R/RL0: dragons 12
  (9 for RL0), creature giving 10 (6), cyclone 9 (1), pd 7 (1), giants 6 (3), merfolk 5 (4), critter 5 (3),
  spirits 3 (3).
* **ROOT CAUSE (4 paired R-loss / RL0-win games replayed with logs at the exp4 binary, `build/scratch/duel/rl0rc/`):**
  1. **Life is a TIE in EE's search, so the searched options fall to the old order or to chance.** The goldfish
     objective prices EE's life only through the race lookahead's opponent combat, and early (no opposing board)
     nothing prices it: merfolk e096_g17, R cracks Wooded Foothills into an untapped Temple Garden on turn 1 with
     nothing to cast (16 life after round 1) where the rule played a basic Forest (19). The tie keeps "pay first".
  2. **The other direction costs colours the search horizon does not see.** spirits e035_g16, R fetches a basic Forest
     on turn 1 (19 life vs 17) but then has no second white source: Idyllic Tutor fetches Enchanted Evening instead of
     Parallax Wave, and EE dies in round 5 where the rule's Temple Garden line casts Wave on turn 3 and wins round 6.
  3. **A changed fetch target re-deals the rest of EE's game.** A fetch removes a different card and shuffles, so
     every later draw differs: after the first changed fetch the pair is no longer paired, and the per-deck deltas
     of 3-4 pp (se 2-3.5) are mostly that noise. dragons e007_g06 diverges at turn 6 with identical lands and life:
     the wider fetch fan at the same 20 ms budget changes the main-phase plan (Opalescence + attack, believing the race
     won, `tier=2 clock=-2`, instead of Parallax Wave on two dragons), and the race model misses the 12 damage the
     dragons deal next turn (the passive / board-only opponent again).
  So searched being no better than the fixed rule is the EVALUATION, as suspected: the option set is right, the leaf
  cannot price life (no opponent development, no burn in hand) or colour access beyond the horizon. Two proposals:
  (a) in a duel, ORDER the life-free option first on a tie (tapped shock, basic fetch target) -- an ordering, not a
  prune, so it stays complete; (b) the development forecast (exp5 RD vs RL0D below) is the arm that should make the
  search pay for life where it matters (burn, the aggro decks).
* **Block prune (RP vs R): -0.3 pp net, PD -3 (se 1.7), cyclone +2; side CPU unchanged** (within 1-2%). It buys
  nothing measurable. Recommendation to the USER: keep it OFF (it is lossy and the measurement shows no gain).
* **Vexing Devil defender rule (R vs RV0): +3.0 pp on One-Drop Burn (se 1.7)**, 0 on Modern RW Burn (1% either way).
  Default stays ON (USER ruling 2c); the thresholds are still the agent's (open USER question).
* Identity between runs: B vs exp3 B and R vs exp3 R moved 0-6 pp per deck with flips (the channel fix + side-thread
  pool of dddef8a13 landed between them), as expected.

## 9. Instant-speed responses (c) and the development forecast (b) (eighth / ninth agents, 2026-12-05)

Built by the eighth agent (26f17a367, design in the handoff), compiled and gated by the ninth (517630eb4; frozen
binary `build/frozen/duel/a534f84dcead/mtg`).
* **(c) Response window** (`respond`, DEFAULT ON: it only adds options, "pass" is always candidate 0). Parallax Wave's
  fade counters exile attackers at the opponent's real combat, searched jointly with the blocks (every subset up to
  the counters left, complete at budget 0, cap 16 otherwise), scored by DefenderLeaf under a counter price (each unspent
  counter removes one of the attacker's biggest creatures as a future exile) and, inside that search only, with
  survivors HEALED (`t_leaf_heal`: marked damage wears off at cleanup; without it the leaf spent a counter to spare a
  wall 5 temporary damage, caught by the unit test). EE's own race lookahead uses the same joint search. Force of Vigor
  answers a cycle Unpredictable Cyclone would replace: pass / every 2-set / every 1-set of the cycler's artifacts and
  enchantments, each scored on a copy with the cycler's hidden zones determinised and the walk resolved.
* **Force of Vigor's payment is searched (ninth agent; CLAUDE.md "no greedy pick in the search window").** The WIP
  exiled "the cheapest other green card", a greedy pick. Now: mana when EE's untapped sources pay it (a sound
  dominance: the sources untap before EE can use them, and for a second Force in the same window the exchange argument
  holds), else the exiled card is SEARCHED (`SearchPitch`, on EE's thread after the opponent's turn, on EE's state as of
  before that turn, so it uses nothing EE did not know at the cast): one candidate per card name (identity fold), each
  exiled on a copy, EE's next 2 turns played by a copy of EE's engine at its settings with ONE library shuffle shared by
  all candidates, scored loss < DefenderLeaf < win (earlier better). Ties keep the cheapest (an ordering, not a prune).
  Known gap: the leaf prices boards and the race, not EE's lock pieces, so most candidates tie and the cheapest is kept;
  a sharper leaf for EE is the open item.
* **(b) Development forecast** (`develop`, DEFAULT OFF: an opponent model; acts only with `race`): before each turn the
  other side's next 3 turns are played by its own engine on one determinisation, and the lookahead adds what it
  developed (combat stats, new attackers, burn).
* **Smoke** (`build/scratch/duel/s9/smoke`, 36 duels with logs: RW / RDW x stompy, burn, merfolk, cyclone + 12 more
  Cyclone RW): the Cyclone cycle hook fires on the real state (`force of vigor on Unpredictable Cyclone in response to
  cycling Street Wraith`, 6 casts in 15 RW Cyclone duels, all by pitch; the pitch search saw 1-3 names); Wave exiled
  Emrakul, Lord of Atlantis, Kumena's Speaker, Llanowar Elves, Goblin Guide + Eidolon. Forecast cost per side (12 RDW
  duels): EE forecasting the opponent 50 s CPU (4.2 s/duel), the opponent forecasting EE 78 s (6.5 s/duel; stompy 7.5
  s/duel since EE's turns are the expensive ones). Kept on both sides for exp5.
* Gates: units 4434/4434; goldfish identity 12/12 vs frozen v4; duel identity with respond off = exp4's R on 64/64
  duels (exp5's R0 arm re-checks all 1,600).
* **exp5 DONE** (01:54-05:46 UTC, one iteration, rc 0; 8,000 jobs over exp4's R pairs; frozen
  `build/frozen/duel/a534f84dcead/mtg`; table `logs/duel/exp5-summary.md`, from
  `python3 logs/duel/lossrc/exp5_summary.py build/scratch/duel/exp5/batch.err build/scratch/duel/exp4/batch.err`).
  Arms: R0 (respond off), RW (respond on), RD (develop on), RDW (both), RL0D (develop on + the OLD land rule).
  **Identity: R0 = exp4 R on 1,600 / 1,600 duels.**

  **EE duel win share, equal weight over 16 decks: R0 29.2%, RW 37.4%, RD 31.8%, RDW 43.1%, RL0D 30.1%.** Over the 12
  creature decks (without mill, a channel gap at 100%, and the three burn decks): RDW 47.0%. Against the USER anchor
  (>50%, ~60% vs the current creature lists) RDW is the first arm near it, still short. **Keep-table asymmetry (USER
  2e): all 16 opponents ship a keep table, EE has none** (exp4 Bnk: +3.8 pp on four decks when the opponent's is off).

  | deck | R0 | RW | RD | RDW | RL0D | RW-R0 (se) | RD-R0 (se) | RDW-R0 (se) | RD-RL0D (se) |
  |---|---|---|---|---|---|---|---|---|---|
  | merfolk | 14 | 35 | 22 | 54 | 16 | +21 (4.6) | +8 (3.7) | +40 (5.3) | +6 (2.8) |
  | elementals | 14 | 28 | 31 | 48 | 27 | +14 (3.5) | +17 (4.3) | +34 (5.2) | +4 (2.8) |
  | spirits | 20 | 36 | 28 | 53 | 22 | +16 (3.9) | +8 (3.7) | +33 (4.7) | +6 (2.4) |
  | critter | 14 | 29 | 20 | 43 | 20 | +15 (3.6) | +6 (3.7) | +29 (4.8) | 0 (2.0) |
  | dragons | 31 | 47 | 43 | 57 | 40 | +16 (3.7) | +12 (5.2) | +26 (5.4) | +3 (3.6) |
  | giants | 49 | 60 | 58 | 68 | 52 | +11 (3.1) | +9 (4.9) | +19 (5.1) | +6 (3.4) |
  | stompy | 18 | 25 | 18 | 36 | 15 | +7 (2.6) | 0 (2.8) | +18 (4.6) | +3 (2.2) |
  | burn | 7 | 16 | 7 | 20 | 8 | +9 (3.2) | 0 (2.5) | +13 (3.7) | -1 (1.0) |
  | cyclone | 65 | 75 | 63 | 74 | 58 | +10 (3.6) | -2 (4.3) | +9 (4.7) | +5 (3.3) |
  | pd | 55 | 62 | 51 | 61 | 54 | +7 (2.6) | -4 (5.3) | +6 (5.8) | -3 (3.6) |
  | creature_giving | 59 | 59 | 55 | 56 | 54 | 0 (3.2) | -4 (4.9) | -3 (4.8) | +1 (3.3) |
  | antilife | 16 | 20 | 8 | 14 | 11 | +4 (2.4) | -8 (3.1) | -2 (3.5) | -3 (2.2) |
  | onedropburn / modernrwburn | 4 / 1 | 5 / 1 | 3 / 1 | 3 / 2 | 3 / 1 | ~0 | ~0 | ~0 | 0 |
  | breaching / mill | 0 / 100 | 0 / 100 | 0 / 100 | 0 / 100 | 0 / 100 | 0 | 0 | 0 | 0 |

  Readings:
  * **The response window is the largest single fix: RW +8.2 pp, 144 pairs won vs 13 lost**, side CPU unchanged
    (709 Wave exiles, 25 Forces in 1,600 duels). Default ON stands.
  * **Development forecast alone: RD +2.6 pp (126 / 85 pairs), mixed** (antilife -8, se 3.1; creature giving / pd -4).
    **Together with responses it compounds: RDW +13.9 pp (284 / 62 pairs)**, above RW + RD: the forecast is what tells
    EE to hold Wave counters for what the opponent is about to deploy.
  * **Searched land life pays once the forecast prices life: RD vs RL0D +1.7 pp (62 / 35 pairs)**, against -0.1 pp
    without the forecast (exp4 R vs RL0). Consistent with the exp4 root cause (life was unpriced).
  * **Forecast CPU:** EE forecasting the opponent 5.9 s / duel, the opponent forecasting EE 22-25 s / duel (EE's turns
    are the expensive ones), i.e. +2-8% of duel CPU (stompy 83 -> 87 s, creature giving 772 -> 865 s per duel).
  * Weak spots, as the USER expected: Breaching 0%, all three burn decks 2-20%, antilife 14%; Cyclone 74% (Force of
    Vigor works: +9 with responses).

## 10. Counterfactual forecasts, the land tie order, determinism, and exp6 (tenth / eleventh agents, 2026-12-05)

**Forecast harm, root cause (tenth agent; replays `build/scratch/duel/s10/rc`).** 12 RD-lose / R0-win pairs replayed
under four arms: 11 of 12 losses come from EE's OWN forecast of the opponent (EE forecasts only: lose; opponent
forecasts only: = R0, win), 1 (pd e097) from the opponent's forecast of EE. The forecast is made before EE's turn and
its burn and development are applied in every lookahead line unconditionally, so removing an ENGINE (a noncreature, or
a burn creature) was worth nothing to the lookahead while removing a creature was worth its attack. EE's removal moved
from engines to creatures (antilife: O-Ring on Skyshroud Cutter / Birds / Ignoble Hierarch instead of Tainted Remedy;
creature giving: Birds instead of Varchild's War-Riders or Defense of the Heart; no removal instead of Suture Priest).
**Fix: `develop_alt` (counterfactual forecasts, DEFAULT ON with `develop`)**: the forecast is also played without each
noncreature nonland permanent of the opponent's start board (and, when the main forecast burns, without each nontoken
creature), on the same determinisation; a lookahead line that removed one reads that forecast.
Smoke (`build/scratch/duel/s11/smoke`, the 12 rc pairs, EE forecasting only, alt off vs on): EE's removal now goes to
the engines (antilife e094 / e180: Tainted Remedy; creature giving e080: Varchild's War-Riders then Defense of the
Heart; e170: Defense of the Heart; e151: Suture Priest; e008: Defense of the Heart), and 3 of the 12 losses turn into
wins (antilife e180, creature giving e008 / e080), none the other way. The pd cases (different early sequencing) do not
move: the open part.

**Loss classification under RDW (tenth agent, 21 replays, 7 per deck, `s10/cls`).** stompy: unseeable Natural Order /
Craterhoof 5, (N) 1, own life (L) 1; critter: keep / mana 3, (N) 2, weak removal 1, O-Ring target 1; elementals:
removal 3, (L) 2, keep 1, own-turn Wave counter 1. Own life payments decide or contribute in 12 / 21 (elementals 6 / 7):
an untapped Temple Garden with nothing cast on turn 1, shocks fetched untapped.

**`land_free_first` (DEFAULT OFF, USER question below).** The searched shock pay (hand drop or fetched, duel only,
`land_life`) has two options, PAY (untapped) and TAPPED; the solver keeps the first of tied lines, so the engine order
(PAY first) paid 2 life whenever the untapped mana was not used. `land_free_first` enumerates TAPPED first. It is
implemented as a PROVIDER ordering hook (`DecisionProvider::ShockPayPinOrder`, appended; the engine enumerates both pins
in the provider's order and falls back to PAY-first on anything but a permutation), so the engine makes no choice and
both options stay searched. Smoke (11 sampled RDW L-losses, W1 = alt on vs W1F = alt + free-first): turn-1 / turn-2
shocks now enter tapped when their mana is unused (elementals e031 +2 life, critter e095 / e170 +2, stompy e038: the
untapped turn-1 Temple Garden with nothing cast now enters tapped), and 2 of 11 losses turn into wins (critter e095,
elementals e031), none the other way. Where the untapped mana was spent (elementals e154: turn-1 Utopia Sprawl) it
still pays, as it should.

**Determinism (eleventh agent).** The RD antilife e008 replay that differed from exp5 was NOT pool history: the batch
route reproduces exp5's digest exactly (alone, after its R0 twin, with the duel log on). The difference was the REPLAY
route: `--game-trace-dir` disabled the shared mulligan and ran the mulligan on the side's own thread (the first slice's
route), which leaves that thread in a different state (warm per-game caches from the bottoming playouts, the mulligan's
own GameEngine) and played a different game on 1 of 24 exp5 develop replays. **Fix (2253d89d6):** a traced duel now
computes its mulligan on a helper thread exactly as the batch route does (with a full logger, never cached), so a traced
replay plays the batch game by construction. **Proof** (`build/scratch/duel/s11/det`, 17 RD / RDW duels over 8 decks +
e008): side-thread pool on vs off 17 / 17 identical; 2 threads vs 1 thread 17 / 17; the smoke's three duplicate e008
copies in one 24-thread batch identical to each other and to exp5; the fixed binary, batch route and traced route, each 17 / 17 identical to the old binary's batch run (the change is inert on play); and the failing case itself: the smoke ran TRACED on the fixed binary and its three e008 copies reproduce exp5's batch digest, where the old traced route gave f633ef63. (The old traced route also matched on these 17, so the defect was rare: 1 in 41 develop replays.)

**Turn-1 skipped land drop (elementals e071), verdict: budget starvation, not a rules or engine defect.** EE (on the
play, Utopia Sprawl + Forest + 2 Wooded Foothills + Force of Vigor + Sterling Grove) plays nothing on turn 1 only when
`race`, `develop` and `respond` are ALL on: race off, develop off or respond off each play Foothills + Sprawl on turn 1,
as the goldfish game does. The forecast says the opponent does nothing in its next 3 turns (burn 0, 0 attackers), so it
is not a "dead anyway" flattening. What changes is cost: EE's fresh turns use 20.0 k units each under RDW (the b20
budget is 18 k units, so every turn BINDS) against 6.9-9.8 k with any one of the three off; the lookahead's opponent
combats rise from 4.7 k (develop off) to 54.8 k and its Wave-exile searches from 0.8 k to 10.6 k. The first line (the idle
pass) is kept when the budget binds before a land line outscores it. Confirmed by budget: at EE budget 100 and 500 (5x / 25x; `build/scratch/duel/s11/e071/r2`) EE plays Foothills + Sprawl on turn 1, and both play the SAME game (digest b5111609), so the choice has converged by 5x. The duel is still lost (round 4, Elementals), so this pair's loss is not the land drop alone. So it is the CLAUDE.md "a budget may
re-price work, not make a line unfindable" case, satisfied (findable at a larger budget), but a real quality cost of the
lookahead's per-leaf price: the remedies are cheaper lookahead leaves (the Wave joint search re-run per leaf) or EE's
duel budget, both for the USER.

**Gates on the rebased tip + WIP (2253d89d6, frozen `build/frozen/duel/606a03097dc9/mtg`).**
* Units **4469 / 4469** (`scripts/unit_par.sh`, 24 cores) run against the WORKTREE's data: the test binary resolves
  data by walking up from `/proc/self/exe` (HeuristicDefaults.h), which from `build/wt/duel/Release` reaches the
  PRIMARY checkout's `src/`. So the binary was copied into a shadow root on the build volume
  (`build/scratch/duel/s11/ut/root`, every top-level entry a symlink into the worktree except `build/`) and run with
  that root as CWD (`build/scratch/duel/s11/units.sh`). The walk-up defect itself is reported to the USER.
* Goldfish / control identity vs the integration tip (`s10/base/mtg`): **12 / 12 jobs identical** (62 games).
* Duel sample (64 R0 duels of `s9/ident`) vs exp4 R: **58 identical, 6 differ** (2 change the winner: creature giving
  e002 EE win -> loss, pd e015 EE win -> no result in 15 rounds). Expected: the rebase brought the v5 blocking change
  (the Q3 RuleKills threat test feeds RulePlan, which is the attacker's lookahead model of the defender) and 18 card-data
  changes. Replayed with logs (`s11/blk`): each diverges at EE's own turn (different removal or attack, e.g. mill e009
  round 5: EE attacks into a board where the Hedron Crab block is now chosen; merfolk e008 round 4: the Lord / Hexcatcher
  blocks of the old run are gone), and giants e004 changes only the opponent's digest.
* Smoke 49 / 49 rc 0 (above).

**exp6 (RUNNING; started 07:10 UTC).** ONE pooled batch of 9,600 duels, frozen `build/frozen/duel/606a03097dc9/mtg`
(HEAD:src of 2253d89d6), cards frozen in `build/scratch/duel/exp6/cards.json`: arms C (RDW, develop_alt off), A (develop_alt
on), AF (A + `a_land_free_first`), each on exp5's 1,600 pairs + 1,600 new pairs (100 per deck). Loop
`build/scratch/duel/exp6_loop.sh` (cap / resume pattern of exp5), marker `build/scratch/duel/exp6/DONE` (or `STOPPED`),
log `exp6/loop.log`. First heartbeat 24 / 24 workers busy. Summary when done:
`python3 build/scratch/duel/exp6/summary.py build/scratch/duel/exp6/batch.err build/scratch/duel/exp5/batch.err`.
Anchor for the comparison: exp5 RDW 43.1% over 16 decks, 47.0% over the 12 creature decks, against the USER's >50% /
~60% vs the current creature lists. **Keep-table asymmetry (USER 2e): every opponent ships a keep table, EE has none.**

## 11. Non-clairvoyant forecast check, the shock pay off the search, fetch arms (twelfth agent, 2026-12-05)

**exp6b DONE: C 42.6%, A 44.0%** (16 decks, 1,600 pairs per arm = exp5's pairs; merged log
`build/scratch/duel/exp6b/merged.err`; `python3 build/scratch/duel/s12/summary6b.py build/scratch/duel/exp6b/merged.err
build/scratch/duel/exp5/batch.err`; thirteenth agent's write-up). EE win share (win by round 12), 100 paired duels per deck:

| deck | C (develop_alt off) | A (develop_alt on) | A-C pp (se; pairs to A / to C) | EE CPU s/duel C / A |
|---|---|---|---|---|
| antilife | 12.0 | 17.0 | +5.0 (2.2; 5/0) | 979 / 980 |
| breaching | 0.0 | 0.0 | +0.0 (0.0; 0/0) | 291 / 283 |
| burn | 21.0 | 23.0 | +2.0 (1.4; 2/0) | 168 / 142 |
| creature_giving | 52.0 | 63.0 | **+11.0 (4.0; 14/3)** | 776 / 780 |
| critter | 43.0 | 43.0 | +0.0 (0.0; 0/0) | 514 / 540 |
| cyclone | 73.0 | 72.0 | -1.0 (1.0; 0/1) | 373 / 381 |
| dragons | 61.0 | 63.0 | +2.0 (2.5; 4/2) | 246 / 252 |
| elementals | 45.0 | 42.0 | -3.0 (1.7; 0/3) | 149 / 137 |
| giants | 66.0 | 68.0 | +2.0 (3.5; 7/5) | 595 / 390 |
| merfolk | 53.0 | 53.0 | +0.0 (1.4; 1/1) | 1379 / 1362 |
| mill | 100.0 | 100.0 | +0.0 (0.0; 0/0) | 1104 / 1114 |
| modernrwburn | 2.0 | 3.0 | +1.0 (1.0; 1/0) | 414 / 412 |
| onedropburn | 3.0 | 5.0 | +2.0 (1.4; 2/0) | 380 / 373 |
| pd | 62.0 | 63.0 | +1.0 (3.6; 7/6) | 265 / 263 |
| spirits | 51.0 | 54.0 | +3.0 (2.2; 4/1) | 1319 / 1313 |
| stompy | 37.0 | 35.0 | -2.0 (1.4; 0/2) | 84 / 49 |
| **16 decks (equal weight)** | **42.6** | **44.0** | **+1.4; 47 / 24 pairs** | |
| **12 creature decks** | **54.6** | **56.1** | | |

Reading. The counterfactual forecasts (A) move the share +1.4 pp over 16 decks; the pairs split 47 toward A, 24 toward C
(two-sided sign test p ~ 0.007). The gain is concentrated where the tenth agent's root cause predicted it: creature_giving
(+11.0 pp, 14/3 -- the engine targets Varchild's War-Riders / Defense of the Heart instead of Birds) and antilife
(+5.0 pp, 5/0 -- Tainted Remedy). The three small negatives (elementals -3, stompy -2, cyclone -1; 6 pairs together) are
within noise and have no common mechanism found yet. A costs no measurable EE CPU (the lazy alts); the opponent
side's forecast CPU is 3.0x C's (134,913 vs 44,853 s over 1,600 duels), all of it the opponent's model of EE.
**The rebase's blocking change (C vs exp5 RDW, same pairs): 14 pairs toward exp5, 22 toward C** -- no clear net effect
(per deck within 2 se). **Against the anchor** (USER: EE >50% overall, ~60% vs the creature decks): A is 44.0% over 16
decks and 56.1% over the 12 creature decks -- short of the anchor by ~6 pp and ~4 pp -- **with the keep-table asymmetry:
every opponent ships a keep table, EE has none (USER 2e), which biases every number here against EE.**

**exp6 trimmed to exp6b (parent, 12:20 UTC).** USER 2026-12-05 Q2 rejected searching the shock pay, so arm AF and the
new-pairs set were dropped. exp6b = arms C (RDW, develop_alt off) and A (develop_alt on) on exp5's 1,600 pairs, same frozen
binary (`build/frozen/duel/606a03097dc9/mtg`), dir `build/scratch/duel/exp6b`. The resume REUSED all 1,846 games exp6
had finished (`[batch-partial] resume: REUSED 1846`), heartbeat 24 / 24. Summary when DONE (exp6's reused games print
their [duel] lines only in exp6's log, so feed both; the summary keys by pair, last line wins):
`cat build/scratch/duel/exp6/batch.err.iter1 build/scratch/duel/exp6b/batch.err.iter* > build/scratch/duel/s12/exp6b_all.err;
python3 build/scratch/duel/s12/summary6b.py build/scratch/duel/s12/exp6b_all.err build/scratch/duel/exp5/batch.err`.
Anchor: exp5 RDW 43.1% / 16 decks, 47.0% / 12 creature decks, vs the USER's >50% / ~60%. **Keep-table asymmetry (USER 2e):
every opponent ships a keep table, EE has none.**

**The develop forecast is NOT clairvoyant (USER Q1: "If this is clairvoyant the answer is no. If it is non-clairvoyant
then perhaps.").** Checked in code: `MakeForecast` (DuelRunner.cpp) plays a COPY of the forecast side's own state, after
`Determinise(st, 0, seed)` (DuelChannel.cpp) pools that side's hand into its library, reshuffles with a seed derived from
the game seed and the round, and redraws a hand of the same size; the forecaster's own board enters only through
`PublicView` (life, poison, permanents: no hand, no library). The response hooks (Force of Vigor, Wave) fire only on the
REAL state (`&s != r->real` returns), so the acting side's search never sees them; `SearchPitch` and `ReadResources` read
the RESPONDING side's own hand. So nothing reads the other side's real hidden zones. It is ONE determinisation per round
(noisy); a K > 1 average is not built (optional per the brief; default off).

**Shock pay off the search (USER Q2a).** `land_free_first` is DELETED (DuelHooks, the DecisionProvider hook
`ShockPayPinOrder`, `ShockPayPinEnumOrder`, manifest keys), and the duel no longer enumerates pay vs tapped for a hand
shock or a fetched shock (`FetchedShockPayPinned`, `g_fetched_shock_pin` deleted; Blood Sun's opted-in goldfish pin is
unchanged). Implemented in its place (committed as WIP on wip/duel-s1; it never linked -- see the handoff): an END-STEP
REFUND model -- the shock enters paid and untapped on its controller's turn, marked `Permanent::shock_refund_pending`; at
that turn's end step an untapped marked shock is tapped and its 2 life returned; the payer taps a marked shock last.
**SUPERSEDED -- NOT for exp7.** Its known deviations (USER: "Okay, we should fix those cases, then."): EE is 2 life lower
during its own turn, and an unused shock cannot give mana on the opponent's turn. More fundamentally it decides the ETB
choice with information from later in the turn, which the USER ruled out: "The only issue is that you cannot make
clairvoyant decisions like that. Better would be to play the land or crack the fetch at the earliest legal time prior to
when we need it." (A lazy pay -- pay at the first tap -- is out for the same reason.) The replacement is a TIMING model
(next agent): hold the shock drop / the fetch and play or crack it at the earliest legal time before its mana is needed;
needed now -> untapped, 2 life paid then; not needed this turn -> enters tapped as late as legal (a hand shock in EE's
last main phase, a fetch at the end of the opponent's turn).

**Fetch arms (USER Q2b, the default is the USER's).** Manifest duel key `fetch` / `a_fetch` / `b_fetch` =
`searched` (every target fanned; the default so far) | `top1` (the goldfish provider width: the shock) | `basic` (lossy
provider prune `DuelBasicFetchPrune`: the basics that cover every colour the hand lacks -- a hybrid pip is met by either
colour -- the full fan when none does). New diagnostic on the `[duel-cost]` line: `lands=<turn>:<codes>` (b basic, s shock,
o other, f = a fetch cracked that turn) and `shk=<kept>/<refunded>`. Not yet measured (exp7 was not launched: the shock
model it would have run on is superseded).

**Budget knob (USER Q3).** Both sides' in-duel budgets exist (`a_turn_budget_ms`, `b_turn_budget_ms`; B's mulligan key
keeps `budget_ms`, so the hands stay paired). `build/scratch/duel/s12/make_exp7.py` builds the arms B20 / B50 / B100
(/ B200) / FT1 / FBS on P pairs per deck from exp6b's set 1.

## 12. The shock / fetch TIMING model, the Vexing Devil rule, exp7 (thirteenth agent, 2026-12-05)

**USER rulings implemented (verbatim):** "The only issue is that you cannot make clairvoyant decisions like that. Better
would be to play the land or crack the fetch at the earliest legal time prior to when we need it."; "Because, for
example, you might draw cards that decide how you want it to enter or your opponent might do something. Except for with
the fetch, we cannot react on this decision at instant speed."; "One of the tricky parts is that sometimes you want to
play it before because your opponent has a counterspell with a mana cost to avoid it. That would be one of the exceptions
where you may have it enter untapped even without having a use for the mana.."

**Deleted:** the end-step refund model (section 11; `Permanent::shock_refund_pending`, `MarkShockRefundPending`,
`PerformEndStepShockRefunds`, its key folds, the payer's pain band, the `g_duel_*` counters, the `shk=` field).

**The timing model (duel sides only, `duelhook::t_land_life`; goldfish untouched).** Not a searched choice; everything it
reads is known when the line is chosen.
* `DuelLandTimingFold` (TurnSolver.cpp; gated by the provider hook `DecisionProvider::LandTimingRuleLive`, default = on a
  duel side) RESTRICTS the enumerated plan list; the land drop (which land, or none) and every cast stay searched, and
  the pass is always a twin. A plan is dropped when a twin that spends less makes the same actions (compared as Mill's
  timing rule compares them: the signature, casts of cards drawn inside the plan removed, so a fetch shuffle or a
  mid-plan draw is never the evidence):
  - a hand shock entering UNTAPPED (2 life) when its TAPPED entry makes the same actions ("needed now" -> untapped and
    paid; otherwise tapped). Life >= 3 is needed to pay at all (the engine's existing `LandShockPayPinned` gate);
  - a hand shock entering TAPPED in a root main 1 of a deck with a second main, when the no-land plan makes the same
    actions: held for the LAST main ("as late as legal"; `DuelShockHeldToMain2` lets main 2 offer a shock held since
    main 1, where the same rules decide its entry);
  - a fetch cracked ON PLAY when the HELD fetch makes the same actions, and a crack of a fetch already on the battlefield
    when the same plan without it exists.
* The fetch HOLD is now offered at every life total in a duel (`FetchResolvesOnPlay` false, `FetchCrackOnPlayOffered`
  true): this closes the ConsiderFetchHold gap (the hold used to exist only at life <= 3). The crack-on-play targets use
  the same list and `t_fetch_mode` arm as before (searched / top1 / basic).
* **End-of-opponent's-turn crack** (DuelRunner.cpp `EndOfTurnFetchCracks`, real game only): before each of a side's
  turns (= the end of the other side's turn in its state) every held instant-speed fetch is cracked into a TAPPED land
  (it untaps in the coming untap step, so a shock's 2 life are never paid). WHICH land is searched (`SearchFetchCrack`):
  each target of the arm's list and HOLDING ON (last) is applied to a copy, the copy's library shuffled with one seed
  shared by all candidates (the real next draw is never read), the side's next turn played by a copy of its engine at
  its settings; scored loss < alive < win, then DefenderLeaf, then the nonland mana value put onto the battlefield;
  ties keep the provider's order. Diagnostic `[duel-cost] ... xc=<cracks>/<held on>/<search cpu ms>`, and
  `lands=<turn>:x<code>` for each such crack.
* **Known model limits (OWED, stated):** (1) the tax-counterspell exception is NOT modelled, because no opponent's tax counter is:
  Merfolk's Vodalian Hexcatcher ("Sacrifice a Merfolk: Counter target noncreature spell unless its controller pays {1}"
  -- every EE spell is noncreature) and Spirits' Mausoleum Wanderer (instants / sorceries, unless {X}) carry one in their
  oracle text, but both abilities are PARTIAL in cards.json (goldfish deferrals: a passive opponent casts nothing) and the
  duel channel has no counterspell model. OWED, in order: model Hexcatcher's counter in the duel, then the exception
  (enter untapped to keep {1} up against an untapped Merfolk with a Hexcatcher on the board). (2) The lookahead (EE's own search of later turns) does not crack a
  held fetch at the opponent's end step; it cracks it in the turn a line needs it (`AppendHeldFetchCrackFirstPlans`,
  which pays a fetched shock), so it slightly under-values holding. (3) A fetch cracked on play because its land is
  needed for a NON-mana reason (a land aura's Forest target) still pays a fetched shock's 2 life. (4) Instant-speed
  mana kept up for EE's own Force of Vigor hard cast is the same shape as the tax-counterspell exception and is not
  modelled either.

**Vexing Devil (USER, verbatim: "The general rule is if you have a blocker that can kill it or removal you can spare or
will go off soon. In those cases the Devil should resolve." and "Well, to be fair, a 5-toughness creature that we can
spare to block is decent against devil. If anything it just buys a little time for us to go off, so it isn't
useless.").** `DuelDefenderLetsDevilThrough` (SpellEffects.h) replaces the agent's old rule (round >= 4 / life <= 8 /
3-power or 5-toughness or Wave). The defender lets the Devil RESOLVE iff (a) KILL BLOCKER: a creature with power >= the
Devil's toughness; (a2) SPARE WALL: a creature with toughness > the Devil's power, and more creatures than the Devil's
controller has OTHER creatures with power >= 3; (b) SPARE REMOVAL: Parallax Wave fade counters + Oblivion-Ring-type
cards in hand castable with next turn's mana outnumber those other 3-power creatures; (c) GOES OFF SOON: Enchanted
Evening's and Opalescence's statics are each on the battlefield or in hand and the ones in hand fit next turn's mana
(lands + land-aura mana + 1 if a land is in hand); (L) taking 4 would be lethal (forced; not in the USER's list).
Otherwise it TAKES the 4. The hand-based parts (b's hand removal, c) count only at the real resolution (the defender's
own decision); the Devil's controller's lookahead and forecasts see the public part. **These definitions of "spare" and
"soon" are the agent's defaults, reported for the USER's review.**

**Duel budget (USER Q3: "Duels should probably have a higher budget than Goldfishing. I'll leave testing this out to
you."; bud1 + bud2, parent session, old searched-pay model, pooled log `build/scratch/duel/bud2/pooled.err`).** On 100
pairs per deck (1,500 duels per arm): b20 wins 611 (40.7%), b100 wins 630 (42.0%); of the duels that changed winner, 61
went to EE and 42 away (sign test p ~ 0.07). On the first 30 pairs: b20 169, b50 172, b100 176, b200 175 -- b200 adds
nothing over b100. In-duel CPU (turns + forecasts, mulligans excluded) is +69% at b100 (14.5 h -> 24.5 h per 1,500
duels); the shared mulligans dominate total cost, so b100 adds only a few % to a duel's total. **Verdict (parent): b100
on both sides for exp7** (keep-table asymmetry as always: every opponent ships a keep table, EE has none).

**Gates (binary `build/frozen/duel/1d0cbc749c9f/mtg` = HEAD:src of wip/duel-s1 4a91dc8d3, i.e. this model + the
cherry-picked 53655a951 FoV-target / shroud fix from wip/duel-fov):** units 4472/4472 (worktree data, shadow root);
goldfish / control identity 12/12 jobs identical to the duel-perf tip (`build/scratch/duel/s13/ident`, pre-cherry-pick
binary; the cherry-pick is duel-only and was identity-checked on its branch); smoke 60/60 rc 0
(`build/scratch/duel/s13/smoke`, b20, 15 decks x TS / TT1 / TBS on pair 1 + TS on pair 2): EE wins TS 13/30, TT1 6/15,
TBS 6/15, each EQUAL to exp6b arm A on the same pairs (TS: 1 flip each way; TT1, TBS: none). 4 end-of-opponent's-turn
cracks and 2 held-on searches in 60 duels (9.6 s search CPU in all); 51/60 EE first turns play a shock (the fetched or
hand Temple Garden that pays for the turn-1 Sprawl / Wild Growth: needed now).

**exp7 LAUNCHED 17:50 UTC** (ONE pooled batch, `build/scratch/duel/exp7_loop.sh`, loop PID 1325450, BOX.lock per
iteration, MTG_RSS_CAP_GB=34, --resume, up to 12 iterations; markers `build/scratch/duel/exp7/DONE` / `STOPPED`,
`exp7/loop.log`): manifest `s13/make_exp7.py exp6/manifest.json exp7/manifest.json 100 50` = arms TS (fetch searched) /
TT1 (top1) / TBS (basic) at b100 both sides, 15 decks (mill dropped) x (100 exp6 set-1 pairs + 50 'n' pairs) = 6,750
duels. TS on set 1 pairs with bud1 + bud2's b100 arm (old searched-pay model, same hands): the timing model's paired
measure. Expected ~6-8 h.


**exp7 DONE (2026-12-06 00:01 UTC, one iteration, 6,750 / 6,750 duels; `build/scratch/duel/exp7/batch.err`;
`python3 build/scratch/duel/s13/summary7.py exp7/batch.err bud1/batch.err bud2/batch.err`).** EE win share (win by round
12), b100 both sides, 150 pairs per deck (100 set-1 + 50 'n'); the last column pairs TS with the OLD model (bud1 + bud2
arm b100: searched shock pay, the old Devil rule, before the FoV/shroud fix) on the same hands (set 1):

| deck | TS % (n) | TT1 % | TBS % | TT1-TS pp (se; to/away) | TBS-TS pp | TS - old b100 pp (set 1) |
|---|---|---|---|---|---|---|
| antilife | 24.0 (150) | 24.0 | 24.0 | +0.0 (0.0; 0/0; n=150) | +0.0 (0.0; 0/0; n=150) | +8.0 (2.7; 8/0; n=100) |
| breaching | 0.0 (150) | 0.0 | 0.0 | +0.0 (0.0; 0/0; n=150) | +0.0 (0.0; 0/0; n=150) | +0.0 (0.0; 0/0; n=100) |
| burn | 19.3 (150) | 19.3 | 18.7 | +0.0 (0.9; 1/1; n=150) | -0.7 (0.7; 0/1; n=150) | +3.0 (2.6; 5/2; n=100) |
| creature_giving | 67.3 (150) | 68.0 | 68.7 | +0.7 (1.8; 4/3; n=150) | +1.3 (1.3; 3/1; n=150) | +0.0 (5.1; 13/13; n=100) |
| critter | 38.7 (150) | 38.0 | 38.0 | -0.7 (0.7; 0/1; n=150) | -0.7 (0.7; 0/1; n=150) | -7.0 (3.6; 3/10; n=100) |
| cyclone | 79.3 (150) | 78.0 | 78.0 | -1.3 (1.6; 2/4; n=150) | -1.3 (1.3; 1/3; n=150) | +1.0 (3.9; 8/7; n=100) |
| dragons | 69.3 (150) | 68.0 | 68.7 | -1.3 (0.9; 0/2; n=150) | -0.7 (0.7; 0/1; n=150) | +3.0 (4.4; 11/8; n=100) |
| elementals | 42.0 (150) | 40.0 | 41.3 | -2.0 (1.5; 1/4; n=150) | -0.7 (1.2; 1/2; n=150) | +5.0 (3.9; 10/5; n=100) |
| giants | 70.0 (150) | 69.3 | 70.0 | -0.7 (1.2; 1/2; n=150) | +0.0 (0.9; 1/1; n=150) | +3.0 (4.8; 13/10; n=100) |
| merfolk | 55.3 (150) | 56.7 | 55.3 | +1.3 (0.9; 2/0; n=150) | +0.0 (0.0; 0/0; n=150) | -3.0 (3.6; 5/8; n=100) |
| modernrwburn | 2.7 (150) | 2.7 | 2.7 | +0.0 (0.0; 0/0; n=150) | +0.0 (0.0; 0/0; n=150) | +0.0 (1.4; 1/1; n=100) |
| onedropburn | 4.7 (150) | 4.7 | 4.7 | +0.0 (0.0; 0/0; n=150) | +0.0 (0.0; 0/0; n=150) | -1.0 (1.0; 0/1; n=100) |
| pd | 62.0 (150) | 62.7 | 62.0 | +0.7 (1.5; 3/2; n=150) | +0.0 (1.3; 2/2; n=150) | -2.0 (4.0; 7/9; n=100) |
| spirits | 55.3 (150) | 57.3 | 57.3 | +2.0 (1.1; 3/0; n=150) | +2.0 (1.1; 3/0; n=150) | +2.0 (4.3; 10/8; n=100) |
| stompy | 36.0 (150) | 35.3 | 36.0 | -0.7 (1.2; 1/2; n=150) | +0.0 (0.9; 1/1; n=150) | -2.0 (2.8; 3/5; n=100) |

* **Fetch arms: no difference.** TT1 - TS -0.1 pp (se 0.3; 18 pairs to TT1 / 21 away, n = 2,250); TBS - TS -0.0 pp
  (12 / 13). Equal-weight means over 15 decks: TS 41.7%, TT1 41.6%, TBS 41.7%. The fetch target rarely decides a duel
  here; searched costs the most crack-search CPU (7.4 s / duel vs 4.4 top1, 5.0 basic; EE in-turn CPU ~24 s / duel).
* **Timing model + Devil rule vs the old model: +0.7 pp (se 0.9; 97 pairs to the new model / 87 away, n = 1,500)** -- not
  significant. The early +3.3 pp (first 4 decks) did not hold. By deck: antilife +8.0 (8/0), elementals +5.0 (10/5); critter
  -7.0 (3/10) is the one clear negative and has NOT been root-caused (candidates: the Devil-free deck, so the timing model
  or the FoV/shroud fix -- the binary carries both). The comparison mixes three changes (timing model, Devil rule,
  53655a951), so it is not a clean attribution of any one.
* End-of-opponent's-turn cracks: TS 545 in 2,250 duels (433 basic, 112 shock), held on 490 times; top1 / basic crack
  only into basics (486 / 501).
* **Against the anchor** (USER: EE >50%, ~60% vs the creature decks): TS 41.7% over 15 decks and 54.5% over 11 creature
  decks (mill dropped); counting mill at exp6b's 100%, 45.3% over 16 and 58.3% over 12 -- **with the keep-table
  asymmetry: every opponent ships a keep table, EE has none (USER 2e).** exp6b A at b20 (same 16-deck set, 100 pairs) was
  44.0% / 56.1%; exp7 uses 150 pairs and b100, so those are not paired.

## 7. Next

In order (recommendation; the USER-owned items stay the USER's):
1. Land the worktree fixes after their gates (units, goldfish identity, duel identity, 24-thread RSS probe): the
   Wave-exile / bounce channel fix (it cost `R__stompy__e001` outright) and the side-thread pool (RSS).
2. Searched shock / fetch in the duel (USER ruling 2d; plan 6 item 9): own land damage decides 21 of 40 sampled losses.
3. An opponent that DEVELOPS in the lookahead (spec 2.4, the sidecar clock on a seeded guess of its hand): R moves the
   deck only +1.5 pp because much of what kills EE is not on the board when EE decides (Natural Order, landfall,
   lifegain growth, burn spells).
4. The instant-speed response window for Wave / Force of Vigor (plan 6 item 7).
5. Then re-run the pooled duel set; refit the cheap score (section 4) only after the duel model moves toward the anchor.
