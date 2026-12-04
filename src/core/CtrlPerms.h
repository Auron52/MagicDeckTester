#pragma once
// CONTROL-MODE PERMANENTS AS OBJECTS (control-mode v5 Q5, USER default 2026-12-04: "Artifact/enchantment removal never
// targets EE's enchantments -> Model it ... Target choice: the permanent the removal's owner would value most (EE's
// highest-value enchantment; ties by mana value)."). The control replay (core/ControlInject.h) puts the passive
// opponent's enchantments onto the goldfisher's battlefield as `perm` (non-creature) and `body` (Opalescence-animated)
// objects; the readers here are what the ENGINE and the PROVIDERS consult. Everything is inert at ctrl_perms == 0 /
// ctrl_zt == 0, i.e. in every game whose batch job carries no ctrl_inject (harness doc section 13).
#include "GameState.h"

namespace ctrlperm
{
// The harness has put at least one of our permanents onto the battlefield (a `perm` or a `body`).
inline bool Active(const GameState& s) { return s.ctrl_perms != 0; }

inline bool OnBattlefield(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

// The harness's value tier of a permanent (0 = unlisted).
inline int Tier(const GameState& s, int number)
{
    for (int i = 0; i < s.ctrl_val_n && i < 6; ++i)
    { if (s.ctrl_val_num[i] == number) { return s.ctrl_val_tier[i]; } }
    return 0;
}

// What the goldfisher (the removal's owner) gains by removing this opponent permanent, larger = better: the harness
// tier first (the lock / loop pieces that hurt it most, then a live Wave or an "until it leaves" exile source, then
// the Grove shielding the others), then mana value (an Opalescence body's P/T is its mana value, so a bigger blocker
// ranks higher). Equal values keep the caller's order.
inline long long Value(const GameState& s, const Permanent& q)
{
    const int mv = q.card.m_mana_cost.ManaValue();
    return (static_cast<long long>(Tier(s, q.card.m_number)) << 20) + static_cast<long long>(mv < 0 ? 0 : mv);
}

// The `zero_toughness` lock's source permanents are all still on the battlefield (a lock without listed sources --
// every schedule written before Q5 -- always holds).
inline bool ZtSourcesPresent(const GameState& s)
{
    for (int n : s.ctrl_zt_src) { if (n != 0 && !OnBattlefield(s, n)) { return false; } }
    return true;
}

// The opponent of `controller` controls an artifact or enchantment `controller` can target (no hexproof / shroud: a
// control replay writes Sterling Grove's shroud as hexproof). False whenever !Active() (every goldfish game).
inline bool OppHasArtEnchTarget(const GameState& s, int controller)
{
    if (!Active(s)) { return false; }
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == controller) { continue; }
        if (!(q.card.HasType(CardType::Artifact) || q.card.IsEnchantment())) { continue; }
        if (q.HasKeyword(Keyword::Hexproof) || q.card.HasKeyword(Keyword::Hexproof)) { continue; }
        return true;
    }
    return false;
}

// The index into `legal` (battlefield indices) of the opponent permanent `controller` values removing most, or -1 when
// none of them is the opponent's. Only meaningful while Active().
inline int BestOpponentTarget(const GameState& s, int controller, const std::vector<int>& legal)
{
    int best = -1;
    long long best_v = 0;
    for (int k = 0; k < static_cast<int>(legal.size()); ++k)
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(k)])];
        if (q.controller_index == controller) { continue; }
        const long long v = Value(s, q);
        if (best < 0 || v > best_v) { best = k; best_v = v; }
    }
    return best;
}
}  // namespace ctrlperm
