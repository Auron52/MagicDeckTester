W='/workspaces/MagicDeckTester/.claude/worktrees/duel'
def rep(path, old, new, cnt=1):
    p=W+'/'+path; s=open(p).read(); assert s.count(old)==cnt,(path,old,s.count(old)); open(p,'w').write(s.replace(old,new))
rep('src/core/DuelResponseHooks.h','''inline thread_local CycleRespFn t_cycle_response = nullptr;
}  // namespace duelhook''','''inline thread_local CycleRespFn t_cycle_response = nullptr;
// LAND TIE ORDER (manifest "land_free_first", tenth duel agent 2026-12-05; DEFAULT OFF pending the USER): the searched
// shock pay (t_land_life) enumerates ENTER TAPPED before PAY, for a shock played or fetched, so a line whose value ties
// keeps the 2 life. Both options stay searched (an order, not a prune); same land, so no colour differs. Set on the
// side's own thread for its own land search (TurnSolver's land-drop enumeration). Off: PAY first (the engine rule).
inline thread_local bool t_land_free_first = false;
}  // namespace duelhook''')
rep('src/ai/TurnSolver.cpp','#include "../core/WorkCounters.h"\n','#include "../core/WorkCounters.h"\n#include "../core/DuelResponseHooks.h"   // duelhook::t_land_free_first (the duel land tie order; false elsewhere)\n')
rep('src/ai/TurnSolver.cpp','''                    if (td != nullptr && FetchedShockPayPinned(state, *ld, *td))
                    {
                        add_for_land(ln, c, "", false, false, 1);
                        add_for_land(ln, c, "", false, false, 0);
                        continue;
                    }''','''                    if (td != nullptr && FetchedShockPayPinned(state, *ld, *td))
                    {
                        // duelhook::t_land_free_first: TAPPED first, so a tie keeps the life (an order only).
                        const int first = duelhook::t_land_free_first ? 0 : 1;
                        add_for_land(ln, c, "", false, false, first);
                        add_for_land(ln, c, "", false, false, 1 - first);
                        continue;
                    }''')
rep('src/ai/TurnSolver.cpp','''        if (ld != nullptr && !HumanPlayActive() && LandShockPayPinned(state, *ld))
        {
            add_for_land(ln, "", "", false, false, 1);
            add_for_land(ln, "", "", false, false, 0);
            continue;
        }''','''        if (ld != nullptr && !HumanPlayActive() && LandShockPayPinned(state, *ld))
        {
            // DUEL (duelhook::t_land_free_first): TAPPED first, so a tie keeps the life (an order only; false elsewhere).
            const int first = duelhook::t_land_free_first && duelhook::t_land_life ? 0 : 1;
            add_for_land(ln, "", "", false, false, first);
            add_for_land(ln, "", "", false, false, 1 - first);
            continue;
        }''')
rep('src/duel/DuelRunner.h','''    bool pitch_res = false;\n''','''    bool pitch_res = false;
    // LAND TIE ORDER (core/DuelResponseHooks.h t_land_free_first): with land_life, the searched shock pay enumerates
    // enter-tapped first. An order over searched options. DEFAULT OFF pending the USER; manifest "land_free_first": "on".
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
