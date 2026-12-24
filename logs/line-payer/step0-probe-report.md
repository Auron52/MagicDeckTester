# Line-payer step 0: count-only probe report (2026-12-24)

Branch `wip/line-payer-20261224`, probe commits `c21071254` (first version) and `ed33a8a90` (this run). Plan:
`docs/design/line-payer-plan-2026-12-24.md`, "Step 0". Flag `MTG_LINEPAY_PROBE` (default off). The probe changes
no game.

## What was measured

- **Corpus.** One pooled `mtg --batch`: 13 decks x 40 games, seed 7310001, shipped profiles, `MTG_PGO=0`, 28 threads.
  The decks are the census decks with APPLY-DROP, APPLY-DROP-ORDER or line-keep traffic: stompy_surprise,
  five_colour, bruna, elves, shades, walls, accomplished_alchemist, nivmizzetcombo, selesnya_lifegain,
  unpredictable_cyclone, maze_s_end, jumbo_cactuar, sea_creatures. Manifest: `logs/line-payer/make_manifest.py`.
  Scratch: `build/scratch/line-payer/corpus.*`.
- **Oracle cross-check.** One batch over 6 decks x 20 games (stompy, bruna, five_colour, elves, shades, walls),
  `MTG_MANA_ORACLE=2` with the probe on. The oracle's own engine apply of each menu plan is tagged as context
  `oracle`, so the probe's verdict and the oracle's class refer to the same apply. Scratch:
  `build/scratch/line-payer/oracle.*`, `xcheck.txt`.
- **Contexts.** Each event is tagged with where the apply ran:
  - `real`: the executor's apply on the game's own board (`AIEngine::TakeTurn`, a real decision);
  - `search`: everything else, meaning the solver's applies on copies and the rollouts. No `trial` events
    appeared, so rollout games do not go through `TakeTurn` and are counted under search;
  - `oracle`: the oracle's engine apply, in the cross-check run only.

### Changes since the handoff

- **Remote Farm.** The field the payment changes is the first `Depletion` entry in `Permanent::counters`. It is one
  of the payer's own payment fields (`SnapPayFields` in ManaPayment.cpp), and so is `charge_counters`. `Transfer` now
  carries both as deltas, and `Key` includes them. The 276 Remote Farm UNMODELED cases from the handoff are gone:
  `unmodeled` is 7 in the whole corpus.
- New diagnostics:
  - a prefix bound: the summed bound checked at every later cast, not only the last;
  - an enumeration-truncation flag;
  - a hook B `same_end` check: the backtracker's final board equals line-keep's final board on the mana key.

## Byte-identity: PASS

All three arms give identical `played`, `avg`, `digest` and `units` for every one of the 13 jobs (520 games). The
arms are the pre-probe base binary, the probe binary with the flag off, and the probe binary with the flag on
(`corpus.{base,off,on}.dig`). The 4-deck quick set (`identq`) also passes on the new binary.

## CPU

| arm | user s | wall s | max RSS |
|---|---:|---:|---:|
| base (pre-probe) | 648.5 | 35.9 | 2.70 GB |
| probe, flag off | 649.8 | 34.5 | 2.75 GB |
| probe, flag on | 797.4 | 42.4 | 2.69 GB |

- **Flag off:** +0.2%, which is noise.
- **Flag on: +148 s, or +22.7%.** The breakdown:
  - hook A's backtracking: 54.2 s;
  - hook B: 6.7 s;
  - recording: the remaining ~87 s. The probe copies the full GameState before and after every one of the 10.9M
    cast payments, about 8 µs per cast.

  A step-1 backtracker needs the earlier casts' boards. It should snapshot only the mana-relevant state, not copy
  GameState.

## Hook A: applier mana drops

### Real play vs search

| context | applies | drops | per 1k applies | no earlier cast (single) | fails summed bound (root-infeasible) | searched, not realised (exhausted) | realised | payer calls | ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| real | 4,711 | 103 | 21.9 | 23 | 35 | 45 | **0** | 978 | 12 |
| search | 9,081,960 | 745,612 | 82.1 | 257,877 (34.6%) | 262,711 (35.2%) | 182,271 (24.4%) | **42,753 (5.7%)** | 2,986,834 | 54,228 |

- No backtrack hit the cap: `capped` is 0 and `error` is 0. `unmodeled` is 0.
- `after_drop` counts drops that follow an earlier drop in the same apply: 17 real, about 230k search, mostly
  Cyclone. `float_line` counts lines whose earlier casts were funded by the whole-turn prepay: 4 real, about 36k
  search, mostly Cyclone and Niv. The prepay concern from the handoff is minor: about 5% of drops.

**In real play the backtracker never changes the executed apply.** All 103 real drops are lines that no payment
re-choice in the given order can pay. A real apply executes the plan the search chose, and the search's own apply of
that plan already dropped the same cast. So it scored the plan as dropped, and the real-play drop costs nothing
beyond that score. The backtracker's value is entirely at search time. The 42,753 realised search drops are lines
the search scored as stranded that a re-chosen payment completes. Each one can change which line the search picks.

### Real drops per deck

| deck | real applies | drops | single | root-inf | exhausted |
|---|---:|---:|---:|---:|---:|
| unpredictable_cyclone | 480 | 40 | 16 | 23 | 1 |
| stompy_surprise | 296 | 12 | 0 | 6 | 6 |
| bruna | 352 | 10 | 2 | 1 | 7 |
| nivmizzetcombo | 342 | 10 | 0 | 0 | 10 |
| five_colour | 349 | 7 | 2 | 1 | 4 |
| elves | 278 | 6 | 0 | 0 | 6 |
| maze_s_end | 405 | 6 | 3 | 2 | 1 |
| sea_creatures | 434 | 5 | 0 | 0 | 5 |
| selesnya_lifegain | 332 | 3 | 0 | 0 | 3 |
| shades | 376 | 2 | 0 | 0 | 2 |
| accomplished_alchemist | 441 | 1 | 0 | 1 | 0 |
| jumbo_cactuar | 294 | 1 | 0 | 1 | 0 |
| walls | 332 | 0 | 0 | 0 | 0 |

Typical real drops:
- `Sol Ring{1} > Avacyn's Pilgrim{G}` on turn 1 off one land (bruna gi 13/16/21, stompy, niv, sea_creatures).
  Sol Ring cannot pay for itself, and nothing else makes G.
- `Seething Song` / `Brainsurge` with too little mana (Cyclone).
- Two five-colour spells off the same few sources (five_colour).

Every one is unpayable in this order.

### Search drops per deck

| deck | applies | drops | per 1k | single | root-inf | exhausted | realised | payer calls | ms | max ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| accomplished_alchemist | 513,921 | 3,374 | 6.6 | 0 | 132 | 2,116 | 1,126 | 54,443 | 986 | 2.7 |
| bruna | 564,491 | 25,206 | 44.7 | 9,266 | 6,690 | 8,560 | 690 | 50,745 | 1,006 | 2.8 |
| elves | 32,714 | 3,824 | 116.9 | 9 | 882 | 2,648 | 285 | 52,028 | 837 | 6.0 |
| five_colour | 2,102,369 | 65,036 | 30.9 | 15,840 | 28,762 | 16,067 | 4,367 | 347,678 | 6,620 | 9.2 |
| jumbo_cactuar | 81,397 | 1,235 | 15.2 | 0 | 1,052 | 133 | 50 | 2,937 | 41 | 0.6 |
| maze_s_end | 647,497 | 15,329 | 23.7 | 6,863 | 6,200 | 1,949 | 317 | 31,284 | 2,619 | 15.5 |
| nivmizzetcombo | 1,159,710 | 107,211 | 92.4 | 616 | 22,684 | 52,631 | **31,280** | 997,517 | 27,571 | 52.3 |
| sea_creatures | 383,877 | 545 | 1.4 | 0 | 0 | 464 | 81 | 1,958 | 38 | 0.3 |
| selesnya_lifegain | 100,380 | 329 | 3.3 | 4 | 0 | 315 | 10 | 5,911 | 155 | 2.4 |
| shades | 163,636 | 2,208 | 13.5 | 0 | 0 | 2,184 | 24 | 293,748 | 3,207 | 9.2 |
| stompy_surprise | 137,233 | 2,827 | 20.6 | 4 | 751 | 2,072 | 0 | 37,507 | 364 | 2.1 |
| unpredictable_cyclone | 2,569,311 | 503,821 | 196.1 | 225,035 | 195,426 | 81,792 | 1,568 | 899,158 | 7,799 | 4.1 |
| walls | 625,424 | 14,667 | 23.5 | 240 | 132 | 11,340 | 2,955 | 211,920 | 2,985 | 5.4 |

- **Concentration.** Niv-Mizzet Combo accounts for 73% of the realised drops. Its signets and filter lands make
  native's first payment strand a later blue cantrip, for example
  `Izzet Signet > Ponder > Ponder > Preordain`, re-paid as `Ponder` off `Spirebluff Canal + Izzet Signet`.
- **Cyclone** has two thirds of all drops, nearly all of them lines that cannot be paid.
- **Shades** has the costliest proofs: 293k payer calls for 2,184 exhausted lines, from Myriad Landscape and many
  identical Swamps.

### Payer-call histograms (0 / 1 / 2-4 / 5-16 / 17-64 / 65-256 / 257-1024 / >1024)

| | 0 | 1 | 2-4 | 5-16 | 17-64 | 65-256 | 257-1024 | >1024 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| search, realised | 0 | 0 | 0 | 20,499 | 21,981 | 273 | 0 | 0 |
| search, not realised | 0 | 262,711 | 56,536 | 101,097 | 21,242 | 2,795 | 601 | 0 |
| real, not realised | 0 | 35 | 25 | 11 | 8 | 0 | 1 | 0 |

The 1-call bucket is exactly the root-infeasible proofs. Realisation costs 5-64 payer calls. The worst failed proof
was 52 ms (Niv), and nothing reached the 3,000-call cap.

### Worked examples (JSONL `corpus.on.jsonl`)

- **Realised** (search; nivmizzetcombo gi 0, seed 7310001, turn 5, m1).
  - Line: `Izzet Signet{2}` [native Saprazzan Skerry] > `Ponder{U}` [native Island; alt Spirebluff Canal + Izzet
    Signet, opt 1] > `Ponder{U}` [native Spirebluff Canal; alt Island] > `Preordain{U}` [dropped; alt Izzet Signet].
  - Native pays the first Ponder with the Island and leaves no blue for Preordain. 18 payer calls.
- **Exhausted** (real; bruna gi 1, turn 4, m1). Line: `Wild Growth{G}` [Forest#27] > `Glittering Wish{W}{G}`. The
  oracle calls this plan PHANTOM: no order or payment pays it.
- **Root-infeasible** (real; unpredictable_cyclone). `Brainsurge{2}{U} > Seething Song{2}{R}` with four mana: the
  summed bill fails in 1 call.

### What the unrealised drops are: the oracle cross-check

The table below pairs the probe's verdict and the oracle's class on the same engine apply, over 6 decks x 20 games.
That is 137 unique probe events on oracle applies, of which 119 pair with a flag. Pairing is by decision and cards,
so a decision with several flagged sibling plans gives a mixed class.

| probe outcome \ oracle class | APPLY-DROP | APPLY-DROP-ORDER | ORDER/mixed | PHANTOM | PHANTOM-mixed | DROP-COVERED | CONT-DIFFERS (+mixed) |
|---|---:|---:|---:|---:|---:|---:|---:|
| exhausted | **0** | 9 | 13 | 28 | 11 | 7 | 13 |
| realised | 1 | 0 | 2 | **0** | 1 | 0 | 3 |
| root-infeasible | **1** | 0 | 0 | 12 | 3 | 2 | 6 |
| single | **2** | 0 | 0 | 3 | 2 | 0 | 0 |

- **No realisation contradicts the oracle.** The probe never realised a pure PHANTOM.
- **No exhausted line is payable in the given order.** Every exhausted line the oracle classifies is either:
  - PHANTOM-type (no order pays it, or another menu entry covers it); or
  - **APPLY-DROP-ORDER: payable only in another cast order** (9 pure, 13 mixed).

  Per the USER ruling, the backtracker does not permute the order. These are the order-needed failures, to be
  taken up explicitly.
- **The oracle's 6 APPLY-DROPs** (payable in the engine's order), case by case:

  | case | probe verdict | why |
  |---|---|---|
  | five_colour gi 6, Mana Cannons > Maelstrom Archangel | realised | |
  | elves gi 6, Priest > Priest > Genesis Wave | realised | |
  | elves gi 16, Joraga Warcaller > Ezuri | realised | |
  | stompy gi 1, Llanowar Elves > Natural Order > World War Hulk | root-infeasible | **The summed bound is not a relaxation here.** Natural Order sacrifices a creature, so a mana source leaves the board between casts. The bound reads the native last-cast board, which lacks the source the oracle's payment kept. |
  | five_colour gi 17, Faeburrow Elder / Jared Carthalion | single | **The payer refuses a payable single cast.** The oracle pays `{1}{W}{G}` with Zagoth Triome + Deathrite Shaman (W) + Stomping Ground, but the per-cast payer returns false on the cast's own board. No line backtracker built on the payer can fix this. It belongs to the payer as the payability authority (plan item 2). |
  | bruna gi 1, Wild Growth@7 + auraswap Colossification | single | **A kind the line model leaves out: an activated-ability payment** (auraswap, and likewise equip). The probe records cast payments only. The engine's failed decision #2 is the auraswap after Wild Growth, which is not in the probe's line. |

  The bound, the payer's own completeness and activations are all outside what a payment-only line backtracker can
  repair. Together they are 3 of the 6.
- **Is the summed bound too tight?** It is sound except when a source leaves between casts (above): 1 of the 24
  root-infeasible lines that paired with an oracle flag.
- **Is it too loose?** It ignores arrival time, so a mana rock pays its own cost. `Sol Ring{1} > Pilgrim{G}` passes
  the bound because Sol Ring's {C}{C} counts toward `{1}{G}`. That is why lines like this land in exhausted (2-16
  payer calls) instead of root-infeasible (1 call).
- **The prefix bound adds almost nothing.** I tried the summed bound at every later cast, to see whether it would
  separate these cases. It proved 129 lines in the whole corpus, all Niv, all genuinely exhausted, and none
  realised, so it is sound but nearly useless. An arrival-aware bound needs per-source arrival times, which means a
  real flow over (source arrival x colour), not a summed bill.

## Hook B: line-keep firings

| context | lrk fires | in recorded casts | frames | last cast | payer alone OK | payer alone strands | backtracker realises | same end board | not realised | payer calls | ms | max ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| real | 9 | 8 | 7 | 0 | 1 | 6 | 5 | 5 | 1 | 80 | 1 | 0.8 |
| search | 30,351 | 25,709 | 25,187 | 3,035 | 6,180 | 15,965 | 12,850 | ~12,730 | 3,115 | 228,589 | 6,709 | 46.0 |

Per deck (search): the backtracker realises / payer strands.

| deck | realised / strands |
|---|---|
| accomplished_alchemist | 1,347 / 1,640 |
| bruna | 2,768 / 3,562 |
| nivmizzetcombo | 1,768 / 3,071 |
| unpredictable_cyclone | 4,012 / 4,664 |
| walls | 1,891 / 1,956 |
| five_colour | 763 / 763 |
| sea_creatures | 222 / 227 |
| selesnya_lifegain | 48 / 48 |
| elves | 22 / 22 |
| maze_s_end | 8 / 8 |
| shades | 0 / 3 |

- **How often the payer alone strands the line:** in 72% of firings with a later recorded cast (15,971 of 22,152).
  In the remaining 28% the rung changed the payment, but native's own choice also completes the line.
- **Does the backtracker reproduce line-keep's rescue?** In **80.5%** of strands (12,855 of 15,971). In 99% of those
  it reaches the same final mana board as line-keep. It costs 5-64 payer calls (median bucket 5-16) and 6.7 s over
  the whole corpus, about 1% of CPU.
- **The 19.5% it misses (3,116) is an enumeration gap, not an order or bound problem.** In every example,
  line-keep's rescue depends on floating mana that a source-hold-out enumeration cannot express:
  - **Leaving float unspent.** bruna: Remote Farm pays Sol Ring's `{1}` and floats W. Line-keep stops Somberwald
    Sage from spending that W, so Glittering Wish gets it. Holding out a permanent cannot hold out a float unit.
  - **A filter land's output colour.** niv: Cascade Bluffs makes U+R. U pays Ponder or Curiosity and R floats for
    Generator Servant. The payer picks the output, and hold-outs cannot change it. This is also the single real-play
    miss: nivmizzetcombo gi 23, turn 4, `Ponder > Generator Servant`.
  - **Over-tapping to float the excess.** accomplished_alchemist: Accomplished Alchemist, and Arbor Elf untapping a
    Forest, are tapped beyond the bill, so `Nourish{G}{G}` or `Stroke of Genius` pays from float.
- **`last` (3,035):** line-keep fired on the frame's last recorded cast. What it protected is not a cast in this
  apply: an activation or a later phase. The probe cannot say whether deleting line-keep loses anything there. Step 1
  must look before deleting.
- **Real play:** line-keep fired 9 times in 520 games. Deleting it with the current enumeration would lose 1 real
  rescue (the niv filter-land case), on top of the search-time effect.

## Verdict on the riskiest assumption

*"A bounded native-first line backtracker realises the stranded lines and what line-keep rescues, at an acceptable
cost"*: **it holds for its model, but its model is too narrow to delete line-keep yet.**

- **Cheap and sound.** Zero capped runs, and no realisation the oracle contradicts. Realising costs 5-64 payer calls,
  and most failure proofs cost 1. The whole backtracking cost is about 9% of corpus CPU even in this
  copy-everything probe.
- **It realises every oracle APPLY-DROP inside its model:** 3 of 3.
- **Most drop traffic is not stranded payments.** 94% of search drops, and 100% of real drops, are lines that no
  payment in the given order pays: a single cast, a summed-bill failure, or exhaustion. The cost of step 1 is
  therefore mostly the cost of proving lines unpayable, which strengthens the plan's item 2: gate admissions should
  come from the payer.
- **Line-keep: 80% reproduced, with the same end board.** The other 20% needs float allocation, which the
  enumeration lacks.

## What step 1 (the play-changing step) needs

1. **A per-cast enumeration that covers float, beyond source hold-outs.**
   - hold out float units by colour;
   - choose the output of filter lands and multi-mana or any-colour sources;
   - over-tap a source to float its excess.

   Without these, deleting line-keep loses about 20% of its rescues (1 in 520 real games here). Do this before the
   deletion, and re-run hook B: the target is "not realised" near 0.
2. **Fix the summed bound for sources that leave mid-line.** Example: a Natural Order sacrifice. Compute the bound on
   a board that restores any source removed between casts, not on the native last-cast board. Otherwise it can
   prune a payable line. Consider an arrival-aware flow bound later to move the rock-self-funding cases from
   exhausted to 1-call proofs. That is a pure CPU question.
3. **Snapshot cheaply.** Store mana-relevant boards per cast (permanent mana fields, the pools, life and energy), not
   GameState copies. The probe's recording alone cost 13% CPU.
4. **Keep in mind what the backtracker cannot do,** and route it elsewhere:
   - payer single-cast refusals (five_colour's Deathrite) go to the payer as authority;
   - activations in the line (auraswap, equip) need line-model support;
   - order-needed lines (APPLY-DROP-ORDER, all exhausted here) are to be taken up explicitly with the USER, not
     searched.
5. **Expect a play change concentrated in Niv-Mizzet Combo** (73% of realised search drops), then five_colour, walls,
   Cyclone and Alchemist.
   - Real executed applies themselves do not change; the change comes through the search choosing differently.
   - Validate as a play change: held-out A/B on the moving decks, then accept smoke and regression GT.
   - Measure the CPU at play settings, since realised lines also make the search continue deeper.

## Reproduce

```
cd /workspaces/MagicDeckTester/.claude/worktrees/line-payer
S=/workspaces/MagicDeckTester/build/scratch/line-payer
python3 logs/line-payer/make_manifest.py $S/corpus.json 40
bash $S/run_ident.sh $S/corpus.json corpus 28                 # base / off / on arms, MTG_PGO=0
python3 logs/line-payer/summarize.py $S/corpus.on.err ctx      # or: real | search | sum
python3 logs/line-payer/events.py $S/corpus.on.jsonl real      # per-context event breakdown (JSONL sampled: 4000/job@ctx)
python3 logs/line-payer/make_manifest.py $S/oracle.json 20 stompy_surprise,bruna,five_colour,elves,shades,walls
MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_LINEPAY_PROBE=1 MTG_LINEPAY_PROBE_OUT=$S/oracle.on.jsonl $S/mtg.probe --batch $S/oracle.json --threads 24 2> $S/oracle.err
python3 logs/line-payer/oracle_xcheck.py $S/oracle.err $S/oracle.on.jsonl
```
