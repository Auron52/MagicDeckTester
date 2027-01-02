#pragma once
// THE HOLD HINTS (s11fix-vote item 3a; logs/duel/s11fix-vote.md). USER 2026-12-31: "Actually yeah, do nothing should
// usually lose out. The only cases where that is not the case is if we are holding things up to block the opponent,
// (i.e. counters) the cards played are genuinely useless or worse or we have consistent direction from futures that this
// is the right play." and "There are genuine times where you want to keep cards in hand so ideally we'll fit some of
// those into our hints to the engine, but this design can handle cases that we haven't foreseen."
//
// A hold hint is a REASON a strong player would end the phase with nothing more rather than make a play the K-world vote
// ties with the idle pass on worlds won. When one holds, the vote keeps its own order between the two (the idle pass may
// stay the pick); when none holds, the idle pass yields to the play (nck::IdleRival, MTG_NCK_IDLE_YIELDS) unless the worlds
// consistently favour the pass, and an undecided case can ask for more worlds instead (MTG_NCK_ADAPT_SUSPECT). The list
// is EXTENSIBLE: add a bit and its test below (a per-card fact belongs in duel_card_roles.json, read through duelroles).
// A hint is a reading of the side's OWN hand and the public board (the blind view), never of hidden cards.
//
// Seeded hints:
//   kInstantAnswer  the play spends mana and the hand holds an instant-speed answer (an instant or flash card whose
//                   duel role is counter / removal / burn / bounce / protection) it does not cast: mana held up for it.
//   kSweeper        the play adds a creature to a board that already pressures (own power x 2 >= the opponent's life)
//                   against an opponent whose decklist plays a creature sweeper (OpponentProfile::creature_sweepers).
//   kTrickWindow    the play casts an instant-speed pump / protection / flash card in a main phase: it has a window
//                   (combat, the opponent's turn) where it does more.
//   kVialWindow     the play hard-casts a creature Aether Vial could put (a Vial of ours with charge counters equal to
//                   its mana value): the Vial put has its own window (USER Vial ruling, set10 FIX-BRIEF item 7).
//   kLandfallBurn   the play casts a landfall-boosted burn spell (Searing Blaze) with no land drop made this turn and
//                   none in the plan, while a land is in hand: it is held for a landfall turn.
//   kLandfallHold   a LAND-ONLY play while the hand holds a landfall-boosted burn spell and this is the ONLY land in hand:
//                   the drop is kept for the Searing Blaze turn.
//   kCyclerConserve (MTG_NCK_CYCLER_CONSERVE, DEFAULT OFF; duel/CyclerConserve.h): the play cycles walk fuel (Street
//                   Wraith, Curator of Mysteries) with no cycle-draw replacer live: the card is held for a later walk.
// Any other LAND-ONLY play (a land drop, a fetch played or cracked, nothing cast) takes no hint: a land drop spends no
// mana and keeps every card that could be held.
#include <string_view>

#include "CyclerConserve.h"

#include "../TurnSolver.h"
#include "CardRoles.h"
#include "OpponentProfile.h"
#include "../../cards/CardDatabase.h"

namespace holdhint
{
enum : unsigned
{
    kInstantAnswer = 1u << 0,
    kSweeper = 1u << 1,
    kTrickWindow = 1u << 2,
    kVialWindow = 1u << 3,
    kLandfallBurn = 1u << 4,
    kLandfallHold = 1u << 5,
    kCyclerConserve = 1u << 6,
};
inline const char* Name(unsigned bit)
{
    switch (bit)
    {
    case kInstantAnswer: return "instant-answer";
    case kSweeper: return "sweeper";
    case kTrickWindow: return "trick-window";
    case kVialWindow: return "vial-window";
    case kLandfallBurn: return "landfall-burn";
    case kLandfallHold: return "landfall-hold";
    case kCyclerConserve: return "cycler-conserve";
    default: return "?";
    }
}
// Burn whose damage needs landfall (per-card facts; extend here or via duel_card_roles.json).
inline bool LandfallBoosted(std::string_view name) { return name == "Searing Blaze"; }

inline bool InstantSpeed(const CardDefinition& d) { return d.card.IsInstant() || d.card.HasKeyword(Keyword::Flash); }
inline bool AnswerRole(std::string_view name)
{
    const duelroles::CardRole* r = duelroles::Find(name);
    if (r == nullptr) { return false; }
    return r->Has(duelroles::kCounter) || r->Has(duelroles::kRemoval) || r->Has(duelroles::kBurn) || r->Has(duelroles::kBounce)
        || r->Has(duelroles::kProtection);
}
inline bool TrickRole(std::string_view name)
{
    const duelroles::CardRole* r = duelroles::Find(name);
    return r != nullptr && (r->pump != duelroles::Pump::None || r->Has(duelroles::kProtection));
}

// The hold hints (bitmask) that justify the idle pass over `play` on the side's view `s` (active player = the side).
inline unsigned ForBase(const GameState& s, const TurnSolver::Plan& play, const duelprov::OpponentProfile* opp);
inline unsigned For(const GameState& s, const TurnSolver::Plan& play, const duelprov::OpponentProfile* opp)
{
    const unsigned cyc = (cycconserve::On() && cycconserve::HasConservableCycle(play, s)) ? kCyclerConserve : 0u;
    return ForBase(s, play, opp) | cyc;
}
inline unsigned ForBase(const GameState& s, const TurnSolver::Plan& play, const duelprov::OpponentProfile* opp)
{
    const CardDatabase& db = CardDatabase::Instance();
    const int me = s.active_player_index;
    const Player& ap = s.players[static_cast<std::size_t>(me)];
    const Player& op = s.players[static_cast<std::size_t>(1 - me)];
    std::vector<const CardDefinition*> casts;
    for (const Action& a : play.actions)
    {
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        const CardDefinition* d = db.Lookup(a.card_name);
        if (d != nullptr) { casts.push_back(d); }
    }
    if (casts.empty())   // land-only (or activation-only) plays: only the landfall hold
    {
        if (!(play.land_decided && !play.land_to_play.empty())) { return 0; }
        int lands = 0;
        bool blaze = false;
        for (const Card& c : ap.hand)
        {
            const CardDefinition* hd = db.LookupCached(c);
            if (hd == nullptr) { continue; }
            lands += hd->card.IsLand() ? 1 : 0;
            blaze = blaze || LandfallBoosted(hd->card.m_name.str());
        }
        return (blaze && lands == 1) ? kLandfallHold : 0u;
    }
    unsigned h = 0;
    bool spends = false, adds_creature = false;
    for (const CardDefinition* d : casts)
    {
        spends = spends || d->card.m_mana_cost.ManaValue() > 0;
        adds_creature = adds_creature || d->card.IsCreature();
        if (InstantSpeed(*d) && TrickRole(d->card.m_name.str())) { h |= kTrickWindow; }
        if (d->card.IsCreature() && InstantSpeed(*d)) { h |= kTrickWindow; }
        if (LandfallBoosted(d->card.m_name.str()) && ap.lands_played_this_turn == 0
            && !(play.land_decided && !play.land_to_play.empty()))
        {
            for (const Card& c : ap.hand)
            {
                const CardDefinition* hd = db.LookupCached(c);
                if (hd != nullptr && hd->card.IsLand()) { h |= kLandfallBurn; break; }
            }
        }
        if (d->card.IsCreature())
        {
            for (const Permanent& p : s.battlefield)
            {
                if (p.controller_index == me && p.card.m_name == "Aether Vial"
                    && p.charge_counters == d->card.m_mana_cost.ManaValue())
                { h |= kVialWindow; break; }
            }
        }
    }
    if (spends)
    {
        // an instant-speed answer the play does not cast (one copy cast, another held, still counts as held)
        std::vector<std::string_view> cast_names;
        for (const CardDefinition* d : casts) { cast_names.push_back(d->card.m_name.str()); }
        for (const Card& c : ap.hand)
        {
            const CardDefinition* hd = db.LookupCached(c);
            if (hd == nullptr || hd->card.IsLand() || !InstantSpeed(*hd) || !AnswerRole(hd->card.m_name.str())) { continue; }
            bool used = false;
            for (std::size_t i = 0; i < cast_names.size(); ++i)
            { if (cast_names[i] == hd->card.m_name.str()) { cast_names.erase(cast_names.begin() + static_cast<std::ptrdiff_t>(i)); used = true; break; } }
            if (!used) { h |= kInstantAnswer; break; }
        }
    }
    if (adds_creature && opp != nullptr && opp->creature_sweepers > 0)
    {
        int power = 0;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == me && p.card.IsCreature()) { power += std::max(0, p.EffectivePower()); } }
        if (power * 2 >= op.life) { h |= kSweeper; }
    }
    return h;
}
}   // namespace holdhint
