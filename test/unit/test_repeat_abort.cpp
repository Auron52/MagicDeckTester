// MTG_REPEAT_ABORT_SKIP's per-turn abort memory (src/ai/RepeatAbortMemory.h; DEFAULT ON since USER 2026-12-27, a USER-owned lossy
// re-price). A decision root's pass k that aborted at a ceiling (no anytime rescue) makes a later decision of the same
// root kind, in the same turn and phase, not start pass k or deeper. These cases pin the rule's scope: it is per turn
// and phase, per root kind and deviation-sequence mode, it forgets on a new turn and on a game clear, and it never
// fires off the lever, off a real decision root, or at a null / unlimited budget (the inert-at-unlimited half of
// "a budget may re-price work, not make a line unfindable").
#include <doctest/doctest.h>

#include "ai/RepeatAbortMemory.h"

using repeatabort::Key;
using repeatabort::Memory;
using repeatabort::Skip;
using repeatabort::kFullSearch;
using repeatabort::kLookahead;

namespace
{
const SearchBudget kFinite(18000);   // the d5 b20 decision budget (20 virtual ms)
const SearchBudget kUnlimited(0);
}

TEST_CASE("repeat-abort: an aborted pass is skipped, with every deeper pass, by the next same-turn decision")
{
    Memory m;
    const Key t3{2047, 3, true};
    CHECK(m.SkipFrom(t3, kFullSearch, 1) == INT_MAX);   // nothing aborted yet: no restriction
    CHECK_FALSE(Skip(m, t3, kFullSearch, 1, 1, true, true, &kFinite));
    m.Note(t3, kFullSearch, 1, 2);
    CHECK_FALSE(Skip(m, t3, kFullSearch, 1, 1, true, true, &kFinite));   // a shallower pass still runs
    CHECK(Skip(m, t3, kFullSearch, 1, 2, true, true, &kFinite));
    CHECK(Skip(m, t3, kFullSearch, 1, 4, true, true, &kFinite));
    m.Note(t3, kFullSearch, 1, 3);                                        // a deeper abort never loosens it
    CHECK(m.SkipFrom(t3, kFullSearch, 1) == 2);
    m.Note(t3, kFullSearch, 1, 1);                                        // a shallower one tightens it
    CHECK(Skip(m, t3, kFullSearch, 1, 1, true, true, &kFinite));
}

TEST_CASE("repeat-abort: the memory is per turn and phase, per root kind and per mode")
{
    Memory m;
    const Key t3{2047, 3, true};
    m.Note(t3, kFullSearch, 1, 1);
    CHECK_FALSE(Skip(m, t3, kLookahead, 0, 1, true, true, &kFinite));      // the other root kind is separate
    CHECK_FALSE(Skip(m, t3, kFullSearch, 0, 1, true, true, &kFinite));     // ...and so is another mode
    CHECK_FALSE(Skip(m, Key{2047, 3, false}, kFullSearch, 1, 1, true, true, &kFinite));   // another phase
    CHECK_FALSE(Skip(m, Key{2048, 3, true}, kFullSearch, 1, 1, true, true, &kFinite));    // another game seed
    const Key t4{2047, 4, true};
    CHECK_FALSE(Skip(m, t4, kFullSearch, 1, 1, true, true, &kFinite));     // the next turn starts clean
    m.Note(t4, kLookahead, 0, 2);                                           // ...and a note there drops turn 3's
    CHECK_FALSE(Skip(m, t3, kFullSearch, 1, 1, true, true, &kFinite));
    CHECK(Skip(m, t4, kLookahead, 0, 2, true, true, &kFinite));
    m.Clear();                                                              // a new game forgets everything
    CHECK_FALSE(Skip(m, t4, kLookahead, 0, 2, true, true, &kFinite));
}

TEST_CASE("repeat-abort: never fires off the lever, off a real decision root, or without a finite budget")
{
    Memory m;
    const Key t3{3059, 3, true};
    m.Note(t3, kFullSearch, 1, 1);
    REQUIRE(Skip(m, t3, kFullSearch, 1, 1, true, true, &kFinite));
    CHECK_FALSE(Skip(m, t3, kFullSearch, 1, 1, false, true, &kFinite));    // lever off: the default
    CHECK_FALSE(Skip(m, t3, kFullSearch, 1, 1, true, false, &kFinite));    // a rollout / nested solve / trial game
    CHECK_FALSE(Skip(m, t3, kFullSearch, 1, 1, true, true, nullptr));
    CHECK_FALSE(Skip(m, t3, kFullSearch, 1, 1, true, true, &kUnlimited));  // inert at an unlimited budget
}

TEST_CASE("repeat-abort: out-of-range slots are ignored, not recorded")
{
    Memory m;
    const Key t3{1, 3, true};
    m.Note(t3, 7, 0, 1);
    m.Note(t3, kFullSearch, 9, 1);
    m.Note(t3, kFullSearch, 0, -1);
    CHECK(m.SkipFrom(t3, kFullSearch, 0) == INT_MAX);
    CHECK(m.SkipFrom(t3, 7, 0) == INT_MAX);
}

TEST_CASE("repeat-abort: the fallback heeds the full search's aborts, never at pass 0 or an unlimited budget")
{
    using repeatabort::SkipFallback;
    Memory m;
    const Key t3{2047, 3, true};
    CHECK_FALSE(SkipFallback(m, t3, 1, true, true, &kFinite));             // nothing aborted
    m.Note(t3, kFullSearch, 1, 2);
    CHECK_FALSE(SkipFallback(m, t3, 1, true, true, &kFinite));             // the pass that completed still runs
    CHECK(SkipFallback(m, t3, 2, true, true, &kFinite));
    CHECK(SkipFallback(m, t3, 3, true, true, &kFinite));
    CHECK_FALSE(SkipFallback(m, t3, 2, false, true, &kFinite));            // lever off
    CHECK_FALSE(SkipFallback(m, t3, 2, true, false, &kFinite));            // not a real decision root
    CHECK_FALSE(SkipFallback(m, t3, 2, true, true, &kUnlimited));          // inert at an unlimited budget
    CHECK_FALSE(SkipFallback(m, t3, 2, true, true, nullptr));
    CHECK_FALSE(SkipFallback(m, Key{2047, 4, true}, 2, true, true, &kFinite));   // another turn
    m.Note(t3, kLookahead, 0, 1);                                          // the fallback's own aborts still count
    CHECK(SkipFallback(m, t3, 1, true, true, &kFinite));
    CHECK_FALSE(SkipFallback(m, t3, 0, true, true, &kFinite));             // pass 0 always runs
}
