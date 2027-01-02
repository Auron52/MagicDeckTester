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
#include "../LifeTwin.h"
#include "../../core/EnvFlags.h"
#include "../../core/ManaPool.h"
#include "CardRoles.h"
#include "OpponentProfile.h"
#include "../../cards/CardDatabase.h"

// The public payment's availability read (ManaPayment.cpp; the declaration core/Ward.h and core/SpellEffects.h carry,
// repeated exactly -- no default argument -- since ManaPayment.h cannot be included from here).
ManaPool AvailableManaPool(const GameState& state, const Permanent* skip);

namespace holdhint
{
// s12fix-deck3 item 2 (set 11 FIX-QUEUE #40; logs/duel/s12fix-deck3.md). kInstantAnswer means "mana held up for it", and
// mana that cannot pay the answer is not holding it up: ctl__EE__Stompy__01 r2 seq 14, Enchanted Evening with 3 mana
// (Forest + Utopia Sprawl + the land drop) kept Force of Vigor ({2}{G}{G}: 4 mana, free only off-turn by its pitch) in hand,
// and the hint marked every Enchantress's Presence play "holding up an answer", so the idle yield kept the land-only pass.
// With the lever on (MTG_HOLDHINT_ANSWER_PAYABLE, DEFAULT ON -- the hint's own definition; =0 restores the old read) an
// instant-speed answer counts only when its mana cost fits the side's mana this turn (the untapped sources' production,
// AvailableManaPool, plus one for a land drop still open with a land in hand) and it has no pitch alternative cost
// (pitch_alt_cost_color: Force of Will is free with or without held mana). Read on every call (a unit test sets it).
inline bool AnswerPayableOn() { return EnvOn("MTG_HOLDHINT_ANSWER_PAYABLE", true); }
// The side's mana this turn as the hint reads it (above).
inline int TurnMana(const GameState& s)
{
    const int me = s.active_player_index;
    const Player& ap = s.players[static_cast<std::size_t>(me)];
    int m = AvailableManaPool(s, nullptr).Total();
    if (ap.lands_played_this_turn == 0)
    {
        for (const Card& c : ap.hand)
        {
            const CardDefinition* hd = CardDatabase::Instance().LookupCached(c);
            if (hd != nullptr && hd->card.IsLand()) { ++m; break; }
        }
    }
    return m;
}
// Can mana held this turn be what casts `d` (an instant-speed answer in hand)? `mana` = TurnMana.
inline bool HeldManaCasts(const CardDefinition& d, int mana)
{
    if (!d.params.pitch_alt_cost_color.empty()) { return false; }   // a pitch spell needs no held mana
    return d.card.m_mana_cost.ManaValue() <= mana;
}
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

// s12fix-deck3 item 2 (set 11 FIX-QUEUE #40). THE LAND-ONLY YIELD ADMITS A CHEAPER LIFE TWIN. When the vote's pick is a
// LAND-ONLY plan, its rivals must make the SAME land decision and something more (nck::ExtendsLandOnly). A rival that also
// pays life for that land (a fetch cracked) carries the life twin's "life spent for nothing" bit whenever the SAME plays on a
// cheaper mana base are a candidate (lifetwin::TwinWasteBits), and that bit makes it "useless or worse" for the yield --
// while the cheaper twin itself drops a different land, so ExtendsLandOnly refuses it. Together the two USER-ruled rules
// left the land-only pass standing against both: ctl__EE__Stompy__01 r2 seq 14 (int13k-f shape), pick {land=Wooded
// Foothills} (2/8 worlds), rivals {Foothills, crack, Enchantress's Presence} (2/8, the twin bit) and {Forest + Presence}
// (2/8, another land). A life twin differs from its pricier twin only in the mana base (LifeTwin.h), so the land it drops
// is not a different decision: with the lever on, a candidate that is a STRICTLY CHEAPER life twin of a rival that
// extends the land-only lead extends it too. ORDER among equal-wins candidates only (IdleRival's other tests all still
// apply). MTG_NCK_IDLE_TWIN_EXTENDS, DEFAULT ON (the two USER rulings' joint intent: "do nothing should usually lose out"
// and "the damage should be taken exactly when we need to take it"); =0 restores ExtendsLandOnly alone. Read per call.
inline bool IdleTwinExtendsOn() { return EnvOn("MTG_NCK_IDLE_TWIN_EXTENDS", true); }
// `ext[c]` (ExtendsLandOnly per candidate) widened in place by the rule above; `rc[c]` = candidate c's twin record (same
// indexing). Returns how many candidates it admitted. No-op when the sizes differ or the lever is off.
inline int TwinExtends(std::vector<char>& ext, const std::vector<lifetwin::RootCost>& rc)
{
    if (!IdleTwinExtendsOn() || ext.size() != rc.size()) { return 0; }
    const std::vector<char> base = ext;
    int n = 0;
    for (std::size_t i = 0; i < ext.size(); ++i)
    {
        if (ext[i] != 0) { continue; }
        for (std::size_t j = 0; j < base.size(); ++j)
        {
            if (j != i && base[j] != 0 && lifetwin::Order(rc[i], rc[j]) < 0) { ext[i] = 1; ++n; break; }
        }
    }
    return n;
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
        const bool payable_only = AnswerPayableOn();
        const int turn_mana = payable_only ? TurnMana(s) : 0;
        for (const Card& c : ap.hand)
        {
            const CardDefinition* hd = db.LookupCached(c);
            if (hd == nullptr || hd->card.IsLand() || !InstantSpeed(*hd) || !AnswerRole(hd->card.m_name.str())) { continue; }
            if (payable_only && !HeldManaCasts(*hd, turn_mana)) { continue; }   // s12fix-deck3 item 2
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
