#!/usr/bin/env python3
"""Horizon-census diagnostic levers (default -1 = off, byte-identical): per-side own in-duel depth (a_turn_depth /
b_turn_depth) and per-side forecast length (a_develop_turns / b_develop_turns)."""
import sys
W = sys.argv[1]

def sub(path, old, new, count=1):
    p = W + "/" + path
    s = open(p).read()
    n = s.count(old)
    if n != count:
        raise SystemExit(f"{path}: expected {count} of {old!r}, found {n}")
    s = s.replace(old, new)
    open(p, "w").write(s)

sub("src/duel/DuelRunner.h",
    "    int PlayBudgetMs() const { return turn_budget_ms >= 0 ? turn_budget_ms : budget_ms; }\n",
    "    int PlayBudgetMs() const { return turn_budget_ms >= 0 ? turn_budget_ms : budget_ms; }\n"
    "    // TURN DEPTH (diagnostic, manifest duel \"a_turn_depth\" / \"b_turn_depth\"; -1 = depth): this side's own search\n"
    "    // depth from the end of its mulligan on, as turn_budget_ms for the budget. The mulligan and the OTHER side's model\n"
    "    // of this side keep `depth`, so a pair that differs only here keeps the same hand and the same opponent model\n"
    "    // (the horizon census, logs/duel/horizon/census.md: does a deeper own search survive the same deal).\n"
    "    int turn_depth = -1;\n"
    "    int TurnDepth() const { return turn_depth >= 0 ? turn_depth : depth; }\n")

sub("src/duel/DuelRunner.cpp",
    "            if (c.turn_budget_ms >= 0) { x.ai->SetSearchSettings(c.depth, c.turn_budget_ms); }\n",
    "            if (c.turn_budget_ms >= 0 || c.turn_depth >= 0) { x.ai->SetSearchSettings(c.TurnDepth(), c.PlayBudgetMs()); }\n")

sub("src/runner/BatchRunner.cpp",
    "        int              a_turn_budget_ms = -1, b_turn_budget_ms = -1;   // \"a_turn_budget_ms\" / \"b_\" (diagnostic; -1 = off)\n",
    "        int              a_turn_budget_ms = -1, b_turn_budget_ms = -1;   // \"a_turn_budget_ms\" / \"b_\" (diagnostic; -1 = off)\n"
    "        int              a_turn_depth = -1, b_turn_depth = -1;           // \"a_turn_depth\" / \"b_\" (diagnostic; -1 = off)\n"
    "        int              a_develop_turns = -1, b_develop_turns = -1;     // \"a_develop_turns\" / \"b_\" (-1 = develop_turns)\n")

sub("src/runner/BatchRunner.cpp",
    "        ds.b_turn_budget_ms = dj.value(\"b_turn_budget_ms\", -1);\n",
    "        ds.b_turn_budget_ms = dj.value(\"b_turn_budget_ms\", -1);\n"
    "        ds.a_turn_depth = dj.value(\"a_turn_depth\", -1);\n"
    "        ds.b_turn_depth = dj.value(\"b_turn_depth\", -1);\n"
    "        ds.a_develop_turns = dj.value(\"a_develop_turns\", -1);\n"
    "        ds.b_develop_turns = dj.value(\"b_develop_turns\", -1);\n"
    "        for (int v : { ds.a_develop_turns, ds.b_develop_turns })\n"
    "        {\n"
    "            if (v != -1 && (v < 1 || v > 10))\n"
    "            { throw std::runtime_error(\"manifest job \\\"\" + j.name + \"\\\": duel a_/b_develop_turns must be 1..10\"); }\n"
    "        }\n")

sub("src/runner/BatchRunner.cpp",
    "                    dc.a.develop_turns = ds.develop_turns;\n",
    "                    dc.a.develop_turns = ds.a_develop_turns >= 1 ? ds.a_develop_turns : ds.develop_turns;\n")
sub("src/runner/BatchRunner.cpp",
    "                    dc.b.develop_turns = ds.develop_turns;\n",
    "                    dc.b.develop_turns = ds.b_develop_turns >= 1 ? ds.b_develop_turns : ds.develop_turns;\n")
sub("src/runner/BatchRunner.cpp",
    "                    dc.a.turn_budget_ms = ds.a_turn_budget_ms;\n",
    "                    dc.a.turn_budget_ms = ds.a_turn_budget_ms;\n"
    "                    dc.a.turn_depth = ds.a_turn_depth;\n")
sub("src/runner/BatchRunner.cpp",
    "                    dc.b.turn_budget_ms = ds.b_turn_budget_ms;\n",
    "                    dc.b.turn_budget_ms = ds.b_turn_budget_ms;\n"
    "                    dc.b.turn_depth = ds.b_turn_depth;\n")
print("ok")
