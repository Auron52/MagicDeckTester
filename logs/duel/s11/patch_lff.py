# land_free_first through the PROVIDER ordering hook (eleventh duel agent 2026-12-05; replaces s10/patch_free_first.py,
# which put the order in TurnSolver.cpp). The engine only asks the provider for the order of the two searched options.
W='/workspaces/MagicDeckTester/.claude/worktrees/duel'
def rep(path, old, new, cnt=1):
    p=W+'/'+path; s=open(p).read(); assert s.count(old)==cnt,(path,old,s.count(old)); open(p,'w').write(s.replace(old,new))
rep('src/core/DuelHooks.h','''inline thread_local bool t_vexing_defender = false;
}  // namespace duelhook''','''inline thread_local bool t_vexing_defender = false;
// LAND TIE ORDER (manifest "land_free_first", duel agents 10/11 2026-12-05; DEFAULT OFF pending the USER). Read ONLY by
// DecisionProvider::ShockPayPinOrder (a provider ORDER over the two searched shock-pay options): TAPPED before PAY, so a
// line whose value ties keeps the 2 life. Set on a duel side's own thread with t_land_life; false everywhere else.
inline thread_local bool t_land_free_first = false;
}  // namespace duelhook''')
rep('src/ai/DecisionProvider.h','#include "../core/LandAbilityLoss.h"   // Blood Sun: LandNonManaAbilitiesSuppressed\n',
'#include "../core/LandAbilityLoss.h"   // Blood Sun: LandNonManaAbilitiesSuppressed\n#include "../core/DuelHooks.h"   // duelhook::t_land_free_first (ShockPayPinOrder; false outside a duel side)\n')
rep('src/ai/DecisionProvider.h','''    virtual bool PlanListFilterBeforeAxes(const GameState&) const { return false; }
};''','''    virtual bool PlanListFilterBeforeAxes(const GameState&) const { return false; }

    // ShockPayPinOrder -- the ORDER in which a searched shock pay's two land options are enumerated (LandShockPayPinned
    // on a hand drop, FetchedShockPayPinned on a fetched shock; pin 1 = pay, enter untapped; 0 = enter tapped). Both
    // are ALWAYS searched (ShockPayPinEnumOrder in SpellEffects.h falls back to {1, 0} on anything but a permutation):
    // an order, never a prune; it decides only which of two TIED lines the search keeps. Default: PAY first (the engine
    // rule's answer), except on a duel side whose manifest set "land_free_first" (duelhook::t_land_free_first, DEFAULT
    // OFF pending the USER): TAPPED first, so a tie keeps the life (USER 2026-12-04 ruling 2d).
    virtual std::array<int, 2> ShockPayPinOrder(const GameState& /*s*/, int /*controller*/) const
    { return duelhook::t_land_free_first ? std::array<int, 2>{ 0, 1 } : std::array<int, 2>{ 1, 0 }; }
};''')
rep('src/core/SpellEffects.h','''// A FETCHED shock land's searched pay (duel only''','''// The enumeration order of a searched shock pay's two options: the provider's ShockPayPinOrder (an ORDER only); anything
// but a permutation of {1, 0} falls back to the engine order, PAY first. Both options are enumerated either way.
inline std::array<int, 2> ShockPayPinEnumOrder(const GameState& state)
{
    const std::array<int, 2> o = ResolveProvider(state).ShockPayPinOrder(state, state.active_player_index);
    if ((o[0] == 0 && o[1] == 1) || (o[0] == 1 && o[1] == 0)) { return o; }
    return std::array<int, 2>{ 1, 0 };
}
// A FETCHED shock land's searched pay (duel only''')
rep('src/ai/TurnSolver.cpp','''                    if (td != nullptr && FetchedShockPayPinned(state, *ld, *td))
                    {
                        add_for_land(ln, c, "", false, false, 1);
                        add_for_land(ln, c, "", false, false, 0);
                        continue;
                    }''','''                    if (td != nullptr && FetchedShockPayPinned(state, *ld, *td))
                    {
                        // Both pins, in the provider's order (ShockPayPinOrder: an order, never a prune).
                        for (int pin : ShockPayPinEnumOrder(state)) { add_for_land(ln, c, "", false, false, pin); }
                        continue;
                    }''')
rep('src/ai/TurnSolver.cpp','''        if (ld != nullptr && !HumanPlayActive() && LandShockPayPinned(state, *ld))
        {
            add_for_land(ln, "", "", false, false, 1);
            add_for_land(ln, "", "", false, false, 0);
            continue;
        }''','''        if (ld != nullptr && !HumanPlayActive() && LandShockPayPinned(state, *ld))
        {
            // Both pins, in the provider's order (ShockPayPinOrder: an order, never a prune; PAY first by default).
            for (int pin : ShockPayPinEnumOrder(state)) { add_for_land(ln, "", "", false, false, pin); }
            continue;
        }''')
rep('src/duel/DuelRunner.h','''    bool pitch_res = false;\n''','''    bool pitch_res = false;
    // LAND TIE ORDER (core/DuelHooks.h t_land_free_first, read by DecisionProvider::ShockPayPinOrder): with land_life,
    // the searched shock pay enumerates enter-tapped first. An order over searched options. DEFAULT OFF pending the
    // USER; manifest "land_free_first": "on".
    bool land_free_first = false;\n''')
rep('src/runner/BatchRunner.cpp','        bool             a_pitch_res = false, b_pitch_res = false;     // "pitch_res" / "a_" / "b_" (default off)\n',
'        bool             a_pitch_res = false, b_pitch_res = false;     // "pitch_res" / "a_" / "b_" (default off)\n        bool             a_land_free_first = false, b_land_free_first = false;   // "land_free_first" (default off)\n')
rep('src/runner/BatchRunner.cpp','        two("pitch_res", "on", "off", "off", ds.a_pitch_res, ds.b_pitch_res);\n',
'        two("pitch_res", "on", "off", "off", ds.a_pitch_res, ds.b_pitch_res);\n        two("land_free_first", "on", "off", "off", ds.a_land_free_first, ds.b_land_free_first);\n')
rep('src/runner/BatchRunner.cpp','                    dc.a.pitch_res = ds.a_pitch_res;\n','                    dc.a.pitch_res = ds.a_pitch_res;\n                    dc.a.land_free_first = ds.a_land_free_first;\n')
rep('src/runner/BatchRunner.cpp','                    dc.b.pitch_res = ds.b_pitch_res;\n','                    dc.b.pitch_res = ds.b_pitch_res;\n                    dc.b.land_free_first = ds.b_land_free_first;\n')
rep('src/duel/DuelRunner.cpp','            duelhook::t_land_life = c.land_life;\n','            duelhook::t_land_life = c.land_life;\n            duelhook::t_land_free_first = c.land_free_first;\n')
rep('src/duel/DuelRunner.cpp','            duelhook::t_land_life = false;\n','            duelhook::t_land_life = false;\n            duelhook::t_land_free_first = false;\n')
print('ok')
