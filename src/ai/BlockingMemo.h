// A per-board memo of each creature's combat facts for the block rule, the block search and the hold-back
// (Blocking.cpp, duel/DuelChannel.cpp). Deliberately NOT in Blocking.h: core/SpellEffects.h includes that header, so a
// change there rebuilds every translation unit.
//
// WHY (duel speed, 2026-12-31). A perf profile of a control Stompy vs Merfolk duel put 61% of the deciding thread in the
// lookahead's notional opponent combat (duel::LookaheadOpponentCombat), and most of that in re-deriving the same static
// facts: ComputeLordBonus ~42% inclusive, CombatPowerOf 18%, LethalToughness 14%, CreatureHasDoubleStrike 7%. The block
// search's staging asks ctrlblock::IncomingDamage for up to kEnumerateStagePool declarations of ONE board, and each
// call recomputed every attacker's and blocker's power, toughness and keywords from the whole battlefield (a lord board
// walks the battlefield once per lord per query).
//
// WHAT. A FactMemoScope binds one GameState for the duration of a function that takes it as `const GameState&` and does
// not change it (RulePlan, RuleKills, the block searches, the hold-back). While it is the innermost scope, the facts
// below are computed once per creature of that state and read back afterwards:
//   CombatPowerOf, LethalToughness, CreatureHasDoubleStrike / FirstStrike / Deathtouch / Lifelink, ctrlblock::EvasionOf,
//   SurvivesCombatDeath, KillsByDamage, CantBlock, "unblockable outright" (Unblockable) and the block rule's ValueOf.
// Each is a pure function of (the state, the permanent): it reads the battlefield, both players' life and hands, the
// active player and the definitions, and no thread-local or global (audited 2026-12-31: every function in their call
// trees, by name). A creature is identified by its address inside the bound state's battlefield; a permanent outside
// it (a copy, another state's) is computed as before.
//
// INVALIDATION. A scope's memo lives exactly as long as the scope: it is created empty when the scope opens and dropped
// when it closes, so nothing survives into a later call or another board. The bound state cannot change while its scope
// is open: the scope is opened only inside a function that receives the state as const, and no code in the tree mutates
// a GameState through a const reference (there is no const_cast of a GameState, Permanent or Player on any path, and no
// mutable member). Every board change (a zone change, counters, damage, a pump, control, life) happens on a COPY (the
// search's probes, the clock projection's board) or after the scope closed; a copy has another address, so it misses.
// As a backstop a lookup also requires the bound battlefield's data pointer and size to be the ones the scope saw.
// Do NOT open a scope in a function that changes the state, or spans a change of it: ProjectCombat, for one, raises the
// defender's life by lifelink between attackers, and a later attacker's facts (Serra Ascendant's threshold, Master of
// Cruelties) must read the new life -- it opens none (its RulePlan call opens its own, closed before the loop).
//
// LEVER. MTG_CTRL_FACT_MEMO (DEFAULT ON; =0 = every fact computed at every query, the pre-memo code path). A sound
// identity fold (the same values, so the same play byte for byte), so it defaults ON (CLAUDE.md "COLLAPSE WASTED
// SEARCH"). MTG_CTRL_FACT_MEMO_VERIFY=1 (diagnostic, DEFAULT OFF) recomputes every memo hit and aborts on a mismatch:
// the check that a stale read would be caught on any game, not only the identity repros.
#pragma once

struct GameState;

namespace ctrlblock
{
class FactMemoScope
{
public:
    explicit FactMemoScope(const GameState& s);
    ~FactMemoScope();
    FactMemoScope(const FactMemoScope&) = delete;
    FactMemoScope& operator=(const FactMemoScope&) = delete;

private:
    bool pushed_ = false;
};

// Test hook (this thread only): -1 = the MTG_CTRL_FACT_MEMO default, 0 = off, 1 = on.
void SetFactMemoForTest(int mode);

// Diagnostics (this thread): memo hits, misses that computed and stored a fact, and scopes opened.
struct FactMemoCounts
{
    long long hits = 0;
    long long stores = 0;
    long long scopes = 0;
};
FactMemoCounts FactMemoCountsNow();
}  // namespace ctrlblock
