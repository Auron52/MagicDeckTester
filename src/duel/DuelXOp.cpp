// W3-R45 / R4: window_x_op (see DuelXOp.h).
#include "DuelXOp.h"

#include "DuelWire.h"
#include "../core/DuelHooks.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"   // TrickDraw (the draw the in-process real path makes)

#include <algorithm>
#include <cstddef>

namespace duel
{
namespace xop
{
const char* KindName(Op::Kind k)
{
    switch (k)
    {
        case Op::Kind::Draw: return "draw";
        case Op::Kind::LibTop: return "lib_top";
        case Op::Kind::LibBottom: return "lib_bottom";
        case Op::Kind::Mill: return "mill";
    }
    return "?";
}

json OpToJson(const Op& o)
{
    json j;
    j["op"] = KindName(o.kind);
    if (o.kind == Op::Kind::Draw || o.kind == Op::Kind::Mill) { j["n"] = o.n; }
    else { j["card"] = wire::CardToJson(o.card); }
    return j;
}

Op OpFromJson(const json& j)
{
    Op o;
    const std::string k = j.at("op").get<std::string>();
    if (k == "draw")
    {
        o.kind = Op::Kind::Draw;
        o.n = j.at("n").get<int>();
        if (o.n < 0) { throw wire::ProtocolGap("window_x_op: a negative draw"); }
    }
    else if (k == "mill")   // W3-X
    {
        o.kind = Op::Kind::Mill;
        o.n = j.at("n").get<int>();
        if (o.n < 0) { throw wire::ProtocolGap("window_x_op: a negative mill"); }
    }
    else if (k == "lib_top" || k == "lib_bottom")
    {
        o.kind = k == "lib_top" ? Op::Kind::LibTop : Op::Kind::LibBottom;
        o.card = wire::CardFromJson(j.at("card"));
    }
    else { throw wire::ProtocolGap("window_x_op: unknown op '" + k + "'"); }
    return o;
}

std::vector<int> LibNums(const GameState& g)
{
    const Player& p = g.players[0];
    std::vector<int> out;
    out.reserve(p.library.size());
    for (std::size_t i = 0; i < p.library.size(); ++i) { out.push_back(p.library.RawAt(i).m_number); }
    return out;
}

std::vector<int> HandNums(const GameState& g)
{
    std::vector<int> out;
    for (const Card& c : g.players[0].hand) { out.push_back(c.m_number); }
    return out;
}

bool Classify(const std::vector<int>& lib0, const std::vector<int>& hand0, const GameState& now, std::vector<Op>& out,
              std::vector<int>& sampled_draw)
{
    out.clear();
    sampled_draw.clear();
    const std::vector<int> lib1 = LibNums(now);
    if (lib1 == lib0) { return true; }
    const Player& p = now.players[0];
    auto in = [](const std::vector<int>& v, int n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    // (1) A DRAW of k: lib1 is lib0 without its top k, and those k cards are now in the hand (they were not before).
    if (lib1.size() < lib0.size())
    {
        const std::size_t k = lib0.size() - lib1.size();
        if (std::equal(lib1.begin(), lib1.end(), lib0.begin() + static_cast<std::ptrdiff_t>(k)))
        {
            // W3-X: (1b) a MILL of k -- every one of the top k cards is now in the graveyard (none in the hand).
            const bool all_gy = [&]
            {
                for (std::size_t i = 0; i < k; ++i)
                {
                    const int c = lib0[i];
                    if (std::none_of(p.graveyard.begin(), p.graveyard.end(), [c](const Card& g) { return g.m_number == c; })
                        || std::any_of(p.hand.begin(), p.hand.end(), [c](const Card& h) { return h.m_number == c; }))
                    { return false; }
                }
                return true;
            }();
            if (all_gy)
            {
                for (std::size_t i = 0; i < k; ++i) { sampled_draw.push_back(lib0[i]); }
                Op o;
                o.kind = Op::Kind::Mill;
                o.n = static_cast<int>(k);
                out.push_back(std::move(o));
                return true;
            }
            for (std::size_t i = 0; i < k; ++i)
            {
                const int c = lib0[i];
                const bool to_hand = std::any_of(p.hand.begin(), p.hand.end(), [c](const Card& h) { return h.m_number == c; });
                if (!to_hand || in(hand0, c)) { return false; }   // milled / exiled from the top: not a draw
                sampled_draw.push_back(c);
            }
            Op o;
            o.kind = Op::Kind::Draw;
            o.n = static_cast<int>(k);
            out.push_back(std::move(o));
            return true;
        }
        return false;
    }
    // (2) Cards PUT ON TOP: lib1 = [c_m .. c_1] + lib0, none of them from lib0 (a card from outside the library: the
    // stack, the casting zone, the hand). Sent bottom-most first, so the real library ends in the same order.
    // (3) Cards PUT ON THE BOTTOM: lib1 = lib0 + [d_1 .. d_m].
    if (lib1.size() > lib0.size())
    {
        const std::size_t m = lib1.size() - lib0.size();
        const bool top = std::equal(lib0.begin(), lib0.end(), lib1.begin() + static_cast<std::ptrdiff_t>(m));
        const bool bottom = !top && std::equal(lib0.begin(), lib0.end(), lib1.begin());
        if (!top && !bottom) { return false; }
        for (std::size_t i = 0; i < m; ++i)
        {
            const std::size_t at = top ? (m - 1 - i) : (lib0.size() + i);
            if (in(lib0, lib1[at])) { return false; }
            Op o;
            o.kind = top ? Op::Kind::LibTop : Op::Kind::LibBottom;
            o.card = p.library.RawAt(at);
            out.push_back(std::move(o));
        }
        return true;
    }
    return false;   // same size, different order or content: a reorder / swap (not an op shape)
}

std::vector<Card> ApplyReal(GameState& g, const Op& o)
{
    Player& p = g.players[0];
    std::vector<Card> drawn;
    switch (o.kind)
    {
        case Op::Kind::Draw:
        {
            // W3 review: the SAME draw the in-process real path makes (the option's TrickDraw on X's real state):
            // cards_drawn_this_turn, a deck-out's player_lost_on_draw, the actual-draw observer (nc), the draw sinks and
            // the reveal log all run here, in X's own process. A raw DrawTop left them out (split != in-process).
            std::vector<int> before;
            for (const Card& h : p.hand) { before.push_back(h.m_number); }
            TrickDraw(g, 0, o.n);
            for (const Card& h : p.hand)
            {
                const auto it = std::find(before.begin(), before.end(), h.m_number);
                if (it != before.end()) { before.erase(it); continue; }
                drawn.push_back(h);
            }
            break;
        }
        case Op::Kind::Mill:
        {
            // W3-X: the SAME mill the in-process real path makes (the option's MillPlayerLibrary on X's real state), so
            // its watchers run here, in X's own process; the cards milled are the reply's "drawn".
            const std::size_t before = p.graveyard.size();
            (void)MillPlayerLibrary(g, 0, o.n);
            for (std::size_t i = before; i < p.graveyard.size(); ++i) { drawn.push_back(p.graveyard[i]); }
            break;
        }
        case Op::Kind::LibTop:
        {
            Card c = o.card;
            if (duelhook::t_track_public) { c.m_public_known = true; }
            p.library.insert(p.library.begin(), std::move(c));
            break;
        }
        case Op::Kind::LibBottom:
        {
            Card c = o.card;
            if (duelhook::t_track_public) { c.m_public_known = true; }
            p.library.push_back(std::move(c));
            break;
        }
    }
    return drawn;
}

json ReplyToJson(const std::vector<Card>& drawn, const std::vector<Card>& hand)
{
    json d = json::array(), h = json::array();
    for (const Card& c : drawn) { d.push_back(wire::CardToJson(c)); }
    for (const Card& c : hand) { h.push_back(wire::CardToJson(c)); }
    return json{ { "drawn", std::move(d) }, { "hand", std::move(h) } };
}

void ExemptMirrored(GameState& pre, const GameState& post)
{
    pre.players[0].library = post.players[0].library;
    pre.players[0].cards_drawn_this_turn = post.players[0].cards_drawn_this_turn;
    pre.players[0].first_draw_card_number_this_turn = post.players[0].first_draw_card_number_this_turn;
    pre.players[0].pending_miracle_card_number = post.players[0].pending_miracle_card_number;
    pre.player_lost_on_draw = post.player_lost_on_draw;
}

int ApplyDrawToScratch(GameState& g, const std::vector<int>& sampled, const std::vector<Card>& drawn)
{
    Player& p = g.players[0];
    int miss = 0;
    for (std::size_t i = 0; i < sampled.size(); ++i)
    {
        const auto hs = std::find_if(p.hand.begin(), p.hand.end(), [&](const Card& c) { return c.m_number == sampled[i]; });
        if (hs == p.hand.end()) { continue; }
        if (i >= drawn.size())
        {
            // The real library ran out first (cannot happen with an exact-size projection): the sampled card goes back.
            Card back = *hs;
            p.hand.erase(hs);
            p.library.insert(p.library.begin(), std::move(back));
            continue;
        }
        const Card& real = drawn[i];
        if (real.m_number == sampled[i]) { continue; }   // the sample was right
        Card stand_in = *hs;
        *hs = real;
        // The real card was somewhere in the scratch's sampled pool: take it out of the library and put the stand-in in
        // its place (the pool stays a permutation of X's hidden cards). Not in the library: a pool miss.
        bool found = false;
        for (std::size_t k = 0; k < p.library.size(); ++k)
        {
            if (p.library.RawAt(k).m_number != real.m_number) { continue; }
            p.library.RawAt(k) = std::move(stand_in);
            found = true;
            break;
        }
        if (!found) { ++miss; }
        if (p.first_draw_card_number_this_turn == sampled[i]) { p.first_draw_card_number_this_turn = real.m_number; }
        if (p.pending_miracle_card_number == sampled[i]) { p.pending_miracle_card_number = real.m_number; }
    }
    return miss;
}
// W3-X (DuelXOp.h): the sampled milled cards in the scratch's graveyard become the real ones.
int ApplyMillToScratch(GameState& g, const std::vector<int>& sampled, const std::vector<Card>& milled)
{
    Player& p = g.players[0];
    int miss = 0;
    for (std::size_t i = 0; i < sampled.size() && i < milled.size(); ++i)
    {
        const Card& real = milled[i];
        if (real.m_number == sampled[i]) { continue; }   // the sample was right
        const auto gs = std::find_if(p.graveyard.begin(), p.graveyard.end(), [&](const Card& c) { return c.m_number == sampled[i]; });
        if (gs == p.graveyard.end()) { continue; }
        Card stand_in = *gs;
        *gs = real;
        bool found = false;
        for (std::size_t k = 0; k < p.library.size(); ++k)
        {
            if (p.library.RawAt(k).m_number != real.m_number) { continue; }
            p.library.RawAt(k) = std::move(stand_in);
            found = true;
            break;
        }
        if (!found) { ++miss; }
    }
    return miss;
}
}  // namespace xop
}  // namespace duel
