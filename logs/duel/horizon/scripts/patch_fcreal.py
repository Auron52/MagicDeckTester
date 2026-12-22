#!/usr/bin/env python3
"""Horizon-census diagnostic: a side whose forecasts of the other side read that side's REAL hand and library
(a_fc_real / b_fc_real, default off = byte-identical). The census's clairvoyant arm (class d)."""
import sys
W = sys.argv[1]

def sub(path, old, new, count=1):
    p = W + "/" + path
    s = open(p).read()
    n = s.count(old)
    if n != count:
        raise SystemExit(f"{path}: expected {count} of {old!r}, found {n}")
    open(p, "w").write(s.replace(old, new))

sub("src/duel/DuelRunner.h", "    bool develop_alt = true;\n",
    "    bool develop_alt = true;\n"
    "    // CLAIRVOYANT FORECAST (diagnostic, manifest duel \"a_fc_real\" / \"b_fc_real\", default off): this side's development\n"
    "    // forecasts of the other side play it on its REAL hand and library (no determinisation; the K samples are one\n"
    "    // forecast). The horizon census's class-(d) arm only: it reads hidden information, never a play setting.\n"
    "    bool fc_real = false;\n")
sub("src/duel/DuelRunner.cpp",
    "    DeterminiseSample(st, 0, seed, sample);   // sample 0 = Determinise(seed); k > 0 = joint sample k (NcK.h)\n",
    "    if (sample >= 0) { DeterminiseSample(st, 0, seed, sample); }   // sample 0 = Determinise(seed); k > 0 = joint sample k (NcK.h)\n"
    "    // sample < 0: the CLAIRVOYANT forecast (SideConfig::fc_real, diagnostic): the real hidden zones as given.\n")
sub("src/duel/DuelRunner.cpp",
    "                                cfg, fcpu, &X.dev_cpu_us, nullptr, 0, &fck, nk);\n",
    "                                cfg, fcpu, &X.dev_cpu_us, X.cfg->fc_real ? &Y : nullptr, X.cfg->fc_real ? 1 : 0,\n"
    "                                &fck, nk);\n")
# ScratchForecast: with diag bit 1 and the real zones copied, forecast once without determinisation.
sub("src/duel/DuelSplit.inc",
    "    fc.emplace(MakeForecast(tmp, pv, xv, base_turn, turns, fseed, cfg.abandon_units, cfg.game_index,\n"
    "                            X.cfg->develop_alt, fcpu, dev_cpu));\n",
    "    const int s0 = (X.cfg->fc_real && (diag & 1)) ? -1 : 0;   // the clairvoyant census arm: no determinisation\n"
    "    fc.emplace(MakeForecast(tmp, pv, xv, base_turn, turns, fseed, cfg.abandon_units, cfg.game_index,\n"
    "                            X.cfg->develop_alt, fcpu, dev_cpu, s0));\n"
    "    for (int k = 1; s0 < 0 && fck != nullptr && k < nk; ++k) { fck->push_back(*fc); }\n")
sub("src/duel/DuelSplit.inc",
    "    for (int k = 1; fck != nullptr && k < nk; ++k)\n    {\n        long long kcpu = 0;",
    "    for (int k = 1; s0 == 0 && fck != nullptr && k < nk; ++k)\n    {\n        long long kcpu = 0;")
sub("src/runner/BatchRunner.cpp",
    "        int              a_turn_depth = -1, b_turn_depth = -1;           // \"a_turn_depth\" / \"b_\" (diagnostic; -1 = off)\n",
    "        int              a_turn_depth = -1, b_turn_depth = -1;           // \"a_turn_depth\" / \"b_\" (diagnostic; -1 = off)\n"
    "        bool             a_fc_real = false, b_fc_real = false;         // \"a_fc_real\" / \"b_\" (diagnostic)\n")
sub("src/runner/BatchRunner.cpp",
    "        ds.a_turn_depth = dj.value(\"a_turn_depth\", -1);\n",
    "        ds.a_turn_depth = dj.value(\"a_turn_depth\", -1);\n"
    "        ds.a_fc_real = dj.value(\"a_fc_real\", false);\n"
    "        ds.b_fc_real = dj.value(\"b_fc_real\", false);\n")
sub("src/runner/BatchRunner.cpp",
    "                    dc.a.develop_alt = ds.a_develop_alt;\n",
    "                    dc.a.develop_alt = ds.a_develop_alt;\n                    dc.a.fc_real = ds.a_fc_real;\n")
sub("src/runner/BatchRunner.cpp",
    "                    dc.b.develop_alt = ds.b_develop_alt;\n",
    "                    dc.b.develop_alt = ds.b_develop_alt;\n                    dc.b.fc_real = ds.b_fc_real;\n")
print("ok")
