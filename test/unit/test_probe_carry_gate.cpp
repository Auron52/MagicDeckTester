// Unit cover for the PROBE-CARRY identity gate (src/analyzer/ProbeCarryGate.h, used by ExhaustiveKeep.cpp's
// LoadProbeCarry). A complete recommend probe is carried as the gen's r=0 slice when every fingerprint matches.
// The play digest must match too, unless the USER names the probe's digest in MTG_KEEP_RETAIN_FOREIGN (USER
// 2026-12-02, Beasts), which makes the run MIXED-PROVENANCE. The permission names ONE digest and never
// overrides any other fingerprint.
#include <doctest/doctest.h>
#include "../../src/analyzer/ProbeCarryGate.h"

namespace
{
probecarry::ProbeMeta Probe(const std::string& digest)
{
    probecarry::ProbeMeta m;
    m.probe = true; m.floor_complete = true;
    m.bucket_fp = 11; m.deck_fp = 22; m.seed_base = 33; m.equiv_seed = 44; m.K = 23; m.max_mull = 6;
    m.play_digest = digest;
    return m;
}
probecarry::Expect Run(const std::string& digest, const std::string& retain)
{
    probecarry::Expect e;
    e.bucket_fp = 11; e.deck_fp = 22; e.seed_base = 33; e.equiv_seed = 44; e.K = 23; e.max_mull = 6;
    e.play_digest = digest; e.retain_foreign = retain;
    return e;
}
}   // namespace

TEST_CASE("probe carry: the same engine carries; a foreign one needs its digest NAMED")
{
    using probecarry::Judge; using probecarry::Verdict;
    CHECK(Judge(Probe("aaaa"), Run("aaaa", "")) == Verdict::Match);
    CHECK(Judge(Probe("aaaa"), Run("aaaa", "bbbb")) == Verdict::Match);          // a same-engine carry ignores the flag
    CHECK(Judge(Probe("aaaa"), Run("cccc", "")) == Verdict::RefuseDigest);       // default: refused, as before
    CHECK(Judge(Probe("aaaa"), Run("cccc", "aaaa")) == Verdict::Retained);       // named -> mixed provenance
    CHECK(Judge(Probe("aaaa"), Run("cccc", "bbbb")) == Verdict::RefuseDigest);   // permission is per-digest
    CHECK(Judge(Probe("aaaa"), Run("cccc", "cccc")) == Verdict::RefuseDigest);   // naming OUR digest admits nothing
    CHECK(Judge(Probe(""), Run("cccc", "")) == Verdict::RefuseDigest);           // a digest-less probe cannot be named
    CHECK(Judge(Probe("aaaa"), Run("", "aaaa")) == Verdict::RefuseDigest);       // nor admitted into a digest-less run
}

TEST_CASE("probe carry: the retain permission never overrides another fingerprint")
{
    using probecarry::Judge; using probecarry::Verdict;
    const probecarry::Expect e = Run("cccc", "aaaa");
    auto refused = [&](auto mutate)
    {
        probecarry::ProbeMeta m = Probe("aaaa");
        mutate(m);
        return Judge(m, e) == Verdict::Refuse;
    };
    CHECK(refused([](probecarry::ProbeMeta& m) { m.probe = false; }));
    CHECK(refused([](probecarry::ProbeMeta& m) { m.floor_complete = false; }));
    CHECK(refused([](probecarry::ProbeMeta& m) { m.bucket_fp = 12; }));
    CHECK(refused([](probecarry::ProbeMeta& m) { m.deck_fp = 23; }));
    CHECK(refused([](probecarry::ProbeMeta& m) { m.seed_base = 34; }));
    CHECK(refused([](probecarry::ProbeMeta& m) { m.equiv_seed = 45; }));
    CHECK(refused([](probecarry::ProbeMeta& m) { m.K = 22; }));
    CHECK(refused([](probecarry::ProbeMeta& m) { m.max_mull = 5; }));
    // ...and with every fingerprint intact the named digest is admitted.
    CHECK(Judge(Probe("aaaa"), e) == Verdict::Retained);
}
