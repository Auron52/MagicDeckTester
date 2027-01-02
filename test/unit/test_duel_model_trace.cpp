// spd-model: THE MODEL-DATA TRACE's pure parts (src/duel/DuelModelTrace.h; MTG_DUEL_MODEL_TRACE, LOG ONLY; design
// docs/design/duel-spd-model.md section 5). The offline models join world proposals to the pick by the key hash, and
// read each world's cost from the snapshot deltas, so both must be stable and exact.
#include <doctest/doctest.h>

#include "duel/DuelModelTrace.h"

#include <string>

TEST_CASE("model trace: FNV-1a key hash is the reference value and distinguishes keys")
{
    CHECK(duelmodel::KeyHash("") == 14695981039346656037ull);
    CHECK(duelmodel::KeyHash("a") == 0xaf63dc4c8601ec8cull);   // FNV-1a 64 reference vector
    CHECK(duelmodel::KeyHash("land=Forest") != duelmodel::KeyHash("land=Forest "));
    CHECK(duelmodel::Hex16(0x1ull) == "0000000000000001");
}

TEST_CASE("model trace: snapshot delta and the two line shapes")
{
    duelmodel::Snap a, b;
    a.units = 10; a.cpu_us = 1000; a.fc_us = 500; a.fc_games = 1; a.fc_units = 7;
    b.units = 35; b.cpu_us = 9000; b.fc_us = 4500; b.fc_games = 4; b.fc_units = 27;
    const duelmodel::Snap d = duelmodel::Delta(a, b);
    CHECK(d.units == 25);
    CHECK(d.cpu_us == 8000);
    CHECK(d.fc_us == 4000);
    CHECK(d.fc_games == 3);
    CHECK(d.fc_units == 20);
    const std::string w = duelmodel::WorldLine("J1", 3, true, 2, d, 7, 4, "<none>");
    CHECK(w == "[mdl-w] job=J1 T3 pre=1 k=2 units=25 cpu_ms=8 fc_ms=4 fc_g=3 fc_u=20 win=7 depth=4 key="
               + duelmodel::Hex16(duelmodel::KeyHash("<none>")));
    const std::string dl = duelmodel::DecisionLine(nullptr, 5, false, 8, true, "<pass>", 17, d);
    CHECK(dl == "[mdl-dec] job=- T5 pre=0 K=8 voted=1 played=" + duelmodel::Hex16(duelmodel::KeyHash("<pass>"))
                + " cells=17 s2_units=25 s2_cpu_ms=8 s2_fc_ms=4 s2_fc_g=3");
}

TEST_CASE("model trace: Take sums every forecast kind of the accumulator")
{
    duelcost::Acc acc;
    duelcost::Book(&acc, duelcost::kMain, 2000, 10);
    duelcost::Book(&acc, duelcost::kAdd, 3000, 5);
    const duelmodel::Snap s = duelmodel::Take(100, 50, acc);
    CHECK(s.units == 100);
    CHECK(s.cpu_us == 50);
    CHECK(s.fc_us == 5000);
    CHECK(s.fc_games == 2);
    CHECK(s.fc_units == 15);
}
