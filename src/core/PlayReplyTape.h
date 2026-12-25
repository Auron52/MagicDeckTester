#pragma once
#include "GameLogger.h"
#include "GameState.h"
#include "../cards/CardDatabase.h"
#include <any>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// HUMAN REPLIES ACROSS A REWOUND APPLY. The line payer (MTG_LINE_PAYER, TurnSolver.cpp ApplyPlanDirect) may abandon a
// half-applied plan and run it again from its entry with other mana payments. Under human play the abandoned attempt
// has already asked the player its mid-plan prompts, and the replies are spent (a --choices index is consumed), so the
// second attempt used to ask the same question again and take the NEXT reply for it.
//
// The tape records every reply given inside such an apply, with the question it answered. A rewind moves the read
// position back to where the apply began; the retried attempt is then answered from the tape as long as it asks the
// same questions in the same order. The first different question drops the rest of the tape and is put to the player.
//
// Recording happens in the choosers themselves (TapeReplies wraps an installed chooser), so no prompt site knows about
// it. Inert without a human chooser: every search / rollout scope nulls the choosers (RevealLogPause), so nothing is
// recorded there and autonomous play never reads it.
struct PlayReplyTape
{
    struct Entry { std::string question; std::any reply; };
    std::vector<Entry> entries;
    std::size_t        next  = 0;   // the entry the next prompt is compared with; == size: nothing left to re-use
    int                depth = 0;   // open PlayReplyScopes; 0 = not inside a restartable apply, nothing recorded
};
inline thread_local PlayReplyTape t_play_reply_tape;

// One restartable apply. Nested applies share the tape: an inner rewind goes back to the inner apply's own start only.
class PlayReplyScope
{
public:
    PlayReplyScope() : m_start(t_play_reply_tape.next) { ++t_play_reply_tape.depth; }
    ~PlayReplyScope()
    {
        PlayReplyTape& t = t_play_reply_tape;
        if (--t.depth == 0) { t.entries.clear(); t.next = 0; }
    }
    void Rewind() { t_play_reply_tape.next = m_start; }
    PlayReplyScope(const PlayReplyScope&) = delete;
    PlayReplyScope& operator=(const PlayReplyScope&) = delete;
private:
    std::size_t m_start;
};

// What identifies a question: the chooser and everything it was shown. The board itself counts only for choosers whose
// options are battlefield / hand INDICES (TapeReplies' `board`): there the same index must still name the same object.
// Tapped state is never part of it, since that is exactly what a retried payment changes.
namespace playreply
{
inline void AddKey(std::string& k, int v)                  { k += '|'; k += std::to_string(v); }
inline void AddKey(std::string& k, bool v)                 { k += v ? "|t" : "|f"; }
inline void AddKey(std::string& k, LookKind v)             { k += "|L"; k += std::to_string(static_cast<int>(v)); }
inline void AddKey(std::string& k, const std::string& v)   { k += '|'; k += v; }
inline void AddKey(std::string& k, const Card& v)          { k += '|'; k += v.m_name.str(); k += '#'; k += std::to_string(v.m_number); }
inline void AddKey(std::string& k, const CardDefinition& v) { AddKey(k, v.card); }
inline void AddKey(std::string& k, const ChosenTarget& v)  { AddKey(k, v.kind); AddKey(k, v.index); AddKey(k, v.amount); }
inline void AddKey(std::string& k, const MadnessChoice& v) { AddKey(k, v.label); AddKey(k, v.convoke_taps); }
inline void AddKey(std::string& k, const GameState& s)     { AddKey(k, s.turn_number); }
template <class T> void AddKey(std::string& k, const std::vector<T>& v)
{
    k += "|[";
    for (const T& e : v) { AddKey(k, e); }
    k += ']';
}
inline void AddBoardKey(std::string& k, const GameState& s)
{
    k += "|B";
    for (const Permanent& p : s.battlefield) { AddKey(k, p.card.m_number); AddKey(k, p.controller_index); }
    for (const auto& pl : s.players)
    {
        k += "|H";
        for (const Card& c : pl.hand) { AddKey(k, c.m_number); }
    }
}
}   // namespace playreply

// Make an installed chooser record its replies on the tape and answer a retried attempt from it. Call once, after the
// chooser is assigned; an unset chooser stays unset. `name` keeps two choosers of one signature apart.
template <class R, class... A>
void TapeReplies(std::function<R(const GameState&, A...)>& chooser, const char* name, bool board)
{
    if (!chooser) { return; }
    std::function<R(const GameState&, A...)> ask = std::move(chooser);
    chooser = [ask, name, board](const GameState& s, A... a) -> R
    {
        PlayReplyTape& t = t_play_reply_tape;
        if (t.depth == 0) { return ask(s, a...); }
        std::string q = name;
        playreply::AddKey(q, s);
        (playreply::AddKey(q, a), ...);
        if (board) { playreply::AddBoardKey(q, s); }
        if (t.next < t.entries.size())
        {
            if (t.entries[t.next].question == q) { return std::any_cast<R>(t.entries[t.next++].reply); }
            t.entries.resize(t.next);   // a different question: the abandoned attempt's later replies do not apply
        }
        R reply = ask(s, a...);
        t.entries.push_back(PlayReplyTape::Entry{ std::move(q), std::any(reply) });
        t.next = t.entries.size();
        return reply;
    };
}
