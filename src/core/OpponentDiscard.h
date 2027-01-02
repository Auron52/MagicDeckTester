#pragma once
// P20: OPPONENT DISCARD (control decks; docs/design/control-decks-integration-plan.md section 5, row P20; card drafts
// logs/control-decks/Swamps/hymn-to-tourach.json, thoughtseize.json, mind-twist.json, inquisition-of-kozilek.json and
// Reduce Cost Sorceries/syphon-mind.json).
//
// Three resolution shapes, each ONE body that BOTH worlds call (EffectHandler::ResolveImpl / ResolveDrawSpell for the
// executor, TurnSolver's apply_one for the rollout), so the search and the real game cannot disagree:
//
//   * RANDOM ("Target player discards N cards at random": Hymn to Tourach N = 2, Mind Twist N = X). The engine has NO
//     chance nodes: a random event is a deterministic seeded value that the clairvoyant goldfish search reads exactly
//     as it reads the library (Gamble's random discard, Haunted Fengraf's GyReturnRandomPick, the dice stream). This
//     follows Fengraf's rule, not Gamble's: the draw is over the hand in CANONICAL order (card number, then name), so a
//     rollout/executor storage-order difference cannot re-deal it, and the key holds no search_count (no intra-turn
//     lever to steer it beyond the ones a real player also pulls blind).
//   * REVEAL AND CHOOSE ("Target player reveals their hand. You choose a nonland card [with mana value N or less]
//     from it. That player discards that card.": Thoughtseize, Inquisition of Kozilek). The pick is SEARCHED: one cast
//     variant per distinct eligible name (CollectActions' P20 post-pass), carried on Action::tutor_target as
//     PickPin(name); the resolution discards the lowest-numbered copy of that name (the identity fold that makes one
//     variant per NAME sound). Only an unpinned resolution (a pick that left the hand before resolution, or no plan
//     pin at all) takes the provider's first (DecisionProvider::OrderHandDiscardPicks); a human picks off the
//     revealed hand (the `dig` chooser, role "hand_pick").
//   * EACH OTHER PLAYER ("Each other player discards a card. You draw a card for each card discarded this way.":
//     Syphon Mind). The OWNER chooses: the passive opponent through its own cleanup policy
//     (opponentdeck::CleanupShedIndex) -- the opponent model's decision, not ours, so there is nothing to search.
//
// GOLDFISH: the passive opponent holds a real dealt hand (core/OpponentDeck.h) but never casts, so a discard changes
// the race only through the FREE-TURN LOCK (core/FreeTurns.h): a deck holding one of these cards carries the lock trait
// (GoldFishRunner::DeckMayLockOpponent) and, by the USER's Q6 default ("veto ON, trait IN"), a lock is vetoed for the
// opponent's next turn when one of the cards our discard took was a nonland permanent the opponent could have cast
// (GameState::discard_lock_veto; the Sire of Insanity fairness rule, SireDeployablePermanent).
//
// DUEL (the hidden-hand route, logs/duel/duel-hiddenhand.md; MTG_DUEL_HIDDEN_HAND, DEFAULT ON): a list holding one of
// these cards reads the other side's hand (duel::ZoneReadsOf), so a duel side's state holds the opponent's hand COUNT,
// the cards it has seen, and for the rest the forecast's own determinisation of that hand (one per K joint sample:
// duel::AlignOpponentHandToForecast). The search branches over each sample's picks; the root key holds no pick (nck::
// RootKey); a sample hand with nothing eligible still offers the unpinned WHIFF cast (a hand we have not seen). A line's
// discard replays the forecast without that card (duel::RemovalCounterfactual's hand entries). At the REAL resolution the
// resolver opens the duel's real-hand scope (duelhook::CoreRealHandScope): the discard reaches the owner's real card, and
// a reveal-and-choose pick is RE-SOLVED on the revealed real hand by the executor's search (g_duel_resolution_chooser,
// MTG_DUEL_DISCARD_RESOLVE), never the provider's first. Owner choice (Syphon Mind): our model of the owner sheds by the
// generic non-cleanup ranking; the executor tells the real owner (duelhook::g_record_owner_discard). A reveal of a hand
// this state holds marks those cards public (Card::m_public_known) on a non-clairvoyant duel side
// (duelhook::t_track_public), the NC model's existing hook.
#include "SpellEffects.h"
#include <algorithm>
#include <functional>   // std::greater
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace oppdiscard {

// ---- the pin a reveal-and-choose cast carries (Action::tutor_target / StackEntry::tutor_target) ----------------------
// A prefix, so no reader of tutor_target that expects one of OUR card names (a tutor, an alternative-cost pin) can
// mistake an opposing card name for its own pin.
inline constexpr const char* kPickPrefix = "@hand/";
inline std::string PickPin(const std::string& name) { return std::string(kPickPrefix) + name; }
inline bool IsPickPin(const std::string& s) { return s.rfind(kPickPrefix, 0) == 0; }
inline std::string PickName(const std::string& s)
{
    return IsPickPin(s) ? s.substr(std::string(kPickPrefix).size()) : std::string();
}

// ---- the duel hidden-hand levers (logs/duel/duel-hiddenhand.md) -----------------------------------------------------
// MTG_DUEL_HIDDEN_HAND (DEFAULT ON; =0 = the pre-route duel, no opponent hand): completeness. Read here (the whiff cast),
// by duel::ZoneReadsOf, the forecast alignment and nck::RootKey's pick-free key.
inline bool DuelHiddenHandOn() { static const bool v = EnvOn("MTG_DUEL_HIDDEN_HAND", true); return v; }
// Is `s` a duel side's state holding a zone-view hand of its opponent (duel::kZoneRecvHand, 0x80 on the receiver)?
inline bool DuelRecvHand(const GameState& s) { return (s.duel_send_zones & 0x80) != 0; }

// ---- classification ---------------------------------------------------------------------------------------------
inline bool IsRandomDiscard(const CardParams& p) { return p.opp_discard_random > 0 || p.opp_discard_random_x; }
inline bool IsRevealPick(const CardParams& p)    { return p.reveal_hand_choose_discard; }
// 8 Rack R8-B: "Target player discards N cards" of the TARGET's choice (Raven's Crime, Wrench Mind).
inline bool IsOwnerChoice(const CardParams& p)   { return p.target_player_discards_owner_choice > 0; }
// "Target player discards ...": the shapes ResolveTargetedDiscard resolves.
inline bool IsTargetedDiscard(const CardParams& p) { return IsRandomDiscard(p) || IsRevealPick(p) || IsOwnerChoice(p); }
// A planeswalker whose loyalty ability makes the OPPONENT discard (Liliana Vess +1 "target player discards a card";
// Liliana of the Veil +1 "each player discards a card", 8 Rack's R8-F -- both names here so that integrator does not have
// to touch this twice). Never read by IsTargetedDiscard: that one drives the CastFromHand post-pass and must never see
// a walker.
inline bool LoyaltyDiscardsOpponent(const CardParams& p)
{
    for (const CardParams::LoyaltyAbilityParam& ab : p.loyalty_abilities)
    {
        if (ab.effect == "target_player_discards_owner_choice" || ab.effect == "each_player_discards") { return true; }
    }
    return false;
}
// Every card that makes the opponent discard from its hand: the P20 spells and the loyalty discards (the deck-trait
// scans read this; so does the duel hidden-hand route's ZoneReadsOf hand bit once it lands).
inline bool IsOpponentDiscardCard(const CardParams& p)
{
    return IsTargetedDiscard(p) || p.each_other_player_discards > 0 || LoyaltyDiscardsOpponent(p)
        || p.damage_to_opp_discard_random > 0       // Hypnotic Specter (its damage trigger)
        || p.kicked_etb_opp_discard_random > 0;     // Tourach, Dread Cantor (its kicked ETB)
}

// The player index a cast's Action::player_target names: 0 = the caster, anything else = the opponent.
inline int TargetIndex(int controller, int player_target) { return player_target != 0 ? 1 - controller : controller; }

// Cards in `who`'s hand a discard can take. A staged card (Light Up the Stage) sits in EXILE, castable from there; it
// is never in the hand proper. `skip` = a hand index to leave out (the card being cast, at enumeration time).
inline int DiscardableCount(const GameState& s, int who, int skip = -1)
{
    int n = 0;
    const std::vector<Card>& hand = s.players[static_cast<std::size_t>(who)].hand;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        if (i != skip && !hand[static_cast<std::size_t>(i)].m_is_staged) { ++n; }
    }
    return n;
}

// ---- the free-turn fairness veto (USER Q6 default: ON) -------------------------------------------------------------
// Called by every resolver below with the cards it is about to take from `who`'s hand, BEFORE they leave it. When the
// target is the passive opponent (player 1) and the free-turn rule is armed for this deck, a card that is a NONLAND
// PERMANENT the opponent could have cast with the lands on its battlefield (opponentdeck::CastableWith: mana value <=
// land count, each coloured pip covered) is one a real opponent would already have deployed: the lock at the end of
// the opponent's next turn does not hold (freeturn::LockHolds reads GameState::discard_lock_veto; NoteOpponentTurnEnd
// clears it). A CHECK only: the discard itself is unchanged. Live at search nodes (our turn -> the opponent's turn
// end), so it is folded value-gated in every state key, exactly like annihilator_lock_veto.
inline void NoteDiscardLockVeto(GameState& state, int who, const std::vector<Card>& taken)
{
    if (who != 1 || taken.empty() || !state.deck_has_free_turn || !FreeTurnsOn()) { return; }
    const opponentdeck::HeadMana m = opponentdeck::HeadManaOf(state, 1);
    for (const Card& c : taken)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && !d->card.IsLand() && d->card.IsPermanentCard() && opponentdeck::CastableWith(d, m))
        {
            state.discard_lock_veto = true;
            return;
        }
    }
}

// ---- the target player in HUMAN play (the Glimpse the Unthinkable shape, ResolveOpponentLibrarySpell) -------------
// The autonomous search carries the target on the plan (Action::player_target); human play enumerates only the base
// cast (its target defaulting to the opponent), so the human is asked HERE, at resolution, over both players, with
// the plan's target preselected. g_play_target_chooser is
// null in every search / rollout / enumeration scope (RevealLogPause), so autonomous play never reaches the prompt.
// AskHumanPlayerTarget is the ungated prompt (a loyalty ability's "target player" has no discard_target_player param:
// Liliana Vess +1); HumanTargetIndex keeps the P20 spells' param gate (byte-identical).
inline int AskHumanPlayerTarget(GameState& state, const CardDefinition& def, int controller, int planned)
{
    if (g_play_target_chooser == nullptr) { return planned; }
    const int opp = 1 - controller;
    const std::vector<ChosenTarget> picked = (*g_play_target_chooser)(
        state, def, controller, 1, 0, { ChosenTarget{ 0, planned, 0 } });
    if (!picked.empty() && picked[0].kind == 0 && (picked[0].index == controller || picked[0].index == opp))
    { return picked[0].index; }
    return planned;
}
inline int HumanTargetIndex(GameState& state, const CardDefinition& def, int controller, int planned)
{
    return def.params.discard_target_player ? AskHumanPlayerTarget(state, def, controller, planned) : planned;
}

// ---- RANDOM ----------------------------------------------------------------------------------------------------
// THE RANDOM DRAW: the hand indices of the min(n, discardable) cards `who` discards at random. Canonical order (card
// number, then name) over the discardable cards, then a seeded partial Fisher-Yates. The seed: the game seed, the turn
// (TurnSeq), the discardable count, n and the target, under a domain tag of its own, salted like every mid-game random
// event (shuffle_salt / the search-only shuffle_salt_search under g_shuffle_eval). Deterministic, so both worlds and
// every replay take the same cards. Returned in DESCENDING index order (erase-safe).
inline std::vector<int> RandomDiscardIndices(const GameState& state, int who, int n)
{
    const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
    std::vector<int> elig;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        if (!hand[static_cast<std::size_t>(i)].m_is_staged) { elig.push_back(i); }
    }
    if (n <= 0 || elig.empty()) { return {}; }
    if (n < static_cast<int>(elig.size()))
    {
        std::sort(elig.begin(), elig.end(), [&hand](int a, int b)
        {
            const Card& x = hand[static_cast<std::size_t>(a)];
            const Card& y = hand[static_cast<std::size_t>(b)];
            if (x.m_number != y.m_number) { return x.m_number < y.m_number; }
            return x.m_name.str() < y.m_name.str();
        });
        uint64_t mix = static_cast<uint64_t>(state.game_seed) * 0x9E3779B97F4A7C15ull
                     + (static_cast<uint64_t>(state.TurnSeq()) + 1) * 0xD1B54A32D192ED03ull
                     + static_cast<uint64_t>(elig.size()) * 0xCA5A826395121157ull
                     + static_cast<uint64_t>(n) * 0x94D049BB133111EBull
                     + static_cast<uint64_t>(who + 1) * 0xBF58476D1CE4E5B9ull
                     + 0x48594D4E00ull;   // domain tag "HYMN": a stream distinct from Gamble's / Fengraf's / the dice
        mix ^= mix >> 30; mix *= 0xBF58476D1CE4E5B9ull;
        mix ^= mix >> 27; mix *= 0x94D049BB133111EBull;
        mix ^= mix >> 31;
        uint64_t x = SaltSeed(mix, g_shuffle_eval ? state.shuffle_salt_search : state.shuffle_salt);
        auto next = [&x]()
        {
            x += 0x9E3779B97F4A7C15ull;   // splitmix64
            uint64_t z = x;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        };
        const int m = static_cast<int>(elig.size());
        for (int k = 0; k < n; ++k)
        {
            const int j = k + static_cast<int>(next() % static_cast<uint64_t>(m - k));
            std::swap(elig[static_cast<std::size_t>(k)], elig[static_cast<std::size_t>(j)]);
        }
        elig.resize(static_cast<std::size_t>(n));
    }
    std::sort(elig.begin(), elig.end(), std::greater<int>());
    return elig;
}

// Discard the cards at `idx_desc` (descending hand indices) from `who`'s hand, each through its owner's
// DiscardCardFromHand. Our own discards host madness (resolved as a resolving effect's); the passive opponent never
// casts, so its discards have no host (a madness card it owns is treated as declined, the shared rule). Returns the
// discarded cards' names, in discard order, for the log.
inline std::vector<std::string> DiscardIndices(GameState& state, int controller, int who,
                                               const std::vector<int>& idx_desc, const std::string& source)
{
    std::vector<std::string> names;
    std::vector<MadnessPending> mq;
    for (const int idx : idx_desc)
    {
        const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
        if (idx < 0 || idx >= static_cast<int>(hand.size())) { continue; }
        names.push_back(hand[static_cast<std::size_t>(idx)].m_name.str());
        DiscardCardFromHand(state, who, idx, who == controller ? &mq : nullptr, source);
    }
    if (who == controller) { ResolveEffectMadness(state, mq, source); }
    return names;
}

inline void LogDiscard(const GameState& state, int controller, int who, const std::string& source,
                       const std::vector<std::string>& names, const char* how)
{
    if (!g_play_event_sink || g_tap_speculating) { return; }
    std::string list;
    for (const std::string& n : names) { if (!list.empty()) { list += ", "; } list += n; }
    EmitPlayEvent(state.turn_number, "discard",
                  source + ": " + (who == controller ? std::string("you discard ") : std::string("the opponent discards "))
                  + (names.empty() ? std::string("nothing") : list) + " (" + how + ")");
}

// THE RANDOM DISCARD BODY (Hymn to Tourach, Mind Twist, Hypnotic Specter's damage trigger, Tourach, Dread Cantor's kicked
// ETB): `victim` discards min(n, discardable) cards at random (RandomDiscardIndices: canonical order, the seeded draw),
// each through its owner's DiscardCardFromHand (so the opponent-discard watchers and the graveyard watchers see it), the
// free-turn fairness veto noted first. One body for every random source. Returns the number of cards discarded.
// DUEL (W3-ZN CoreRealHandScope): on a duel side's REAL state with the owner's real hand installed (the zone view's
// kZoneRecvHand), players[1].hand is the owner's REAL hand inside the scope, so the random cards come from it and each
// is recorded for the owner (a Discard op); not revealed -- the rest of the hand is re-sampled when the scope closes.
// Inactive everywhere else (a rollout, a goldfish game, a state with no opponent hand view): the body acts on what the
// state holds. A self target opens no scope (our own hand is real). `open_scope` = false: the caller already holds the
// scope (ResolveTargetedDiscard's hidden-hand H5 scope; int11 merge: ONE scope, never nested).
inline int ResolveTriggeredRandomDiscard(GameState& state, int controller, int victim, int n, const std::string& src,
                                         bool open_scope = true)
{
    if (n <= 0) { return 0; }
    std::optional<duelhook::CoreRealHandScope> real_hand;
    if (victim != controller && open_scope) { real_hand.emplace(state, /*revealed=*/false); }
    const std::vector<int> idx = RandomDiscardIndices(state, victim, n);
    std::vector<Card> taken;
    for (const int i : idx) { taken.push_back(state.players[static_cast<std::size_t>(victim)].hand[static_cast<std::size_t>(i)]); }
    NoteDiscardLockVeto(state, victim, taken);
    const std::vector<std::string> names = DiscardIndices(state, controller, victim, idx, src);
    LogDiscard(state, controller, victim, src, names, "at random");
    if (real_hand) { real_hand->Close(); }
    return static_cast<int>(names.size());
}

// HYPNOTIC SPECTER: "Whenever this creature deals damage to an opponent, that player discards a card at random." The
// creature at battlefield index `src` just dealt damage to `victim` (one damage EVENT; Combat.cpp calls this once per
// connector per damage step). A game the damage already ended resolves nothing (state-based actions first, CR 704.3).
// Returns the cards discarded.
inline int FireDamageTriggerRandomDiscard(GameState& state, int src, int victim)
{
    if (src < 0 || src >= static_cast<int>(state.battlefield.size())) { return 0; }
    if (state.players[static_cast<std::size_t>(victim)].HasLost() || (victim == 1 && OpponentHasLost(state))) { return 0; }
    const Permanent& p = state.battlefield[static_cast<std::size_t>(src)];
    const CardDefinition* d = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
    if (d == nullptr || d->params.damage_to_opp_discard_random <= 0) { return 0; }
    const int ctl = p.controller_index;
    if (ctl == victim) { return 0; }   // "an opponent" only
    const std::string nm = p.card.m_name.str();   // by value: the discard's watchers may move the battlefield
    return ResolveTriggeredRandomDiscard(state, ctl, victim, d->params.damage_to_opp_discard_random, nm);
}

// TOURACH, DREAD CANTOR (kicked): "When Tourach enters, if it was kicked, target opponent discards two cards at random."
// `face` = the cast's definition at the entry site (the "(Kicked)" face on a kicked cast; the printed card otherwise, and
// then nothing happens -- the intervening if, CR 603.4, fixed at cast). Called right AFTER the entry, so Tourach's own
// opponent-discard watcher counts both cards. It resolves even when the legend rule binned this copy (the trigger exists
// independently of its source, CR 113.7a). 1v1: the only opponent is the target; under player hexproof or hexproof from
// black it has no legal target and is removed (CR 603.3d). Returns the cards discarded.
inline int ResolveKickedEtbRandomDiscard(GameState& state, int controller, const CardDefinition& face)
{
    const int n = face.params.kicked_etb_opp_discard_random;
    if (n <= 0 || face.params.kicked_base_name.empty()) { return 0; }
    const int opp = 1 - controller;
    if (!PlayerTargetableBy(state, opp, controller)
        || PlayerHexproofFromBlocks(state, opp, controller, face.card.m_color_mask))
    {
        if (g_play_event_sink && !g_tap_speculating)
        { EmitPlayEvent(state.turn_number, "trigger", face.params.kicked_base_name + ": no legal target -- the trigger is removed"); }
        return 0;
    }
    return ResolveTriggeredRandomDiscard(state, controller, opp, n, face.params.kicked_base_name);
}

// THE KICKED-CAST NO-OP FOLD's premise (CollectActions' kicker block): is the kicked clause of `printed` (the printed
// card's params) the ETB random discard ALONE? Then a kicked cast with nothing in the opponent's hand reaches exactly the
// board the plain cast reaches, for the kicker more (dominated). Any other kicked clause keeps the kicked variant.
inline bool KickedClauseIsEtbDiscardOnly(const CardParams& printed)
{
    return printed.kicked_etb_opp_discard_random > 0 && printed.kicked_creates_tokens == 0
        && printed.kicked_power_bonus == 0 && printed.kicked_tough_bonus == 0
        && printed.kicked_enters_with_plus_counters == 0 && !printed.kicked_etb_target_land_island
        && !printed.kicked_creatures_cant_attack_this_turn && !printed.kicker_is_buyback;
}

// ---- REVEAL AND CHOOSE ------------------------------------------------------------------------------------------
// May the caster choose this hand card? Nonland by FRONT face (CR 712.8a: in the hand only the front face's
// characteristics exist, so a spell//land MDFC is a nonland card) and, with a cap, printed mana value <= cap (an {X}
// counts 0, CR 202.3e -- ManaCost::ManaValue ignores X). The passive opponent's cards are name-only placeholders: the
// characteristics come from the card database.
inline bool RevealPickEligible(const CardParams& p, const Card& c)
{
    if (c.m_is_staged) { return false; }
    if (p.reveal_hand_choose_nonland && opponentdeck::HandCardIsLandFront(c)) { return false; }
    if (p.reveal_hand_choose_max_mv >= 0)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        const int mv = d != nullptr ? d->card.m_mana_cost.ManaValue() : c.m_mana_cost.ManaValue();
        if (mv > p.reveal_hand_choose_max_mv) { return false; }
    }
    return true;
}
// Every distinct eligible name in `who`'s hand, in the provider's ORDER (all of them: the search branches over each).
// `skip` = a hand index to leave out (the card being cast, at enumeration time).
inline std::vector<std::string> RevealPickNames(const GameState& state, int who, const CardDefinition& def,
                                                int skip = -1)
{
    std::vector<std::string> names;
    const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        if (i == skip) { continue; }
        const Card& c = hand[static_cast<std::size_t>(i)];
        if (!RevealPickEligible(def.params, c)) { continue; }
        const std::string nm = c.m_name.str();
        if (std::find(names.begin(), names.end(), nm) == names.end()) { names.push_back(nm); }
    }
    ResolveProvider(state).OrderHandDiscardPicks(state, who, def, names);
    return names;
}
// The hand index of the copy of `name` a pick discards: the eligible copy with the LOWEST card number (canonical, so
// the identity fold over same-name copies is exact even for a later seeded draw). -1 = none in hand.
inline int RevealPickIndex(const GameState& state, int who, const CardDefinition& def, const std::string& name)
{
    const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
    int best = -1;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        const Card& c = hand[static_cast<std::size_t>(i)];
        if (c.m_name.str() != name || !RevealPickEligible(def.params, c)) { continue; }
        if (best < 0 || c.m_number < hand[static_cast<std::size_t>(best)].m_number) { best = i; }
    }
    return best;
}

// ---- OWNER CHOICE (8 Rack R8-B: Raven's Crime, Wrench Mind; Liliana of the Veil's +1 opponent half) ----------------
// "Target player discards N cards [unless they discard an artifact card]." The TARGET chooses (CR 701.8b), so who picks
// depends on who the target is:
//   * the PASSIVE goldfish opponent (player 1 with a dealt library): its own cleanup policy (opponentdeck::
//     CleanupShedIndex), exactly as Syphon Mind's each-other-player discard -- the opponent model's decision, not ours;
//   * ANY OTHER opponent state (a duel side's view of its opponent: a zone-view sample of that hand): the generic
//     non-cleanup ranking with the DISCARDER as the chooser (ChooseNonCleanupDiscardIndex), never hand[0] -- the
//     duel hidden-hand H6 shape (logs/duel/duel-hiddenhand.md). The REAL owner's choice in a duel is its own process's
//     (DiscardOwner, duelhook::g_record_owner_discard once the hidden-hand route lands; the alternative "an artifact"
//     needs a wire field: GAP wrench_mind_owner_alt, reported);
//   * OURSELVES (the self target, admitted only by the provider): OUR choice, so SEARCHED -- the cast's pin (OwnerPickPin:
//     the names, or the artifact alternative), one variant per distinct name multiset (ExpandTargetedDiscardCast). An
//     unpinned self resolution (human play / the playout beyond the horizon) asks a human (the `dig` chooser) or takes
//     the provider's ranking front.
// The unless-artifact alternative (Wrench Mind, front face, CR 712.8a): the opponent models discard the artifact whenever
// they hold one (one card lost instead of two; an assumed opponent choice, disclosed); our own is a searched variant.
inline constexpr char kOwnerArtAlt = '\x1e';   // OwnerPickPin's marker of the "discard an artifact" alternative
// 8 RACK STAGE 2 B3 (docs/design/duel-stage2-8rack.md; MTG_DUEL_OWNER_ART_ALT, DEFAULT ON since int13k-f (was OFF per the ideas brief),
// recommended ON: a correctness fix): the duel's owner-choice record (duelhook::g_record_owner_discard -> RecordOwnerDiscard
// -> DiscardOwner) carries the card's "unless they discard an artifact card" alternative as this bit of its count, so
// the REAL owner gets the choice the card gives it (was the named GAP wrench_mind_owner_alt: the owner always discarded
// N). The count is then the CARD's N, not the number our sample shed: the owner's real hand, not our sample of it,
// decides which branch applies.
inline constexpr int kOwnerDiscardArtAlt = 0x4000;
inline bool OwnerArtAltOn() { static const bool v = EnvOn("MTG_DUEL_OWNER_ART_ALT", true); return v; }   // DEFAULT ON (int13k-f integration)
inline std::string OwnerPickPin(const std::vector<std::string>& names, bool artifact_alt)
{
    std::string s = kPickPrefix;
    if (artifact_alt) { s += kOwnerArtAlt; }
    for (std::size_t k = 0; k < names.size(); ++k) { if (k > 0) { s += kMultiDiscardSep; } s += names[k]; }
    return s;
}
inline bool HandCardIsArtifactFront(const Card& c)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card.HasType(CardType::Artifact) : c.HasType(CardType::Artifact);
}
// The hand index the target's MODEL discards next (see above). `artifacts_only`: restrict to artifact cards (the
// alternative). -1 = nothing eligible.
inline int OwnerModelDiscardIndex(const GameState& state, int who, bool artifacts_only, const std::string& src)
{
    const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
    auto eligible = [&](const Card& c) { return !c.m_is_staged && (!artifacts_only || HandCardIsArtifactFront(c)); };
    if (who == 1 && state.opponent_library_dealt)
    {
        const bool by_kind = FreeTurnHurdlesOn() && state.deck_has_free_turn;
        std::vector<Card> sub;
        std::vector<int> map;
        for (int i = 0; i < static_cast<int>(hand.size()); ++i)
        { if (eligible(hand[static_cast<std::size_t>(i)])) { sub.push_back(hand[static_cast<std::size_t>(i)]); map.push_back(i); } }
        if (sub.empty()) { return -1; }
        const int at = opponentdeck::CleanupShedIndex(state, sub, 1, by_kind);
        return (at >= 0 && at < static_cast<int>(map.size())) ? map[static_cast<std::size_t>(at)] : map.front();
    }
    if (!artifacts_only)
    {
        const int ci = ChooseNonCleanupDiscardIndex(state, who, src);
        if (ci >= 0 && ci < static_cast<int>(hand.size()) && eligible(hand[static_cast<std::size_t>(ci)])) { return ci; }
    }
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) { if (eligible(hand[static_cast<std::size_t>(i)])) { return i; } }
    return -1;
}
// The lowest-numbered non-staged copy of `name` in `who`'s hand (canonical: the identity fold over same-name copies).
inline int OwnerNamedIndex(const GameState& state, int who, const std::string& name, bool artifacts_only)
{
    const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
    int best = -1;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        const Card& c = hand[static_cast<std::size_t>(i)];
        if (c.m_is_staged || c.m_name.str() != name || (artifacts_only && !HandCardIsArtifactFront(c))) { continue; }
        if (best < 0 || c.m_number < hand[static_cast<std::size_t>(best)].m_number) { best = i; }
    }
    return best;
}
// 8 RACK STAGE 2 A3-sync (docs/design/duel-stage2-8rack.md; MTG_DUEL_OWNER_SYNC, DEFAULT ON: a correctness fix). THE
// DEFECT: at a duel side's REAL resolution of an owner-choice discard (Raven's Crime, Wrench Mind, Liliana of the Veil's
// +1, Syphon Mind) the executor discarded its MODEL's pick from its SAMPLE of the opponent's hand and told the owner "N
// cards" (DiscardOwner), which the owner applied in its own process at the end of the turn with its OWN pick. The two
// states then disagreed for the rest of the turn: our graveyard view held a card the owner never discarded, our hidden
// pool lacked one it did, and every later decision of the turn (the H3 counterfactuals included) read the wrong one.
// THE FIX: when the driver has installed the owner's discard POLICY for this real turn (t_owner_policy: the owner's own
// provider, required pieces, card scores and protection scope, copied from its state on the driver thread; installed
// in-process for an engine owner only -- a human owner or the process split keeps the DiscardOwner route), the
// resolution opens the real-hand scope, makes the OWNER's choice on its REAL hand with its OWN policy (the same rule its
// process applies to a DiscardOwner, the unless-artifact branch included when MTG_DUEL_OWNER_ART_ALT is on), and closes
// the scope: each card that left is recorded as an exact Discard op (the owner discards THAT card), and the rest of the
// hand goes back to a fresh sample. Non-clairvoyant: only the discarded cards (public) stay in our state.
struct OwnerPolicy
{
    const DecisionProvider*                           provider = nullptr;
    const std::vector<std::string>*                   pieces = nullptr;
    const std::map<std::string, std::vector<double>>* scores = nullptr;
    DiscardProtectScope                               protect = DiscardProtectScope::All;
};
inline thread_local const OwnerPolicy* t_owner_policy = nullptr;
inline bool OwnerSyncOn() { static const bool v = EnvOn("MTG_DUEL_OWNER_SYNC", true); return v; }
// The owner's own pick on the hand `state` holds for `who`, ranked by `pol` (as ChooseNonCleanupDiscardIndex ranks it in
// the owner's process, `who` the active player of the ranking view). `artifacts_only`: the provider's top pick if it is
// an artifact, else the first artifact in hand order (ApplyZoneMsg's DiscardOwner rule). -1 = nothing eligible.
inline int OwnerPolicyDiscardIndex(const GameState& state, int who, bool artifacts_only, const OwnerPolicy& pol,
                                   const std::string& src)
{
    const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
    auto eligible = [&](int i)
    {
        const Card& c = hand[static_cast<std::size_t>(i)];
        return !c.m_is_staged && (!artifacts_only || HandCardIsArtifactFront(c));
    };
    GameState view = state;
    view.active_player_index = who;
    view.m_provider = pol.provider;
    view.m_required_pieces = pol.pieces;
    view.m_card_scores = pol.scores;
    view.m_discard_protect = pol.protect;
    const int ci = ChooseNonCleanupDiscardIndex(view, who, src);
    if (ci >= 0 && ci < static_cast<int>(hand.size()) && eligible(ci)) { return ci; }
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) { if (eligible(i)) { return i; } }
    return -1;
}
// The synced resolution (see above). Returns the number discarded, or -1 when the sync does not apply here (no policy,
// not the driver's real state, no real copy): the caller then runs the model route.
inline int OwnerSyncedDiscard(GameState& state, int controller, int who, int n, bool unless_artifact, const std::string& src)
{
    if (!OwnerSyncOn() || t_owner_policy == nullptr || who == controller || who != 1 || !DuelRecvHand(state)) { return -1; }
    duelhook::CoreRealHandScope real_hand(state, /*revealed=*/false);
    if (!real_hand.Active()) { return -1; }
    const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
    bool holds_art = false;
    for (const Card& c : hand) { if (!c.m_is_staged && HandCardIsArtifactFront(c)) { holds_art = true; break; } }
    const bool use_art = unless_artifact && holds_art && OwnerArtAltOn();
    const int count = use_art ? 1 : n;
    std::vector<std::string> names;
    DiscardChooser* const held = g_play_discard_chooser;   // never a human prompt over the other side's hand
    g_play_discard_chooser = nullptr;
    for (int k = 0; k < count; ++k)
    {
        if (DiscardableCount(state, who) == 0) { break; }
        const int at = OwnerPolicyDiscardIndex(state, who, use_art, *t_owner_policy, src);
        if (at < 0) { break; }
        NoteDiscardLockVeto(state, who, { state.players[static_cast<std::size_t>(who)].hand[static_cast<std::size_t>(at)] });
        const std::vector<std::string> gone = DiscardIndices(state, controller, who, { at }, src);
        names.insert(names.end(), gone.begin(), gone.end());
    }
    g_play_discard_chooser = held;
    LogDiscard(state, controller, who, src, names, use_art ? "the owner's choice: an artifact card" : "the owner's choice");
    real_hand.Close();   // exact Discard ops for the owner; the rest of the hand goes back to a sample
    return static_cast<int>(names.size());
}
// THE owner-choice resolution (both worlds): `who` discards `n` cards (all it has if fewer) -- or, with `unless_artifact`,
// one artifact card instead -- by the chooser above. `pin` = the cast's OwnerPickPin (read only for the self target).
// Returns the number of cards discarded.
inline int OwnerChoiceDiscard(GameState& state, int controller, int who, int n, bool unless_artifact,
                              const std::string& pin, const std::string& src)
{
    if (n <= 0 || DiscardableCount(state, who) == 0)
    {
        LogDiscard(state, controller, who, src, {}, "an empty hand");
        return 0;
    }
    // A3-sync (OwnerSyncedDiscard above): the REAL owner's choice on its REAL hand, when the driver installed its policy.
    if (const int synced = OwnerSyncedDiscard(state, controller, who, n, unless_artifact, src); synced >= 0) { return synced; }
    std::vector<std::string> plan;   // the self target's pinned names, in order
    bool art_alt = false;
    bool pinned = false;
    if (who == controller && IsPickPin(pin))
    {
        std::string body = PickName(pin);
        if (!body.empty() && body[0] == kOwnerArtAlt) { art_alt = true; body.erase(0, 1); }
        plan = SplitMultiDiscardPin(body);
        pinned = !plan.empty() && !plan.front().empty();
    }
    // Which branch: the artifact alternative or N cards.
    bool holds_art = false;
    for (const Card& c : state.players[static_cast<std::size_t>(who)].hand)
    { if (!c.m_is_staged && HandCardIsArtifactFront(c)) { holds_art = true; break; } }
    bool use_art = false;
    if (unless_artifact && holds_art)
    {
        use_art = who == controller ? (pinned ? art_alt : false) : true;   // the opponent models: the artifact (see above)
    }
    const int count = use_art ? 1 : n;
    std::vector<std::string> names;
    for (int k = 0; k < count; ++k)
    {
        if (DiscardableCount(state, who) == 0) { break; }
        int at = -1;
        if (who == controller)
        {
            if (pinned && k < static_cast<int>(plan.size()))
            { at = OwnerNamedIndex(state, who, plan[static_cast<std::size_t>(k)], use_art); }
            if (at < 0 && g_play_dig_chooser != nullptr)
            {
                // HUMAN PLAY (self target, unpinned): our own hand as a `dig` prompt, the eligible cards selectable.
                const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
                std::vector<Card> shown;
                std::vector<int> legal, at_of;
                for (int i = 0; i < static_cast<int>(hand.size()); ++i)
                {
                    const Card& c = hand[static_cast<std::size_t>(i)];
                    if (c.m_is_staged) { continue; }
                    if (!use_art || HandCardIsArtifactFront(c)) { legal.push_back(static_cast<int>(shown.size())); }
                    shown.push_back(c);
                    at_of.push_back(i);
                }
                const DigRoleScope role("hand_pick");
                const int r = (*g_play_dig_chooser)(state, controller, src + " (discard from your hand)", shown, legal,
                                                    legal.empty() ? -1 : legal.front());
                if (std::find(legal.begin(), legal.end(), r) != legal.end()) { at = at_of[static_cast<std::size_t>(r)]; }
            }
            if (at < 0) { at = OwnerModelDiscardIndex(state, who, use_art, src); }   // unpinned: the provider's front
        }
        else
        {
            // The TARGET chooses: a human caster's viewer discard prompt (g_play_discard_chooser, consulted by
            // ChooseNonCleanupDiscardIndex) must never pick from the opponent's (sampled) hand -- held off for the
            // model call, as Syphon Mind's H6 path does (int11 merge).
            DiscardChooser* const held = g_play_discard_chooser;
            g_play_discard_chooser = nullptr;
            at = OwnerModelDiscardIndex(state, who, use_art, src);
            g_play_discard_chooser = held;
        }
        if (at < 0) { break; }
        NoteDiscardLockVeto(state, who, { state.players[static_cast<std::size_t>(who)].hand[static_cast<std::size_t>(at)] });
        const std::vector<std::string> gone = DiscardIndices(state, controller, who, { at }, src);
        names.insert(names.end(), gone.begin(), gone.end());
    }
    LogDiscard(state, controller, who, src, names, use_art ? "its own choice: an artifact card" : "its own choice");
    // DUEL HIDDEN HAND H6 (int11 merge): the executor tells the REAL owner, who discards in its own process (a no-op off
    // the duel driver's real state, so the rollout's twin call records nothing). Our state shed its model's choice of
    // the sample. The "an artifact" alternative has no wire field (GAP wrench_mind_owner_alt): the owner discards N.
    if (!names.empty() && who != controller && who == 1 && DuelRecvHand(state)
        && duelhook::g_record_owner_discard != nullptr)
    {
        // B3 (kOwnerDiscardArtAlt above): with the lever on, an unless-artifact card tells the owner N and the alternative.
        const int rec = (unless_artifact && OwnerArtAltOn()) ? (n | kOwnerDiscardArtAlt) : static_cast<int>(names.size());
        duelhook::g_record_owner_discard(state, rec);
    }
    return static_cast<int>(names.size());
}
// 8 Rack R8-L: Liliana of the Veil's +1 ("each player discards a card") resolves in SpellEffects.h, which this header
// includes; its opponent half is this body, installed there once at static initialisation (no pin: the other player
// chooses its own card).
inline int OwnerChoiceDiscardHook(GameState& state, int controller, int who, int n, const std::string& src)
{ return OwnerChoiceDiscard(state, controller, who, n, /*unless_artifact=*/false, std::string(), src); }
inline const bool kOwnerChoiceHookInstalled = (g_owner_choice_discard_fn = &OwnerChoiceDiscardHook, true);

// ---- THE TARGETED RESOLVER (both worlds) -------------------------------------------------------------------------
// `player_target`: the cast's Action::player_target (0 = the caster, 1 = the opponent). `chosen_x`: the cast's X (Mind
// Twist). `pin`: the cast's tutor_target (PickPin(name) for a reveal-and-choose cast; anything else = unpinned).
// Thoughtseize's "You lose 2 life" is the LAST clause (lose_life_on_resolve, after the discard; ApplyLoseLifeOnResolve,
// the existing life-loss path -- P3's central LoseLife is not built yet). Returns the number of cards discarded.
inline int ResolveTargetedDiscard(GameState& state, int controller, const CardDefinition& def, int player_target,
                                  int chosen_x, const std::string& pin)
{
    const CardParams& p = def.params;
    if (!IsTargetedDiscard(p)) { return 0; }
    const std::string src = def.card.m_name.str();
    const int who = HumanTargetIndex(state, def, controller, TargetIndex(controller, player_target));
    int discarded = 0;
    // 8 Rack R8-B: owner choice (Raven's Crime, Wrench Mind) -- the TARGET chooses (OwnerChoiceDiscard). Resolved before
    // (and apart from) the random / reveal shapes: no card carries both. It runs OUTSIDE the duel hidden hand's
    // RealHandScope below (int11 merge): the owner chooses in its own process, so the executor's model choice acts on
    // our sample and OwnerChoiceDiscard tells the real owner through duelhook::g_record_owner_discard.
    if (IsOwnerChoice(p))
    {
        discarded += OwnerChoiceDiscard(state, controller, who, p.target_player_discards_owner_choice,
                                        p.discard_owner_choice_unless_artifact, pin, src);
        ApplyLoseLifeOnResolve(state, controller, def);
        return discarded;
    }
    // DUEL HIDDEN HAND (header): on a duel side's REAL state, players[1].hand is the owner's REAL hand inside this scope
    // (revealed for a reveal-and-choose card; for a random discard only the cards taken become known, the rest is
    // resampled when it closes), and every card that leaves it is recorded for the owner. Inactive everywhere else (the
    // rollout's sample, a goldfish dealt hand, our own hand): the resolution acts on what the state holds.
    std::optional<duelhook::CoreRealHandScope> real_hand;   // the opponent's hand only (never our own, self target)
    // (Opened only on a receiver state: RealHandScope requires the zone-view stamp anyway, and a goldfish / rollout
    // resolution then never pays the scope's allocation. MTG_DUEL_HIDDEN_HAND=0 keeps the pre-route resolver exactly,
    // a Stone Brain list's zone-view hand included.)
    if (who != controller && DuelRecvHand(state) && DuelHiddenHandOn())
    { real_hand.emplace(state, /*revealed=*/IsRevealPick(p) && !IsRandomDiscard(p)); }
    const bool real_scope = real_hand.has_value() && real_hand->Active();
    if (IsRandomDiscard(p))
    {
        // The shared random body (Hypnotic Specter's trigger and Tourach's kicked ETB use it too). n <= 0 (an X of 0)
        // discards nothing and logs nothing, as before (RandomDiscardIndices returned no index for it).
        const int n = p.opp_discard_random_x ? std::max(0, chosen_x) : p.opp_discard_random;
        // The hidden-hand scope above is the ONE scope (int11 merge): the shared body opens none of its own here.
        if (n > 0) { discarded += ResolveTriggeredRandomDiscard(state, controller, who, n, src, /*open_scope=*/false); }
        else { LogDiscard(state, controller, who, src, {}, "at random"); }
    }
    if (IsRevealPick(p))
    {
        // THE REVEAL. On a non-clairvoyant duel side (t_track_public) every revealed card becomes public knowledge
        // (duel-nc.md 7.5: what a reveal shows is remembered, not resampled). Nowhere else is anything marked.
        if (duelhook::t_track_public)
        {
            for (Card& c : state.players[static_cast<std::size_t>(who)].hand)
            { if (!c.m_is_staged) { c.m_public_known = true; } }
        }
        std::vector<std::string> names = RevealPickNames(state, who, def);
        std::string pick = PickName(pin);
        // THE DUEL'S REAL PICK (H5): the plan's pin was searched on a SAMPLE of this hand, so on the revealed REAL hand the
        // pick is searched again by the executor (each eligible name applied on a copy -- the discard and the rest of
        // the resolution -- then valued by its own search, whose forecast replays without that card). The pin is only
        // the order hint (first: exact ties keep it), then the provider's order. A human picks below.
        if (real_scope && names.size() >= 2 && g_duel_resolution_chooser != nullptr
            && g_play_dig_chooser == nullptr)
        {
            auto at = std::find(names.begin(), names.end(), pick);
            if (at != names.end()) { std::rotate(names.begin(), at, at + 1); }
            const int r = g_duel_resolution_chooser->Choose(
                state, static_cast<int>(names.size()),
                [&](int i, GameState& c)
                {
                    const int idx = RevealPickIndex(c, who, def, names[static_cast<std::size_t>(i)]);
                    if (idx >= 0) { (void)DiscardIndices(c, controller, who, { idx }, src); }
                    ApplyLoseLifeOnResolve(c, controller, def);
                },
                nullptr, "duel_discard_pick");
            if (r >= 0 && r < static_cast<int>(names.size())) { pick = names[static_cast<std::size_t>(r)]; }
        }
        if (std::find(names.begin(), names.end(), pick) == names.end())
        {
            // Unpinned / the pin left the hand, with no search to ask (depth 0, a rollout: the permitted greedy).
            pick = names.empty() ? std::string() : names.front();
        }
        // HUMAN PLAY: the revealed hand as a `dig` prompt, only the eligible cards selectable; the plan's pick (or the
        // provider's first) preselected. The choice is mandatory while an eligible card exists, so a decline keeps it.
        if (g_play_dig_chooser != nullptr && !names.empty())
        {
            const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
            std::vector<Card> examined;
            std::vector<int> legal;
            int heur = -1;
            for (const Card& c : hand)
            {
                if (c.m_is_staged) { continue; }
                if (RevealPickEligible(p, c))
                {
                    legal.push_back(static_cast<int>(examined.size()));
                    if (heur < 0 && c.m_name.str() == pick) { heur = static_cast<int>(examined.size()); }
                }
                examined.push_back(c);
            }
            const DigRoleScope role("hand_pick");
            const int r = (*g_play_dig_chooser)(state, controller, src + " (revealed hand)", examined, legal, heur);
            if (std::find(legal.begin(), legal.end(), r) != legal.end())
            { pick = examined[static_cast<std::size_t>(r)].m_name.str(); }
        }
        if (!pick.empty())
        {
            const int idx = RevealPickIndex(state, who, def, pick);
            if (idx >= 0)
            {
                NoteDiscardLockVeto(state, who, { state.players[static_cast<std::size_t>(who)].hand[static_cast<std::size_t>(idx)] });
                const std::vector<std::string> gone = DiscardIndices(state, controller, who, { idx }, src);
                LogDiscard(state, controller, who, src, gone, "chosen from the revealed hand");
                discarded += static_cast<int>(gone.size());
            }
        }
        else
        {
            LogDiscard(state, controller, who, src, {}, "no eligible card in the revealed hand");
        }
    }
    if (real_hand) { real_hand->Close(); }   // the owner's records precede the rest of the resolution
    ApplyLoseLifeOnResolve(state, controller, def);   // Thoughtseize's "You lose 2 life" (no-op at 0)
    return discarded;
}

// ---- LILIANA VESS +1: THE ACTIVATION-SHAPED OWNER-CHOICE DISCARD (Discard LD; int11 merge) -----------------------
// `who` discards `n` cards of ITS OWN choice (CR 701.8b). ONE body for the target's choice: the OPPONENT branch is 8 Rack's
// OwnerChoiceDiscard above (its owner model, the H6 chooser hold and duelhook::g_record_owner_discard), never a second
// copy. Only the SELF target differs from a cast (Raven's Crime's OwnerPickPin): a loyalty activation carries its pin as
// Action::discard_name (ActivationDiscardPinScope), so OUR card is the searched activation pin `self_pin` when it is
// still in hand, otherwise the unpinned route (ChooseActivationDiscardIndex: the human `discard` decision at a real
// resolution, the provider's front in the permitted playout) -- a stale pin falls back the same way (the Chandra Ablaze
// +1 rule). A madness card's answer is the activation's searched pin (MadnessHostScope; CONSUMED here, the Chandra +1
// discipline); unpinned = the resolving-effect window. Returns the number discarded; an empty hand discards nothing.
inline int OwnerChoiceDiscard(GameState& state, int controller, int who, int n, const std::string& src,
                              const std::string& self_pin = std::string())
{
    if (who < 0 || who >= static_cast<int>(state.players.size())) { return 0; }
    if (who != controller)
    { return OwnerChoiceDiscard(state, controller, who, n, /*unless_artifact=*/false, std::string(), src); }
    std::vector<std::string> names;
    for (int k = 0; k < n; ++k)
    {
        const std::vector<Card>& hand = state.players[static_cast<std::size_t>(who)].hand;
        if (DiscardableCount(state, who) == 0) { break; }
        int at = self_pin.empty() ? -1 : PinnedDiscardIndex(state, controller, self_pin);
        if (at < 0) { at = ChooseActivationDiscardIndex(state, controller, src, std::string()); }
        if (at < 0) { break; }
        while (at < static_cast<int>(hand.size()) && hand[static_cast<std::size_t>(at)].m_is_staged) { ++at; }
        if (at >= static_cast<int>(hand.size())) { break; }
        NoteDiscardLockVeto(state, who, { hand[static_cast<std::size_t>(at)] });
        names.push_back(hand[static_cast<std::size_t>(at)].m_name.str());
        std::vector<MadnessPending> mq;
        DiscardCardFromHand(state, who, at, &mq, src);
        if (!mq.empty())
        {
            const MadnessPin mp = TakeMadnessPin();
            ResolvePendingMadness(state, mq, mp.choice < 0 ? MadnessWindow::Resolution : MadnessWindowNow(state), mp, src);
        }
    }
    LogDiscard(state, controller, who, src, names, "your choice");
    return static_cast<int>(names.size());
}

// ---- EACH OTHER PLAYER (Syphon Mind) ----------------------------------------------------------------------------
// Each OTHER player discards `each_other_player_discards` cards of its own choice (the H6 owner model below). 2HG:
// the second head discards too (into no modelled zone, as its cleanup does). Returns the number of cards discarded
// (Syphon Mind's draw count, draw_per_card_discarded). Called by both draw resolutions (EffectHandler::ResolveDrawSpell,
// apply_one's DrawSpell branch) right where Browbeat's choice is.
inline int ResolveEachOtherPlayerDiscards(GameState& state, int controller, const CardDefinition& def)
{
    const int each = def.params.each_other_player_discards;
    if (each <= 0) { return 0; }
    const std::string src = def.card.m_name.str();
    const bool by_kind = FreeTurnHurdlesOn() && state.deck_has_free_turn;
    const int opp = 1 - controller;
    int discarded = 0;
    std::vector<std::string> names;
    for (int k = 0; k < each; ++k)
    {
        const std::vector<Card>& hand = state.players[static_cast<std::size_t>(opp)].hand;
        if (DiscardableCount(state, opp) == 0) { break; }
        int at = opp == 1 && state.opponent_library_dealt ? opponentdeck::CleanupShedIndex(state, hand, 1, by_kind) : 0;
        // DUEL HIDDEN HAND H6: in a duel side's state the hand is the opponent's (a sample of it): the OWNER's choice is
        // modelled by the generic non-cleanup ranking with the discarder as the active player, never hand[0].
        // The OPPONENT chooses: a human caster's viewer discard prompt (g_play_discard_chooser, which
        // ChooseNonCleanupDiscardIndex consults) must not be asked to pick from the opponent's SAMPLED hand, so it is
        // held off for this model call (the real owner discards in its own process, RecordOwnerDiscard below).
        if (DuelRecvHand(state) && DuelHiddenHandOn())
        {
            DiscardChooser* const held = g_play_discard_chooser;
            g_play_discard_chooser = nullptr;
            const int ci = ChooseNonCleanupDiscardIndex(state, opp, src);
            g_play_discard_chooser = held;
            if (ci >= 0) { at = ci; }
        }
        while (at < static_cast<int>(hand.size()) && hand[static_cast<std::size_t>(at)].m_is_staged) { ++at; }
        if (at >= static_cast<int>(hand.size())) { break; }
        NoteDiscardLockVeto(state, opp, { hand[static_cast<std::size_t>(at)] });
        const std::vector<std::string> gone = DiscardIndices(state, controller, opp, { at }, src);
        names.insert(names.end(), gone.begin(), gone.end());
        discarded += static_cast<int>(gone.size());
    }
    const int own_discarded = discarded;   // the opponent proper (the 2HG second head's below never crosses)
    if (controller == 0 && opponentdeck::HasSecondHead(state))
    {
        int head2 = 0;
        for (int k = 0; k < each && !state.opponent2_hand.empty(); ++k)
        {
            const int at = opponentdeck::CleanupShedIndex(state, state.opponent2_hand, 2, by_kind);
            names.push_back(state.opponent2_hand[static_cast<std::size_t>(at)].m_name.str());
            state.opponent2_hand.erase(state.opponent2_hand.begin() + at);
            ++discarded;
            ++head2;
        }
        // The second head's discards bypass DiscardCardFromHand (no modelled zone): Tourach, Dread Cantor counts them
        // here (an opponent of player 0; players[1]'s discards above went through DiscardCardFromHand).
        FireOpponentDiscardWatchers(state, 1, head2);
    }
    LogDiscard(state, controller, opp, src, names, "its own choice");
    // DUEL HIDDEN HAND H6: the executor tells the real owner, who discards in its own process (a no-op off the duel
    // driver's real state, so the rollout's twin call records nothing). Our state shed its model's choice of the sample.
    if (discarded > 0 && opp == 1 && DuelRecvHand(state) && duelhook::g_record_owner_discard != nullptr)
    { duelhook::g_record_owner_discard(state, own_discarded); }
    return discarded;
}
// Do the opponents hold a card Syphon Mind's discard could take? (The post-pass's no-op fold.)
inline bool OpponentsHoldCards(const GameState& state, int controller)
{
    if (DiscardableCount(state, 1 - controller) > 0) { return true; }
    return controller == 0 && opponentdeck::HasSecondHead(state) && !state.opponent2_hand.empty();
}

// ---- THE SEARCH'S AXES (CollectActions' P20 post-pass; TurnSolver.cpp) ----------------------------------------------
// Expand one base cast of a "target player discards" card (Hymn, Thoughtseize, Inquisition; Mind Twist's X variants are
// emitted by CollectActions' X branch, which sets the target itself) into the variants the search branches over, appended
// to `out`. `ActionT` is TurnSolver's Action (a template, so this header needs no TurnSolver include).
//   * TARGET: the opponent; the caster too when `admit_self` (the provider's OffersDiscardSelfTarget, MTG_UNPRUNED).
//   * A target whose hand holds nothing the spell can take is NOT offered (a sound no-op fold: the cast would only
//     spend mana -- and, for Thoughtseize, 2 life -- for no effect; no list holding these cards reads spells cast).
//     In a duel side's state the opponent's hand is not projected, so there the opponent target is never offered
//     (the W3 deferral; see the header comment).
//   * PICK (reveal-and-choose): one variant per distinct eligible name, provider-ordered, tutor_target = PickPin(name);
//     eval steps down by one per position so the playout beyond the horizon takes the provider's front (ORDER only).
//   * HUMAN play: offered while either player's hand holds something to take, the plan's target defaulting to the
//     opponent and asked again at resolution over both players (never pruned to the opponent); a reveal-and-choose
//     card carries one named variant per eligible opposing card, re-asked at resolution (the tutor shape).
//   * Thoughtseize at 2 life or less with own death live: not offered autonomously (CastLoseLifeWouldKill, the Grim
//     Tutor dominance).
template <class ActionT>
inline void ExpandTargetedDiscardCast(const GameState& state, const ActionT& base, bool human, bool admit_self,
                                      std::vector<ActionT>& out)
{
    const CardDefinition& def = *base.def;
    const int me = state.active_player_index;
    const int opp = 1 - me;
    auto holds = [&](int who)
    {
        const int skip = who == me ? base.hand_index : -1;
        if (IsRevealPick(def.params)) { return !RevealPickNames(state, who, def, skip).empty(); }
        return DiscardableCount(state, who, skip) > 0;
    };
    // 8 Rack R8-B: an OWNER-CHOICE card has no pick axis when the opponent chooses (its model decides: one variant); a
    // SELF target is OUR choice, so one variant per distinct name multiset of size min(N, hand) (same-name copies are
    // interchangeable: a sound fold; the order of one resolution's discards is unobservable), plus -- with the unless-
    // artifact alternative -- one variant per distinct artifact name. Provider ORDER: hand ranking order of the names.
    if (IsOwnerChoice(def.params) && !human)
    {
        for (const int who : { opp, me })
        {
            if (who == me && !admit_self) { continue; }
            if (!holds(who)) { continue; }
            if (who == opp)
            {
                ActionT v = base;
                v.player_target = static_cast<decltype(v.player_target)>(1);
                out.push_back(std::move(v));
                continue;
            }
            std::vector<std::pair<std::string, int>> avail;
            std::vector<std::string> arts;
            const std::vector<Card>& hand = state.players[static_cast<std::size_t>(me)].hand;
            int hand_n = 0;
            for (int i = 0; i < static_cast<int>(hand.size()); ++i)
            {
                const Card& c = hand[static_cast<std::size_t>(i)];
                if (i == base.hand_index || c.m_is_staged) { continue; }
                ++hand_n;
                const std::string nm = c.m_name.str();
                auto it = std::find_if(avail.begin(), avail.end(), [&](const auto& e) { return e.first == nm; });
                if (it == avail.end()) { avail.push_back({ nm, 1 }); } else { ++it->second; }
                if (def.params.discard_owner_choice_unless_artifact && HandCardIsArtifactFront(c)
                    && std::find(arts.begin(), arts.end(), nm) == arts.end()) { arts.push_back(nm); }
            }
            const int k = std::min(def.params.target_player_discards_owner_choice, hand_n);
            std::vector<int> take(avail.size(), 0);
            int ord = 0;
            std::function<void(std::size_t, int)> rec = [&](std::size_t from, int left)
            {
                if (left == 0)
                {
                    std::vector<std::string> names;
                    for (std::size_t q = 0; q < avail.size(); ++q) { for (int r = 0; r < take[q]; ++r) { names.push_back(avail[q].first); } }
                    ActionT v = base;
                    v.player_target = static_cast<decltype(v.player_target)>(0);
                    v.tutor_target  = OwnerPickPin(names, false);
                    v.eval          = base.eval - ord++;
                    out.push_back(std::move(v));
                    return;
                }
                for (std::size_t q = from; q < avail.size(); ++q)
                {
                    if (take[q] >= avail[q].second) { continue; }
                    ++take[q];
                    rec(q, left - 1);
                    --take[q];
                }
            };
            // With an artifact in hand the alternative is the target's choice too (both branches are ours to search).
            if (k > 0) { rec(0, k); }
            for (const std::string& a : arts)
            {
                ActionT v = base;
                v.player_target = static_cast<decltype(v.player_target)>(0);
                v.tutor_target  = OwnerPickPin({ a }, true);
                v.eval          = base.eval - ord++;
                out.push_back(std::move(v));
            }
        }
        return;
    }
    if (human)
    {
        // The plan's default target is the OPPONENT (a viewer search-from-here, which has no chooser, must never
        // resolve a discard at ourselves by default); the human may switch at resolution. A reveal-and-choose card also
        // carries one named variant per eligible opposing card, the tutor shape (named plan variants, re-asked at
        // resolution with the plan's pick preselected), so a viewer search still branches over the pick.
        if (!holds(opp) && !holds(me)) { return; }
        const std::vector<std::string> names = IsRevealPick(def.params) ? RevealPickNames(state, opp, def)
                                                                        : std::vector<std::string>{};
        if (names.empty())
        {
            ActionT v = base;
            v.player_target = static_cast<decltype(v.player_target)>(1);
            out.push_back(std::move(v));
            return;
        }
        for (std::size_t k = 0; k < names.size(); ++k)
        {
            ActionT v = base;
            v.player_target = static_cast<decltype(v.player_target)>(1);
            v.tutor_target  = PickPin(names[k]);
            v.eval          = base.eval - static_cast<int>(k);
            out.push_back(std::move(v));
        }
        return;
    }
    if (CastLoseLifeWouldKill(state, me, def)) { return; }
    for (const int who : { opp, me })
    {
        if (who == me && !admit_self) { continue; }
        if (!holds(who))
        {
            // DUEL HIDDEN HAND (H4): the opponent's hand here is a SAMPLE of a hand we have not seen. Its count is public,
            // so a count of 0 is the sound no-op fold; but a sample with nothing eligible is one possible world, and the
            // cast is legal and decided before the reveal: the unpinned WHIFF cast keeps the decision on every sample.
            if (who == opp && IsRevealPick(def.params) && DuelRecvHand(state) && DuelHiddenHandOn()
                && DiscardableCount(state, opp) > 0)
            {
                ActionT v = base;
                v.player_target = static_cast<decltype(v.player_target)>(1);
                out.push_back(std::move(v));
            }
            continue;
        }
        if (!IsRevealPick(def.params))
        {
            ActionT v = base;
            v.player_target = static_cast<decltype(v.player_target)>(who == me ? 0 : 1);
            out.push_back(std::move(v));
            continue;
        }
        const std::vector<std::string> names = RevealPickNames(state, who, def, who == me ? base.hand_index : -1);
        for (std::size_t k = 0; k < names.size(); ++k)
        {
            ActionT v = base;
            v.player_target = static_cast<decltype(v.player_target)>(who == me ? 0 : 1);
            v.tutor_target  = PickPin(names[k]);
            v.eval          = base.eval - static_cast<int>(k);
            out.push_back(std::move(v));
        }
    }
}

// Mind Twist's X candidates for one target (CollectActions' X branch): every X in 1..min(the target's discardable
// count, x_max). FOLDS, both sound: an X above the hand discards exactly the same cards for more mana, so it folds to
// X = hand -- UNLESS the deck reads the mana value cast (deck_reads_mv_cast: the spell's mana value is X + 1 on the
// stack), where every affordable X is kept; X = 0 discards nothing (dominated by not casting). Human play: every legal X,
// 0..x_max (the viewer is never narrowed). Empty when the target holds nothing (the no-op fold).
inline std::vector<int> RandomXCandidates(const GameState& state, int who, int skip, int x_max, bool human)
{
    std::vector<int> xs;
    if (x_max < 0) { return xs; }
    if (human)
    {
        for (int x = 0; x <= x_max; ++x) { xs.push_back(x); }
        return xs;
    }
    const int hand_n = DiscardableCount(state, who, skip);
    if (hand_n <= 0) { return xs; }
    const int top = state.deck_reads_mv_cast ? x_max : std::min(hand_n, x_max);
    for (int x = top; x >= 1; --x) { xs.push_back(x); }   // larger X first (ordering only)
    return xs;
}

}  // namespace oppdiscard
