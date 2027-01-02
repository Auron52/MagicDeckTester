// fcfid (docs/design/duel-idea-forecast-fidelity.md section 4): the read-side fidelity audit's classifier
// (duel/FcFidelity.h; MTG_DUEL_FC_FID, default off, print only). The positions are the reviewed set-11 ones.
#include <doctest/doctest.h>

#include "duel/FcFidelity.h"

#include <string>
#include <vector>

using duel::fcfid::Classify;
using duel::fcfid::Cls;
using duel::fcfid::Obs;

namespace
{
// S11__Merfolk__Stompy__01 round 3, Stompy (B) searching (logs/duel/set11-review/Merfolk-Stompy.md seq 39-40, F23): B's
// forecast of Merfolk's round-3 turn held the lethal Master turn (`[duel-dev] round=3 by=B turns=1 [atk=3 perms=7]`;
// the real turn dealt 11 combat damage to Stompy at 9, duel.json seq of round 3). The line B played put Ghalta and
// Terastodon onto the battlefield (Natural Order); in the lookahead the islandwalkers were blockable (the lost islandize
// link, s11fix-lethal item 1, and the lord's landwalk grant, s12fix-utfix defect E), so all 8 worlds read survival.
// Projection numbers of Merfolk's attackers and Stompy's card numbers are illustrative; the shape is the review's.
Obs F23(int rule_dmg)
{
    Obs o;
    o.fc_atk = { 100011, 100012, 100013 };   // Master of the Pearl Trident and two lord-pumped Merfolk (projections)
    o.la_atk = { 100013, 100011, 100012 };   // the same three, declared in another order
    o.fc_blk = { 21, 22 };                   // Stompy's untapped elves when the forecast was made
    o.la_blk = { 22, 21, 40, 41 };           // ...plus the line's Ghalta (40) and Terastodon (41)
    o.fc_dmg = 11;
    o.rule_dmg = rule_dmg;
    o.la_dmg = 0;
    return o;
}
}   // namespace

TEST_CASE("fcfid: the F23 shape -- a line that ADDS blockers still compares like with like")
{
    // The defect: the elves block the islandwalkers in the mirror, so the forecast's rule meets 2 damage, not 11.
    CHECK(Classify(F23(2)) == Cls::kTransferLoss);
    // Fixed (islandwalk carried): the forecast's own rule, forecast blockers only, deals the forecast's 11.
    CHECK(Classify(F23(11)) == Cls::kSame);
    // A mirror that invents damage is flagged too.
    CHECK(Classify(F23(14)) == Cls::kTransferGain);
    // Only the forecast's blockers may block in the rule copy: the line's Ghalta / Terastodon are tapped there.
    const Obs o = F23(11);
    CHECK(duel::fcfid::MayBlockInRuleCopy(o, 21));
    CHECK(duel::fcfid::MayBlockInRuleCopy(o, 22));
    CHECK_FALSE(duel::fcfid::MayBlockInRuleCopy(o, 40));
    CHECK_FALSE(duel::fcfid::MayBlockInRuleCopy(o, 41));
}

TEST_CASE("fcfid: inputs that differ are not compared, except a loss with fewer blockers")
{
    Obs o = F23(11);
    o.la_atk.pop_back();   // the lookahead's hold-back kept one attacker home
    CHECK(Classify(o) == Cls::kInputsDiffer);

    o = F23(11);
    o.wave_exiled = 1;     // our Parallax Wave exiled an attacker before blocks
    CHECK(Classify(o) == Cls::kInputsDiffer);

    o = F23(11);
    o.la_blk = { 22, 40, 41 };   // the line attacked with elf 21: one forecast blocker is gone
    CHECK(Classify(o) == Cls::kInputsDiffer);   // fewer blockers, at least the forecast's damage: consistent
    o.rule_dmg = 5;
    CHECK(Classify(o) == Cls::kLossFewer);      // fewer blockers yet LESS damage: a transfer loss signal
}

TEST_CASE("fcfid: no combat damage either way, and the line's text")
{
    // S11__MBurn__EE__00 round 3, EE (B) searching (EE-MBurn.md seq 31-34, F7): world 0's forecast of Burn attacked with
    // both Swiftspears into EE's empty board (`[duel-dev] round=3 by=B ... [burn=0 atk=2 perms=4]`): 2 damage, no block.
    Obs o;
    o.fc_atk = { 100025, 100026 };
    o.la_atk = { 100025, 100026 };
    o.fc_dmg = 2;
    o.rule_dmg = 2;
    o.la_dmg = 2;
    CHECK(Classify(o) == Cls::kSame);
    const std::string line = duel::fcfid::Line(o, 1, true, 11);
    CHECK(line.find("[fc-fid] k=1 main=1 cls=same") == 0);
    CHECK(line.find("fc_dmg=2 rule_dmg=2 la_dmg=2") != std::string::npos);
    CHECK(duel::fcfid::Line(F23(2), 1, true, 9).find("cls=LOSS ") != std::string::npos);
}

TEST_CASE("fcfid: the switch (default off; the test hook overrides it)")
{
    const int saved = duel::fcfid::ForceForTest();
    duel::fcfid::ForceForTest() = 1;
    CHECK(duel::fcfid::On());
    duel::fcfid::ForceForTest() = 0;
    CHECK_FALSE(duel::fcfid::On());
    duel::fcfid::ForceForTest() = saved;
}
