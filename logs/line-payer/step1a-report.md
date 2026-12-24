# Line-payer step 1a report: the generic per-cast enumeration (2026-12-24)

Branch `wip/line-payer-20261224`, worktree `.claude/worktrees/line-payer`. Plan: `docs/design/line-payer-plan-2026-12-24.md`.
Step-0 report: `logs/line-payer/step0-probe-report.md`. Probe flag: `MTG_LINEPAY_PROBE`, default off, count-only. Live
play is unchanged.

## Verdict

**The generic per-cast enumeration replaces the per-pattern generators.** On the same pooled corpus:
- **Hook-B misses: 0 of 15,965.** The per-pattern generators missed 44, all on bruna.
- **Hook A:** within 0.7% of the per-pattern generators' realisations in search. It realises one more drop in real play
  (3 against 2).
- **Byte-identical.**
- **CPU:** the same overhead, +24.1% against +25.6%, each measured against its own flag-off arm.

The per-pattern generators are deleted:
- step 0's hold-out stage;
- step 1a's float moves 1-6;
- the flags `MTG_LINEPAY_PROBE_FLOAT` and `MTG_LINEPAY_PROBE_GENERIC`.

A new miss is now a payer-model gap, fixed in one place, never a new generator. The known gaps are:
- pre-tapping restricted mana;
- sacrifice-action sources;
- setting aside restricted floating units.

**The cost risk for step 1b is real, but it is not where it was expected.** Proving a line unpayable is now the cheaper
half: 37.2 s, against the per-pattern generators' 49.0 s. The dearer half is realising a line, 47.1 s against 24.1 s,
because each node enumerates all its options before trying the first. A lazy enumeration, which yields options in
best-first order to the DFS, removes most of that. It is the first CPU item for step 1b. See "CPU" below.

## The enumeration (`EnumerateGeneric`, src/ai/LinePayProbe.cpp)

A payment is three things: which of our sources tap, with which output, and which produced units stay floating. The
enumeration is ONE best-first search over payment states, cheapest first. A state is:
- the board after the pre-taps made so far;
- the sources held out, by symmetry class;
- the floating units set aside.

The payer (`TapForCostDirect`) pays each state's bill, and that payment is one outcome. A state has three kinds of child:

- **Pre-tap one more source whose output face matters.** That means one of:
  - a multi-unit face: Sol Ring, a filter's {U}{R}, Gilded Lotus, an enchanted land, Alchemist's X;
  - a fed face: a filter land or a Signet, fed from the float (one variant per floating colour, with the other colours
    set aside for the activation) or by a plain pre-tap of one other source;
  - a source that leaves before the next cast.

  The pre-tap is `ApplyEnginePreTap`, the payer's own per-source mechanic, and `EnginePreTapOfferFor` gives its
  legality. Pre-taps come only before any hold-out or set-aside, so the order is canonical.
- **Hold out one more source the payer tapped,** by symmetry class.
- **Set aside one more floating unit** of a colour the payer spent.

A one-unit source's face never matters once its unit is spent. For such a source the only choice is whether it taps,
and the hold-out move covers that. Every minimal spend, and every subset of the sources the payer taps, is reachable by
these moves. The search is therefore complete up to two limits: the payer's own completeness on a restricted board,
and the caps (256 payer calls, 96 pre-tapped boards and 48 options per cast, all counted as `enum_trunc`).

Pruning:
- **Monotone:** a failed payment gets no hold-out or set-aside children.
- **Dominance:** an outcome is dropped when its floating remainder still holds the whole gross output of one pre-tap
  of a source that stays. The same spend without that pre-tap is reachable, and it leaves the source untapped.
- **Dedupe:** boards and outcomes are deduplicated by a symmetry-folded mana key (`CKey`), so identical lands fold.

Oracle code: the enumeration uses no `manaoracle::*` function. Every move goes through the payer's mechanics: the
payer, `ApplyEnginePreTap`, and the set-aside arithmetic of `MakeLineKeepOption`. I read the oracle's
`BuildSources` / `MinimalPayments` only to list the mechanics the enumeration must cover. One judgement call: a feed
colour is chosen by setting the other floating colours aside, not with `PreTap::feed_color`. That field is documented
as oracle-only, and the set-aside route also controls a filter's hybrid feed, which `feed_color` does not.

### How it got there

Iterations on the corpus (hook-B misses / hook-A search realised / CPU overhead against the same binary's flag-off arm):

| arm | B misses | A realised (search) | CPU |
|---|---:|---:|---:|
| step 0 (hold-outs only) | 3,115 | 42,753 | +22.7% |
| per-pattern, moves 1-4 (`4cc2201f1`) | 105 | 67,180 | +24.4% |
| per-pattern, moves 1-6 (`d2d03db73`) | **44** (all bruna) | **69,184** | +25.6% |
| generic v1: activation profiles, then a closure (bug: a fed face's output measured net of its feed, so the dominance prune dropped valid outcomes) | 847 | 67,408 | +25.0% |
| generic v1 fixed, one queue across profiles | 60 (all Niv) | 68,540 | +25.7% |
| generic v1 + 6 feed-colour variants per fed face, cap 512 | 304 (all Niv, all truncated) | 68,223 | **+47.4%** |
| **generic v2: one state search, feed colours only from the float, board dedupe** | **0** | **68,727** | **+24.1%** |

Lesson from the third generic row: a static product of choices (face x feed colour x feeder) blows up on a board with
seven converters. Expanding choices from the state actually reached (only the colours floating now) and deduplicating
boards keeps the search small.

## Measurements (generic v2, binary `mtg.gen4` = the committed enumeration)

Corpus: 13 decks x 40 games, seed 7310001, one pooled `mtg --batch`, 28 threads, `MTG_PGO=0`. Scratch:
`/workspaces/MagicDeckTester/build/scratch/line-payer/c1f.*`. The per-pattern arm is `c1c.pat.*`.

### Byte-identity: PASS

The off and on arms of every binary (`c1b`, `c1c`, `c1d`, `c1e`, `c1f`, and the cleaned binary `c1g`) give the same
played / avg / digest / units as `mtg.base` (pre-probe) on all 13 jobs.

### Hook B (line-keep firings replayed with line-keep suppressed)

| | per-pattern (moves 1-6) | generic v2 |
|---|---:|---:|
| greedy strands (search) | 15,965 | 15,965 |
| realised | 15,921 | **15,965 (100%)** |
| misses | 44 | **0** |
| payer calls | 343,332 | 985,670 |
| time | 5.6 s | 7.6 s |
| real play: strands realised | 6 / 6 | 6 / 6 |

The per-pattern generators' 44 misses were bruna:
- Troyan x24: Skycloud Expanse fed by Sol Ring, keeping the {C} floating;
- hold-outs combined with the choice of which surplus unit floats: Mythic Proportions, Almost Perfect, Indrik Umbra,
  Eldrazi Conscription.

The generic search covers both without a dedicated move.

### Hook A (applier mana drops)

| context | drops | single | root-infeasible | realised | exhausted | capped | payer calls | time |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| real, per-pattern | 103 | 23 | 33 | 2 | 45 | 0 | 2,541 | 15 ms |
| real, generic | 103 | 23 | 33 | **3** | 44 | 0 | 2,249 | 14 ms |
| search, per-pattern | 745,612 | 257,877 | 253,441 | 69,184 | 165,038 | 72 | 11.49M | 73.1 s |
| search, generic | 745,612 | 257,877 | 253,441 | 68,727 | 165,406 | 161 | 12.95M | 84.2 s |

- **Real play.** The backtracker would change 3 of 103 real drops. The real executed apply still follows the search's
  own apply, as step 0 found, so the value is at search time.
- **Search.** The generic arm realises 457 fewer drops (-0.7%) and caps 89 more. These are truncation effects:
  `capped` (the 3,000-call node cap per backtrack) and `enum_trunc` (1,454 failed backtracks with a truncated
  enumeration, against 3,431 for the per-pattern arm). They are not modelling gaps. In step 1b, a cap may only re-price
  work under a finite budget, never refuse at unlimited budget (USER rule), so the caps become budget prices there.

### CPU

| arm | user s (off) | user s (on) | overhead | hook-A failures | hook-A realisations | hook B |
|---|---:|---:|---:|---:|---:|---:|
| per-pattern (`c1c`) | 555.1 | 697.4 | +25.6% | 49.0 s | 24.1 s | 5.6 s |
| generic v2 (`c1f`) | 635.8 | 789.3 | +24.1% | **37.2 s** | 47.1 s | 7.6 s |

The box's speed varied between runs, so the flag-off arm moved from 544 s to 636 s across the day. Compare each arm
against its own off arm.

The cleaned binary (`c1g`, `mtg.gen5`, generators deleted) reproduces `c1f` exactly: the same counts, payer calls and
realisations, with 589.9 s off and 746.9 s on, i.e. +26.6%. Run-to-run noise on the overhead is therefore about +/-1.5
points, so the generic and per-pattern arms cost the same.

**Proving lines unpayable, the main step-1b risk.** There are 745,612 drops in search:
- 34.6% need no work: there is no earlier cast;
- 34.0% are refused by the summed bound in one payer call;
- 22.2% are exhausted: generic 37.2 s, per-pattern 49.0 s;
- 9.2% are realised.

The generic search is cheaper at proofs because of dominance and board dedupe. Two further cuts, both sound:
1. **A lazy enumeration.** Yield options to the DFS as the best-first search finds them, instead of building all of
   them first. This cuts realisation cost (47.1 s, 6.75M payer calls), because most realisations take an early option.
2. **An arrival-aware flow bound.** A source that enters mid-line cannot pay an earlier cast. This moves the
   rock-pays-for-itself lines (`Sol Ring{1} > Pilgrim{G}`) from exhausted (2-16 calls) to one-call proofs. It needs a
   real flow over (source arrival x colour), not a summed bill. Step 0 showed the summed prefix bound proves almost
   nothing.

## Oracle cross-check (6 decks x 20 games, `MTG_MANA_ORACLE=2`, probe on; `c1f.oracle.*`)

137 probe events on oracle applies, 119 paired with an oracle flag (`oracle_xcheck.py c1f.oracle.err c1f.oracle.jsonl`).
**No contradictions.**

| probe \ oracle (pure classes) | APPLY-DROP | APPLY-DROP-ORDER | PHANTOM | DROP-COVERED |
|---|---:|---:|---:|---:|
| realised | **2** | 0 | **0** | 0 |
| exhausted | **0** | 9 | 28 | 7 |
| root-infeasible | 0 | 0 | 12 | 2 |
| single | 2 | 0 | 3 | 0 |

- **Realised against a pure PHANTOM: 0.** The probe never realises a line that the oracle says no order or payment
  pays.
- **Realised against a pure APPLY-DROP: 2 of 2.** These are five_colour gi6 (Mana Cannons > Maelstrom Archangel) and
  stompy gi1 (Llanowar Elves > Natural Order > World War Hulk, via the bound's restore and a pre-tap of the Natural
  Order victim).
- **Exhausted against a pure APPLY-DROP: 0.** Every exhausted line is PHANTOM-type, covered by another menu entry, or
  payable only in another order (APPLY-DROP-ORDER: 9 pure, 12 mixed with PHANTOM). Under the USER ruling the order is
  not searched.
- **The 2 singles against APPLY-DROP** are the step-0 cases, unchanged:
  - five_colour gi17: the payer refuses a payable single cast (Deathrite), which is plan item 2;
  - bruna gi1: an auraswap activation that is not in the line.
- **Mixed classes** come from sibling plans that pair with the same decision:
  - elves gi16 (APPLY-DROP/DROP-COVERED/PHANTOM): realised, as in step 0, where it paired as a pure APPLY-DROP;
  - elves gi6 (APPLY-DROP/APPLY-DROP-ORDER): realised;
  - shades gi13 (APPLY-DROP-ORDER/PHANTOM): realised; see the next section;
  - elves gi1 (CONTINUATION-DIFFERS): realised. The oracle could not compare these.

## Extra-search sites (USER asked for every one, with its firing rate and cost)

The USER: *"we want to keep this to a minimum."* In step 1b, sites 1 and 3 become live and site 2 replaces line-keep.

| # | site | when it fires | firing rate (corpus) | cost (corpus, 520 games) |
|---|---|---|---|---|
| 1 | **Hook A: the line backtracker at an applier mana drop** | a cast of a known line fails for mana, and an earlier cast exists | search: 82 drops per 1k applies (745,612 / 9.08M); 34.6% single (free), 34.0% bound-refused (1 call). Real: 103 drops / 4,711 applies | 84.2 s, about 13% of corpus CPU (37.2 s proving failures, 47.1 s realising); worst backtrack 37 ms |
| 2 | **Hook B: the backtracker where line-keep fires today** | the payer's own choice strands a later cast of the line | 15,965 strands in 30,351 line-keep fires (search); 6 in real play | 7.6 s, about 1.2% |
| 3 | **Inside 1 and 2: the per-cast generic enumeration** | at a cast node whose first payment does not complete the line | 11.5M payer calls inside hook A | included in 1 and 2 |

Not extra search: in the common case (native's first choice pays the whole line) nothing runs.

## Mixed shades case

shades gi13, T5 m1. The oracle's plan is `Swamp + Exsanguinate(x7) + Phyrexian Arena + Gauntlet of Power(x3)`,
flagged APPLY-DROP-ORDER/PHANTOM. The oracle says only the order Gauntlet > Exsanguinate > Arena pays it, because
Gauntlet's extra {B} per Swamp funds X=7. The probe realised `Exsanguinate{X}{4}{B}{B} > Gauntlet of Power{5} >
Phyrexian Arena{1}{B}{B}`, which has X=4 in the engine's own order:
- three Swamps, doubled by Crypt Ghast, pay Exsanguinate;
- Myriad Landscape and two Swamps pay Gauntlet;
- one Swamp pays Arena, which is now worth {B}{B}{B} with Ghast and Gauntlet.

**The probe's line is a sibling plan with a smaller X, not the x7 plan the oracle judged.** The pairing script matches
plans by decision and card names, and X is not part of the match. That is why the classes look mixed. It is not a
contradiction: the x7 plan needs Gauntlet first (order-needed), and the x4 plan is payable in the given order, which is
exactly what the probe found. To make this case unambiguous, `oracle_xcheck.py` should pair on X as well (small, owed).

## Step 1b inventory

Full table, with line numbers, flags and verdicts: `logs/line-payer/step1b-inventory.md`. In summary:

- **Subsumed by the backtracker:**
  - line-keep (`LineReducerKeepHold`, plus `MakeLineKeepOption`, `LineKeepCrit*`, `Lkr*`, `LineKeepBound` and the
    reducer-credit / mv / nc-left globals). This is the payer's only oracle use, so deleting it restores independence;
  - the LineSeqRest walk;
  - owed-float keep;
  - leftover swap;
  - the any-colour filter feed route;
  - pay rollback (default OFF);
  - exact line float;
  - the line parts of the on-demand crack sub-rungs.

  The following go only once activations are in the line: the scaled-land route and `ACT_LINE_HOLD`.
- **Partly subsumed** (they also serve the viewer / NC / 1v1, a later phase, or hand demand past a breakpoint):
  - the ramp feed route (its human branch);
  - haste keep;
  - the line-float tap-first rung (its dig hand demand);
  - visible-lump;
  - the main-2 payload reserve.
- **Stays:**
  - provider hold-up;
  - the Worldfire named-card rules;
  - visible closer;
  - restricted attack hold;
  - refiners and storage trim;
  - excess release (a dominance that helps casts outside the line);
  - sink hold;
  - the pain-aware hand hold.
- **First-choice orderings** (line-spare, line-float tap-first, scarce hold, face / hybrid order) are subsumed in
  principle, but they shape native's first choice. Delete them only if the backtrack count and CPU stay low. Otherwise
  keep them as the backtracker's first-choice ordering, which the payment exemption permits.

**What step 1b, the play change inside the applier, needs:**
1. **The backtracker wherever the line is bound.** That is the applier, the three payability walks
   (`SubsetPayableAsExecutedImpl`, `SeqWalkFixedOrder`, `OrderPrepaysWholeTurnImpl`) and the continuation sections.
   Otherwise the walks (which feed the enumerator) and the apply disagree, which is the 32% class again.
2. **Real boards, not the probe's delta model.** Live, the backtracker re-applies the line on scratch copies: each
   cast's payment, then the resolution and the actions between casts. The probe's `Transfer` carries payment deltas
   over the native world. That is sound for counting, but live play must replay the effects, which also credits
   rituals and rock ETBs exactly.
3. **A lazy enumeration and the arrival-aware bound** (CPU, above). In step 1b, caps become budget prices, inert at
   unlimited budget.
4. **The 3,035 `last` firings** (line-keep protecting an activation or a later phase, not a recorded cast) need a look
   before line-keep is deleted. So do activations in the line (auraswap, equip, the scaled-land route).
5. **The deletion order** in the inventory: one rung at a time, each measured by hook-B misses, census APPLY-DROPs, a GT
   A/B on the decks that move, and the backtrack count and CPU. Validate as a play change: held-out A/B, then accept
   smoke and regression GT.
6. **Out of scope for a backtracker** (from step 0, unchanged):
   - the payer's single-cast refusals (five_colour's Deathrite) go to the payer as the payability authority (plan item
     2);
   - order-needed lines (APPLY-DROP-ORDER) are to be taken up with the USER, not searched.

## Reproduce

```
cd /workspaces/MagicDeckTester/.claude/worktrees/line-payer
S=/workspaces/MagicDeckTester/build/scratch/line-payer
ORACLE=1 bash $S/run_1d.sh $S/corpus.json c1f 28 $S/mtg.gen4      # off / gen arms, then the oracle cross-check
python3 logs/line-payer/summarize.py $S/c1f.gen.err ctx
python3 logs/line-payer/classify_b.py $S/c1f.gen.jsonl
python3 logs/line-payer/oracle_xcheck.py $S/c1f.oracle.err $S/c1f.oracle.jsonl
```
