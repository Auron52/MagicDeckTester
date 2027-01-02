#pragma once
// THE READ-SIDE FIDELITY AUDIT (idea agent fcfid, docs/design/duel-idea-forecast-fidelity.md section 4;
// MTG_DUEL_FC_FID, DEFAULT OFF, PRINT ONLY).
//
// WHAT IT CHECKS. A development forecast plays the other side's turn in ITS OWN state with the real engine: its combat is
// resolved by ResolveCombatDamage against our projected board, blocked by the rule (ctrlblock::RulePlan, CaptureHook).
// The searching side then READS that turn in its own lookahead (DuelChannel.cpp, LookaheadOpponentCombatImpl's one_turn):
// the forecast's combat VIEW is developed onto our line's board (DevelopTo), and the combat is re-resolved in a mirrored
// scratch state (LaCombatMirror). Everything the transfer drops is lost from the lookahead while the forecast itself
// still holds it. Both read-side defects of the game-deciding S11__Merfolk__Stompy__01 seq 39 were of this kind (the
// islandize link renumbered wrongly in the mirror, s11fix-lethal item 1; the lord's landwalk grant never reaching the
// projection, s12fix-utfix defect E): "the forecast holds the lethal turn; the lookahead's reading of it loses it", and
// all 8 worlds read survival. Each was found by hand, one review at a time.
//
// THE IDENTITY. When the lookahead's notional combat has the SAME INPUTS as the forecast's combat -- the same attackers
// (projection numbers), the same untapped creatures of ours able to block (our card numbers), no Parallax Wave exile in
// between -- then the forecast's own blocking rule, re-applied in the mirror (`rule_dmg`: RulePlan on a copy of the
// mirror, resolved), MUST deal exactly the forecast's combat damage (`fc_dmg`). A difference is a transfer defect by
// construction: a characteristic (evasion, a pump, a keyword, a link, a static) the view or the mirror lost or invented.
// The lookahead's own damage (`la_dmg`, our SEARCHED blocks) is printed beside it; it may legitimately be lower.
//
// COST. Off: nothing (one static bool). On: one extra combat resolution on a copy per notional combat that read a
// forecast turn, plus one print. Play is unchanged either way: nothing is read back.
#include "../core/EnvFlags.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace duel
{
namespace fcfid
{
// MTG_DUEL_FC_FID (DEFAULT OFF; diagnostic, print only: play is identical on and off). ForceForTest() is the unit
// tests' switch (-1 = the flag).
inline int& ForceForTest() { static int v = -1; return v; }
inline bool On()
{
    if (ForceForTest() >= 0) { return ForceForTest() != 0; }
    static const bool on = EnvOn("MTG_DUEL_FC_FID");
    return on;
}

enum class Cls : int
{
    kSame = 0,          // same inputs, rule_dmg == fc_dmg: the transfer is faithful here
    kTransferLoss = 1,  // same inputs, rule_dmg < fc_dmg: the lookahead lost damage the forecast dealt (the F23 class)
    kTransferGain = 2,  // same inputs, rule_dmg > fc_dmg: the lookahead invented damage
    kInputsDiffer = 3,  // the line changed the attackers, removed a forecast blocker, or a Wave exiled: not comparable
    kLossFewer = 4,     // some of the forecast's blockers are gone in the line, yet rule_dmg < fc_dmg: a loss signal
};

inline const char* ClsName(Cls c)
{
    switch (c)
    {
    case Cls::kSame: return "same";
    case Cls::kTransferLoss: return "LOSS";
    case Cls::kTransferGain: return "GAIN";
    case Cls::kInputsDiffer: return "differ";
    case Cls::kLossFewer: return "LOSS-fewer";
    }
    return "?";
}

// One notional combat that read a forecast turn. Attackers: the forecast side's projection numbers. Blockers: our card
// numbers of our untapped creatures (the forecast recorded them off its projections of our board; the lookahead off the
// mirror). `rule_dmg` is resolved in a copy of the mirror where ONLY the forecast's blockers may block (every other
// creature of ours -- one the line added, a Ghalta from Natural Order -- is tapped in the copy), so a line that ADDS
// blockers still compares like with like: the S11__Merfolk__Stompy__01 seq 39 shape, where the line's Ghalta and
// Terastodon were the creatures the lost islandwalk let block, and the elves the forecast met were blocked out too.
struct Obs
{
    std::vector<int> fc_atk, la_atk;
    std::vector<int> fc_blk, la_blk;
    int fc_dmg = 0;     // the forecast game's own combat damage to us this turn (ForecastTurn::combat_dmg)
    int rule_dmg = 0;   // the mirror's combat, forecast blockers only, resolved with the forecast's blocking rule (copy)
    int la_dmg = 0;     // the mirror's combat as the lookahead resolved it (searched or rule blocks, Wave responses)
    int wave_exiled = 0;
};

inline bool SameSet(std::vector<int> a, std::vector<int> b)
{
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return a == b;
}
// Every element of `sub` is in `super` (multisets: card numbers are unique per side, so sets).
inline bool Subset(std::vector<int> sub, std::vector<int> super)
{
    std::sort(sub.begin(), sub.end());
    std::sort(super.begin(), super.end());
    return std::includes(super.begin(), super.end(), sub.begin(), sub.end());
}
// Whether our creature `n` may block in the rule copy: it was one of the forecast's blockers.
inline bool MayBlockInRuleCopy(const Obs& o, int n)
{
    return std::find(o.fc_blk.begin(), o.fc_blk.end(), n) != o.fc_blk.end();
}

inline Cls Classify(const Obs& o)
{
    if (o.wave_exiled > 0 || !SameSet(o.fc_atk, o.la_atk)) { return Cls::kInputsDiffer; }
    if (Subset(o.fc_blk, o.la_blk))
    {
        if (o.rule_dmg == o.fc_dmg) { return Cls::kSame; }
        return o.rule_dmg < o.fc_dmg ? Cls::kTransferLoss : Cls::kTransferGain;
    }
    return o.rule_dmg < o.fc_dmg ? Cls::kLossFewer : Cls::kInputsDiffer;
}

// The `[fc-fid]` line (stderr; logs/duel/fcfid/fid_summary.py aggregates it). `k` = the forecast turn read (1 = the
// round's own turn), `main` = the round's own turn (false: an extra turn it took in the same round).
inline std::string Line(const Obs& o, int k, bool main, int our_life)
{
    const Cls c = Classify(o);
    char buf[256];
    std::snprintf(buf, sizeof buf,
                  "[fc-fid] k=%d main=%d cls=%s fc_atk=%zu la_atk=%zu fc_blk=%zu la_blk=%zu fc_dmg=%d rule_dmg=%d la_dmg=%d "
                  "wave=%d life=%d",
                  k, main ? 1 : 0, ClsName(c), o.fc_atk.size(), o.la_atk.size(), o.fc_blk.size(), o.la_blk.size(),
                  o.fc_dmg, o.rule_dmg, o.la_dmg, o.wave_exiled, our_life);
    return buf;
}
}   // namespace fcfid
}   // namespace duel
