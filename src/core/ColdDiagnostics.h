#pragma once
// Force-included into every engine source (CMakeLists.txt). The engine's hot functions carry thousands of diagnostic
// prints behind default-off flags. Declaring the print calls COLD tells the compiler every branch that reaches one is
// unlikely, so it lays that code out away from the hot path. Layout only: no behaviour changes.
#if defined(__GNUC__) && defined(__cplusplus)
#include <cstdio>
#include <cstdlib>
extern "C"
{
extern int fprintf(FILE* __restrict, const char* __restrict, ...) __attribute__((cold));
extern int fputs(const char* __restrict, FILE* __restrict) __attribute__((cold));
extern char* getenv(const char*) noexcept __attribute__((cold));
}
#endif
