#pragma once
// PROBE-CARRY IDENTITY GATE (ExhaustiveKeep.cpp LoadProbeCarry), header-only so the unit tests can reach it
// (ExhaustiveKeep.cpp is compiled into mtg-analyze only).
//
// A complete recommend-probe chunk (<out_raw>.probe) is one rollout of EVERY cell-side at r=0 -- the gen's own
// r=0 slice when it was rolled by the same engine. It is carried only when every fingerprint matches:
// the probe/floor_complete markers, bucket_fp, deck_fp, seed_base, K, max_mull, equiv_seed (and, checked by
// the caller, the rollout config: depth/budget/max_turns). The PLAY DIGEST must match too -- EXCEPT when the
// USER names the probe's digest in MTG_KEEP_RETAIN_FOREIGN, the same named-digest permission the journal
// resume gate honours (USER 2026-12-02, Beasts: "if we have say 1 complete set of rollouts, we can keep that
// and have the newer engine generate the rest"). A retained carry makes the run MIXED-PROVENANCE: the caller
// stamps that into the journal header and both artifacts. Never a blanket boolean: the permission names one
// digest, so it expires with that engine.
#include <cstdint>
#include <string>

namespace probecarry
{
// The fields of a probe chunk's `meta` the gate reads (plain types: no JSON here).
struct ProbeMeta
{
    bool probe = false;
    bool floor_complete = false;
    std::uint64_t bucket_fp = 0, deck_fp = 0, seed_base = ~0ULL, equiv_seed = 0;
    int K = -1, max_mull = -1;
    std::string play_digest;
};
// What this run expects.
struct Expect
{
    std::uint64_t bucket_fp = 0, deck_fp = 0, seed_base = 0, equiv_seed = 0;
    int K = 0, max_mull = 0;
    std::string play_digest;
    std::string retain_foreign;   // MTG_KEEP_RETAIN_FOREIGN ("" = unset; "0" already normalised to "")
};
enum class Verdict
{
    Refuse,          // a marker or fingerprint differs: never carried, whatever the retain flag says
    RefuseDigest,    // every fingerprint matches but the play digest does not, and it is not the named one
    Match,           // same engine: the probe IS this gen's r=0 slice, byte-identically
    Retained,        // foreign engine, admitted because MTG_KEEP_RETAIN_FOREIGN names exactly its digest
};
inline bool FingerprintsMatch(const ProbeMeta& m, const Expect& e)
{
    return m.probe && m.floor_complete && m.bucket_fp == e.bucket_fp && m.deck_fp == e.deck_fp
        && m.seed_base == e.seed_base && m.K == e.K && m.max_mull == e.max_mull && m.equiv_seed == e.equiv_seed;
}
inline Verdict Judge(const ProbeMeta& m, const Expect& e)
{
    if (!FingerprintsMatch(m, e)) { return Verdict::Refuse; }
    if (m.play_digest == e.play_digest) { return Verdict::Match; }
    // A digest-less side cannot be NAMED, so it can never be retained.
    if (!m.play_digest.empty() && !e.play_digest.empty() && !e.retain_foreign.empty()
        && e.retain_foreign == m.play_digest)
    { return Verdict::Retained; }
    return Verdict::RefuseDigest;
}
}   // namespace probecarry
