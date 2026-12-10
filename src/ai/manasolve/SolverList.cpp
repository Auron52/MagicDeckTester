// THE BUILT-IN SOLVER LIST for the mana-solver spike (MTG_MANA_SHADOW=<name>; LineQuery.h).
//
// ONE LINE PER PROTOTYPE. A self-registering static object in a static library (mtg-core) is dropped by the linker
// when nothing references its object file, so registration is explicit here: declare the prototype's factory and
// add one RegisterSolver line. Prototype branches each add their own line; the lines do not interact.
#include "LineQuery.h"

namespace manasolve
{

std::unique_ptr<IPaySolver> MakeUnmodeledSolver();   // LineQuery.cpp: the registry's smoke solver
std::unique_ptr<IPaySolver> MakeEngineSolver();      // EngineSolver.cpp: H6, the null prototype (today's engine)
std::unique_ptr<IPaySolver> MakeResourceSolver();    // ResourceSolver.cpp: prototype A
std::unique_ptr<IPaySolver> MakeIdealResourceSolver(); // same-board diagnostic of the approved ideal order

void RegisterBuiltinSolvers()
{
    RegisterSolver("unmodeled", &MakeUnmodeledSolver);
    RegisterSolver("engine", &MakeEngineSolver);           // H6, the null prototype
    RegisterSolver("resource", &MakeResourceSolver);   // prototype A (ResourceSolver.cpp)
    RegisterSolver("resource-ideal", &MakeIdealResourceSolver);
    // Prototypes register below, one line each, e.g.
    //   RegisterSolver("resource", &MakeResourceSolver);  // prototype A (ResourceSolver.cpp)
    //   RegisterSolver("replay", &MakeReplaySolver);      // prototype D (ReplaySolver.cpp)
}

}  // namespace manasolve
