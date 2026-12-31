#pragma once
// duel-prunes item 5: THE BUDGET-BIND RECORD's thread-local attribution (DIAGNOSTIC; nothing in play reads these).
// Kept out of HeuristicArm.h / SearchBudget.h on purpose: those are included by nearly every translation unit.
// Writers: duel/DuelRunner.cpp (InstallThreadSettings: the side; PlayForecast: the forecast scope) and
// duel/DuelChannel.cpp (SearchBlocks: a candidate pool a finite budget cut). Reader: TurnSolver.cpp BindLogScope.
namespace bindlog
{
inline thread_local const char* t_side_name = nullptr;   // the duel side this thread works for ("A" / "B")
inline thread_local int t_in_forecast = 0;                 // > 0 inside a development forecast game (PlayForecast)
inline thread_local unsigned long long t_pool = 0;         // candidate pools a finite budget cut (the block search)
}  // namespace bindlog
