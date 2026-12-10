// THE BUILT-IN SOLVER LIST for the mana-solver spike (MTG_MANA_SHADOW=<name>; LineQuery.h).
//
// ONE LINE PER PROTOTYPE. A self-registering static object in a static library (mtg-core) is dropped by the linker
// when nothing references its object file, so registration is explicit here: declare the prototype's factory and
// add one RegisterSolver line. Prototype branches each add their own line; the lines do not interact.
#include "LineQuery.h"

namespace manasolve
{

std::unique_ptr<IPaySolver> MakeUnmodeledSolver();   // LineQuery.cpp: the registry's smoke solver

void RegisterBuiltinSolvers()
{
    RegisterSolver("unmodeled", &MakeUnmodeledSolver);
    // Prototypes register below, one line each, e.g.
    //   RegisterSolver("engine", &MakeEngineSolver);      // H6, the null prototype (EngineSolver.cpp)
    //   RegisterSolver("resource", &MakeResourceSolver);  // prototype A (ResourceSolver.cpp)
    //   RegisterSolver("replay", &MakeReplaySolver);      // prototype D (ReplaySolver.cpp)
}

}  // namespace manasolve
