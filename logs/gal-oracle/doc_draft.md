## Galadriel: converter extensions and colour assignments (2026-11-29, branch `wip/gal-oracle`)

**Why Galadriel could not be gated.** Gate `claude-queue-20261128c` measured Galadriel at ~180 core-s a game oracle-on
(two 63-game chunks: 11,341 and 6,402 core-s) against 0.09 s off, so its chunks never finished between filler yields.
The time is in the payment tables (`MinimalPayments`), not in applies: seed 30076004 T4 m1 (264 plans) made 21,314
applies but 4.38 M verify payments and 3.32 M state keys, 72 CPU s for a game that plays in 0.1 s. Its 45 distinct
tables (the memo served 233 more) were all cut at the 131,072-probe ceiling, so every plan was UNMODELED "payment
enumeration capped". Two families:

* **Galadriel's {1}{G}{U}** (25 tables, 3.28 M probes, 50 options each). Four Rumble Arenas and four Crystal Grottos
  ({1},{T}: one mana of any colour) beside the Temples. `ExtendFed` extends every paying set with every sequence of
  converter taps (one face of four at a time, recursing on every extension that pays: ~4^8 per set), and an extension
  that fails in Build's order is retried in every other order and then with every named feed unit (`MTG_ORACLE_FEED_COLOR`,
  458632474) -- 8! reorders for the first failing 8-converter leaf. The ceiling fell after TWO paying sets.
* **Crackle with Power at X = 14** ({X}{42}{R}{R} off ~47 lands; 16 tables, 1.05 M probes, 15 options each). Every colour
  assignment of every Temple class that covers the bill is verified; each is its own pre-tap key (the pools differ).

**`MTG_ORACLE_FED_ZERO_FOLD` (default ON, oracle-only): a dominance collapse.** A paying set whose payment left nothing
floating is not extended with converter taps. Every converter face of the table is net zero and inert (measured:
`Face::fed_inert`, the tap changes nothing but its own tapped flag / tap mark and the pools), so an extension's pool
holds as many units as the set's own, a flat bill spends exactly its mana value of them, and an extension that pays
also ends with nothing floating: P's result with more sources tapped, on the same core board -- strictly dominated by P,
which is already in the table. That is the frontier Pareto prune's premise applied before the extension is enumerated;
on the last payment no verdict reads a dominated outcome (the cover and the strictest dominating outcome are P's or
better's; P precedes its extensions). The table changes (it loses those options), so a table that was cut now
completes: such plans lose their UNMODELED "enumeration capped" and get a verdict. Self-check
`MTG_ORACLE_FED_ZERO_FOLD_CHECK=1` pays every option a folded subtree would have recorded and compares it with P.

**`MTG_ORACLE_PURE_FACE_FOLD` (default ON, oracle-only, byte-identical tables).** A tap set whose classes are all
PURE (every face the same one-unit tap: equal `Face::effect`, only the colour differs) and whose pool covers a flat bill
exactly ends, if it pays, on the same board as any other assignment of the same copy counts: the same copies tapped, the
pool empty. Once one assignment of those counts has paid that way, a later one would pay into the recorded result (a
no-op on the table); it is not made but still COUNTS as its probe and leaves its pre-tap memo entry, so the table holds
the same options in the same order, cut at the same probe. Self-check `MTG_ORACLE_PURE_FACE_FOLD_CHECK=1`.
