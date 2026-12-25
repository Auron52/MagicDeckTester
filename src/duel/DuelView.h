#pragma once
// THE HUMAN DUEL SIDE'S FRAME VIEWS (--claude-play --duel-opponent; main.cpp ClaudeDuelHuman; the play viewer's duel
// mode, tools/play/duel.js). Pure functions of the two REAL duel states, split out of main.cpp so the unit tests reach
// them (test/unit/test_duel_sweep_s3.cpp). Public information only: nothing here reads a hidden zone's contents.
//
// WHICH BLOCK THE VIEWER READS (duel sweep 8, 2026-12-23). A duel frame carries the opponent twice: `opponent` (the
// human state's projection of it, in the human state's card numbers: a projection is kProjBase + the opponent's own
// number, named "<name> (opp)") and `duel.opp` (the opponent's PUBLIC state in its own numbers). The viewer draws the
// opponent from `duel.opp` (duel.js oppView), and the battlefield from `opponent` only for a board-click target on the
// human's own turn, whose numbers are the projection's. Both are now current at every decision, and so is `me`:
//   * on the human's own half, the human's real state is current; `duel.opp` is the opponent's real state brought up
//     to date from it (IdleSideNow);
//   * on the opponent's half (a frame with `duel.opponent_turn`), the opponent's real state is current; `me` is the
//     human's real state brought up to date from it (IdleSideNow), and `opponent` is rebuilt from it (RefreshOpponentView);
//   * between halves, each real state is current for its own side; `opponent` is rebuilt from the opponent's.
// The human's HAND is the one field not brought forward: an instant the human cast in a window on the opponent's turn
// leaves its real hand when that turn ends (the window's owner operations). The viewer's own pick record covers it.
#include "DuelChannel.h"
#include "../core/GameState.h"
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace duelview
{
struct DuelPublicSnap
{
    int life = 0, poison = 0;
    std::size_t hand = 0, library = 0;
    std::vector<std::pair<int, std::string>> bf, gy, ex;   // (card number, name), the side's OWN cards only
    // Duel sweep 9: the HUMAN's own public part as the opponent's turn changes it (its life, its permanents by its own
    // card number). Unset (kNoMine) where a snapshot does not track it; then nothing about it is logged.
    static constexpr int kNoMine = -(1 << 30);
    int my_life = kNoMine;
    std::vector<std::pair<int, std::string>> my_bf;
    // Sweep 2 (MBurn flag 2: "planeswalker damage is unlogged"): each planeswalker's loyalty, (card number, loyalty) --
    // the side's own walkers in `loy`, the human's in `my_loy` (tracked with my_bf).
    std::vector<std::pair<int, int>> loy, my_loy;
};
// A projection's name is its owner's plus " (opp)" (duel::Snapshot); the human's frames name its own cards plainly.
inline std::string StripOppSuffix(std::string n)
{
    static const std::string kSuf = " (opp)";
    if (n.size() > kSuf.size() && n.compare(n.size() - kSuf.size(), kSuf.size(), kSuf) == 0) { n.resize(n.size() - kSuf.size()); }
    return n;
}
// Duel sweep 9: the human's public part as the ACTIVE opponent's real state sees it (player 1 there, projections) ...
inline void SnapMineFromActive(DuelPublicSnap& p, const GameState& act)
{
    p.my_life = act.players[1].life;
    p.my_bf.clear();
    p.my_loy.clear();
    for (const Permanent& q : act.battlefield)
    {
        if (q.controller_index == 1 && duel::IsProjection(q.card.m_number))
        {
            p.my_bf.emplace_back(duel::OwnerNumber(q.card.m_number), StripOppSuffix(q.card.m_name.str()));
            if (q.card.HasType(CardType::Planeswalker)) { p.my_loy.emplace_back(duel::OwnerNumber(q.card.m_number), q.loyalty); }
        }
    }
}
// ... and as its own real state holds it (player 0 there).
inline void SnapMineFromOwn(DuelPublicSnap& p, const GameState& own)
{
    p.my_life = own.players[0].life;
    p.my_bf.clear();
    p.my_loy.clear();
    for (const Permanent& q : own.battlefield)
    {
        if (q.controller_index != 0 || duel::IsProjection(q.card.m_number)) { continue; }
        p.my_bf.emplace_back(q.card.m_number, q.card.m_name.str());
        if (q.card.HasType(CardType::Planeswalker)) { p.my_loy.emplace_back(q.card.m_number, q.loyalty); }
    }
}
// DUEL SWEEP 8 (stale decision state). Each side's real state is current only while that side is the one acting: the
// active side's turn mutates its own state, where the other side is a set of projections, and the idle side's real
// state catches up when the half's messages are applied (DuelChannel.h). So a frame on the human's own turn read the
// opponent's REAL state stale (the life it had lost, creatures that had died, Wave counters spent), and a frame on the
// opponent's turn read the human's own state stale (life after a Bolt, a token the human had been given). This is the
// idle side's real state brought up to date, FOR DISPLAY, from the active side's view of it: `idle` and `act` are the
// two real states (player 0 = their own side in each), `given` the active side's projection baseline (null = treat every
// idle permanent as projected). Public parts only -- life, poison, which permanents are still there and where the rest
// went, tapped, damage, fade and loyalty counters, tokens the active side gave it -- so nothing hidden is read.
inline GameState IdleSideNow(const GameState& idle, const GameState& act, const duel::Given* given)
{
    GameState g = idle;
    g.players[0].life = act.players[1].life;
    g.players[0].poison_counters = act.players[1].poison_counters;
    auto projected = [given](int pn)
    {
        if (given == nullptr) { return true; }
        return std::any_of(given->perms.begin(), given->perms.end(), [pn](const std::pair<int, bool>& e) { return e.first == pn; });
    };
    auto has = [](const auto& zone, int num)
    { return std::any_of(zone.begin(), zone.end(), [num](const Card& c) { return c.m_number == num; }); };
    std::vector<Permanent> bf;
    bf.reserve(g.battlefield.size());
    for (Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0 || duel::IsProjection(p.card.m_number)) { bf.push_back(std::move(p)); continue; }
        const int pn = duel::kProjBase + p.card.m_number;
        const Permanent* q = nullptr;
        for (const Permanent& x : act.battlefield)
        { if (x.controller_index == 1 && x.card.m_number == pn) { q = &x; break; } }
        if (q != nullptr)
        {
            p.tapped = q->tapped;
            p.damage = q->damage;
            p.fade_counters = q->fade_counters;
            p.loyalty = q->loyalty;
            bf.push_back(std::move(p));
            continue;
        }
        if (!projected(pn)) { bf.push_back(std::move(p)); continue; }   // not the active side's to report
        if (p.is_token) { continue; }                                    // a token that left ceases to exist
        if (has(act.players[1].graveyard, pn))  { g.players[0].graveyard.push_back(p.card); }
        else if (has(act.exile, pn))            { g.exile.push_back(p.card); }
        else if (has(act.players[1].hand, pn))  { g.players[0].hand.push_back(p.card); }
        // else: put into its library (a tuck): no longer shown
    }
    // A token the active side created under this side's control (a GIFT: Terastodon's Elephant) is the active state's
    // controller-1 permanent with no projection number until the half's messages hand it over.
    for (const Permanent& x : act.battlefield)
    {
        if (x.controller_index != 1 || duel::IsProjection(x.card.m_number)) { continue; }
        Permanent t = x;
        t.controller_index = 0;
        t.owner_index = 0;
        bf.push_back(std::move(t));
    }
    g.battlefield = std::move(bf);
    return g;
}
// The human state's view of the opponent (its controller-1 projections, player 1's life), rebuilt from the opponent's
// real state as it stands: the human state's own projection of it is refreshed only when the human's half starts.
inline void RefreshOpponentView(GameState& g, const GameState& opp_real)
{
    if (opp_real.active_player_index != 0) { return; }   // Snapshot reads the side as its state's active player
    const duel::PublicView v = duel::Snapshot(opp_real);
    g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(),
                                       [](const Permanent& p) { return p.controller_index == 1; }),
                        g.battlefield.end());
    for (const duel::PubPerm& pp : v.perms) { g.battlefield.push_back(pp.perm); }
    g.players[1].life = v.life;
    g.players[1].poison_counters = v.poison;
}
inline DuelPublicSnap SnapPublic(const GameState& o)
{
    DuelPublicSnap p;
    p.life = o.players[0].life;
    p.poison = o.players[0].poison_counters;
    p.hand = o.players[0].hand.size();
    p.library = o.players[0].library.size();
    for (const Permanent& q : o.battlefield)
    {
        if (q.controller_index != 0 || q.card.m_number >= duel::kProjBase) { continue; }
        p.bf.emplace_back(q.card.m_number, q.card.m_name.str());
        if (q.card.HasType(CardType::Planeswalker)) { p.loy.emplace_back(q.card.m_number, q.loyalty); }
    }
    for (const Card& c : o.players[0].graveyard) { p.gy.emplace_back(c.m_number, c.m_name.str()); }
    for (const Card& c : o.exile) { if (c.m_number < duel::kProjBase) { p.ex.emplace_back(c.m_number, c.m_name.str()); } }
    return p;
}
inline bool HasNum(const std::vector<std::pair<int, std::string>>& v, int n)
{
    for (const auto& e : v) { if (e.first == n) { return true; } }
    return false;
}
// Loyalty changes of the walkers present in both snapshots, as "<prefix><name> loyalty a -> b" lines.
inline void LoyaltyDiff(const std::vector<std::pair<int, int>>& a, const std::vector<std::pair<int, int>>& b,
                        const std::vector<std::pair<int, std::string>>& names, const std::string& prefix,
                        std::vector<std::string>& out)
{
    for (const auto& e : b)
    {
        for (const auto& f : a)
        {
            if (f.first != e.first || f.second == e.second) { continue; }
            std::string name = "a planeswalker";
            for (const auto& n : names) { if (n.first == e.first) { name = n.second; break; } }
            out.push_back(prefix + name + " loyalty " + std::to_string(f.second) + " -> " + std::to_string(e.second));
        }
    }
}
// What changed in the opponent's public zones between two snapshots, as log lines (never a hidden card).
inline void PublicDiff(const DuelPublicSnap& a, const DuelPublicSnap& b, std::vector<std::string>& out)
{
    for (const auto& e : b.bf) { if (!HasNum(a.bf, e.first)) { out.push_back(e.second + " entered the battlefield"); } }
    for (const auto& e : a.bf)
    {
        if (HasNum(b.bf, e.first)) { continue; }
        const char* to = HasNum(b.gy, e.first) ? "the graveyard" : HasNum(b.ex, e.first) ? "exile" : "its hand or library";
        out.push_back(e.second + " left the battlefield (to " + to + ")");
    }
    for (const auto& e : b.gy)
    { if (!HasNum(a.gy, e.first) && !HasNum(a.bf, e.first)) { out.push_back(e.second + " was put into the graveyard"); } }
    for (const auto& e : b.ex)
    { if (!HasNum(a.ex, e.first) && !HasNum(a.bf, e.first)) { out.push_back(e.second + " was exiled"); } }
    if (a.life != b.life) { out.push_back("life " + std::to_string(a.life) + " -> " + std::to_string(b.life)); }
    if (a.poison != b.poison) { out.push_back("poison " + std::to_string(a.poison) + " -> " + std::to_string(b.poison)); }
    LoyaltyDiff(a.loy, b.loy, b.bf, "", out);
    // Duel sweep 9: what the opponent's turn did to the HUMAN's side (combat damage, an annihilator sacrifice, a
    // planeswalker attacked to death, a gifted token), when both snapshots track it.
    if (a.my_life == DuelPublicSnap::kNoMine || b.my_life == DuelPublicSnap::kNoMine) { return; }
    for (const auto& e : a.my_bf) { if (!HasNum(b.my_bf, e.first)) { out.push_back("your " + e.second + " left the battlefield"); } }
    for (const auto& e : b.my_bf)
    { if (!HasNum(a.my_bf, e.first)) { out.push_back(e.second + " entered the battlefield under your control"); } }
    if (a.my_life != b.my_life)
    { out.push_back("your life " + std::to_string(a.my_life) + " -> " + std::to_string(b.my_life)); }
    LoyaltyDiff(a.my_loy, b.my_loy, b.my_bf, "your ", out);
}
// Duel sweep 11: a label built in the OPPONENT's state names the human's own permanents as projections, "<name> (opp)";
// shown to the human, "(opp)" read as the opponent's. Say "(yours)" instead.
inline void RelabelOwnProjections(std::string& t)
{
    static const std::string kOpp = " (opp)", kYours = " (yours)";
    for (std::size_t at = t.find(kOpp); at != std::string::npos; at = t.find(kOpp, at + kYours.size()))
    { t.replace(at, kOpp.size(), kYours); }
}
}  // namespace duelview
