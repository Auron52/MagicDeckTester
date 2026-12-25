#pragma once
// PROTECTION FROM A CARD TYPE (Serra's Emissary, Wild Pair B4, 2026-12-25; CR 702.16). "As this creature enters, choose
// a card type. You and creatures you control have protection from the chosen card type." The choice is locked on the
// permanent (Permanent::chosen_card_type_p1, made in FireOwnEtbTriggersBody); these helpers are its ONLY readers.
//
// WHAT IS MODELLED (the readers -- keep TypeProtectionObserverTypes below in step with this list):
//   * DAMAGE to the protected PLAYER from a source of the chosen type is prevented (CR 702.16e): the land / permanent
//     tap self-damage chokepoint EffectiveTapSelfDamage (LandAbilityLoss.h) returns 0 for a source whose types meet
//     the mask -- Ancient Tomb's 2 with Land chosen -- so every tap site deals nothing and the mana solver prices the
//     source as painless. A life PAYMENT (tap_is_life_payment) is not damage and is never prevented; nothing is
//     prevented while damage can't be prevented (DamageCantBePreventedNow).
//   * TARGETING (CR 702.16b): a protected creature is not a legal target of an ability from a source of the type --
//     every targeted reader that passes its SOURCE: Ashen Rider's enter / dies exile (CastTriggerPermanentTargetLegal's
//     `source`, PermanentProtectedFromSource(state, ...)), the target pumps (TapTargetPumpTargetLegalFor and the
//     enumeration / key sites: Rhonas, Nylea, Kessig Wolf Run) and the land fight (Contested Cliffs). The protected
//     PLAYER cannot be targeted either; no ability that targets a player reads it (none targets us in any list that
//     holds the Emissary: Hunted Horror targets the OPPONENT).
//   * NOT MODELLED (inert against the goldfish, disclosed on the card): blocking (the opponent never blocks), damage
//     to our creatures (nothing damages them), enchanting / equipping (no Aura / Equipment in the list), and targeting
//     by a reader that passes no source (the Ulamogs' cast triggers -- no list holds both).
//
// GATED on the deck constant GameState::deck_has_type_protection: every deck without the Emissary pays one bool test.
#include <cctype>
#include <string>
#include "GameState.h"
#include "../cards/CardDatabase.h"

// "Players can't gain life" / "Damage can't be prevented": Skullcrack's THIS-TURN flags, or Sunspine
// Lynx's STATIC forms while one is on the battlefield (CardParams::static_players_cant_gain_life /
// static_damage_cant_be_prevented). The static is read live, so it ends the moment the Lynx leaves.
// The walk is gated on the deck constant GameState::deck_has_static_life_locks (default true = scan), so
// every deck without the card pays one bool test -> byte-identical.
inline bool StaticLifeLockOnBattlefield(const GameState& state, bool want_no_gain)
{
    if (!state.deck_has_static_life_locks) { return false; }
    for (const Permanent& p : state.battlefield)
    {
        if (p.def_absent || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (want_no_gain ? d->params.static_players_cant_gain_life : d->params.static_damage_cant_be_prevented)
        { return true; }
    }
    return false;
}
inline bool PlayersCantGainLifeNow(const GameState& state)
{ return state.players_cant_gain_life_this_turn || StaticLifeLockOnBattlefield(state, true); }
inline bool DamageCantBePreventedNow(const GameState& state)
{ return state.damage_cant_be_prevented_this_turn || StaticLifeLockOnBattlefield(state, false); }

// The nine card types (the Emissary's rulings: artifact, battle, creature, enchantment, instant, kindred, land,
// planeswalker, sorcery), as CardType ordinals (Card.h: Land, Creature, Instant, Sorcery, Enchantment, Artifact,
// Planeswalker, Battle, Kindred).
constexpr int kCardTypeCount = 9;
inline const char* CardTypeName(int t)
{
    static const char* const kNames[kCardTypeCount] =
        { "Land", "Creature", "Instant", "Sorcery", "Enchantment", "Artifact", "Planeswalker", "Battle", "Kindred" };
    return (t >= 0 && t < kCardTypeCount) ? kNames[t] : "?";
}
// Case-insensitive name -> ordinal; "tribal" is the old name of kindred. -1 = not a card type.
inline int CardTypeFromName(const std::string& name)
{
    std::string n;
    for (char c : name) { n.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c)))); }
    if (n == "tribal") { n = "kindred"; }
    for (int t = 0; t < kCardTypeCount; ++t)
    {
        std::string k = CardTypeName(t);
        for (char& c : k) { c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
        if (k == n) { return t; }
    }
    return -1;
}

// The card types (Card::Bit(CardType) mask) `player` has protection from: the chosen type of every Emissary that
// player controls. 0 for every deck without one (the stamp) and for a board without one.
inline std::uint32_t TypeProtectionMask(const GameState& s, int player)
{
    if (!s.deck_has_type_protection) { return 0; }
    std::uint32_t m = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.chosen_card_type_p1 == 0 || p.controller_index != player || p.pay_sac_eaten) { continue; }
        const int t = p.ChosenCardType();
        if (t >= 0 && t < kCardTypeCount) { m |= Card::Bit(static_cast<CardType>(t)); }
    }
    return m;
}
// Does `player` have protection from a source whose card types are `source_types`? (A source with several types --
// an artifact creature -- has each, so protection from any one of them applies.)
inline bool PlayerProtectedFromSourceTypes(const GameState& s, int player, std::uint32_t source_types)
{
    return source_types != 0 && (TypeProtectionMask(s, player) & source_types) != 0;
}
// Is permanent `q` -- a creature (an animated permanent is one) -- protected from a source with `source_types` by an
// Emissary its controller controls? Only creatures are covered ("creatures you control").
inline bool CreatureProtectedFromSourceTypes(const GameState& s, const Permanent& q, std::uint32_t source_types)
{
    if (source_types == 0 || !s.deck_has_type_protection || !(q.card.IsCreature() || q.is_animated)) { return false; }
    return (TypeProtectionMask(s, q.controller_index) & source_types) != 0;
}

// THE OBSERVERS (the identity fold of the Emissary's menu, FireOwnEtbTriggersBody): the card types for which some
// source in the game is READ by a modelled protection reader above -- a tap self-damage source that is not a life
// payment (the damage reader), or a source of a targeted ability that passes its source (Ashen Rider's exile, the
// target pumps, the land fight). A type no observer has is read by nothing, so choosing it plays exactly like
// choosing any other such type: the engine folds them into ONE representative (sound identity fold, default ON).
// Add a new reader's source params here in the same change, or the fold would merge a type it can see.
inline std::uint32_t TypeProtectionObserverTypes(const CardDefinition& d)
{
    const CardParams& p = d.params;
    const bool damage = p.tap_self_damage > 0 && !p.tap_is_life_payment;
    const bool targets = p.etb_exile_target_permanent > 0 || p.dies_exile_target_permanent > 0
        || p.tap_target_pump_cost.has_value() || p.target_pump_cost.has_value() || p.tap_fight_cost.has_value();
    return (damage || targets) ? d.card.m_type_mask : 0u;
}
// ...over every card of the game a source could come from: the battlefield (both sides) and `player`'s library,
// hand, graveyard and the shared exile. (The opponent never casts, so its hidden cards never become sources; a
// token carries no definition and so no reader.) Cheap: read once per Emissary entry and once per fan node.
inline std::uint32_t TypeProtectionObservedTypes(const GameState& s, int player)
{
    std::uint32_t m = 0;
    const CardDatabase& db = CardDatabase::Instance();
    auto add = [&](const Card& c)
    {
        if (const CardDefinition* d = db.LookupCached(c)) { m |= TypeProtectionObserverTypes(*d); }
    };
    for (const Permanent& q : s.battlefield) { if (!q.def_absent) { add(q.card); } }
    if (player >= 0 && player < static_cast<int>(s.players.size()))
    {
        const Player& pl = s.players[static_cast<std::size_t>(player)];
        for (const Card& c : pl.library)   { add(c); }
        for (const Card& c : pl.hand)      { add(c); }
        for (const Card& c : pl.graveyard) { add(c); }
    }
    for (const Card& c : s.exile) { add(c); }
    return m;
}
// THE PREDICATE behind WildPairProvider::CardTypeProtectionOrder's drop (2d review RISK 6, B6a): is every LAND-typed
// protection observer among the same cards a pure damage-to-its-controller source (tap_self_damage, not a life payment)
// that targets nothing? Then protection from Land only prevents that damage to us (and can block no useful targeting of
// ours), so Land weakly dominates the folded inert type. False as soon as a land-typed TARGETING source (Kessig Wolf
// Run's tap_target_pump_cost, Contested Cliffs' tap_fight_cost, ...) can be a source in this game.
inline bool TypeProtectionLandObserversOnlyHurtUs(const GameState& s, int player)
{
    const CardDatabase& db = CardDatabase::Instance();
    const std::uint32_t land_bit = Card::Bit(CardType::Land);
    bool ok = true;
    auto check = [&](const Card& c)
    {
        if (!ok) { return; }
        const CardDefinition* d = db.LookupCached(c);
        if (d == nullptr || (TypeProtectionObserverTypes(*d) & land_bit) == 0) { return; }
        const CardParams& p = d->params;
        const bool targets = p.etb_exile_target_permanent > 0 || p.dies_exile_target_permanent > 0
            || p.tap_target_pump_cost.has_value() || p.target_pump_cost.has_value() || p.tap_fight_cost.has_value();
        if (targets || !(p.tap_self_damage > 0 && !p.tap_is_life_payment)) { ok = false; }
    };
    for (const Permanent& q : s.battlefield) { if (!q.def_absent) { check(q.card); } }
    if (player >= 0 && player < static_cast<int>(s.players.size()))
    {
        const Player& pl = s.players[static_cast<std::size_t>(player)];
        for (const Card& c : pl.library)   { check(c); }
        for (const Card& c : pl.hand)      { check(c); }
        for (const Card& c : pl.graveyard) { check(c); }
    }
    for (const Card& c : s.exile) { check(c); }
    return ok;
}
// THE ENGINE MENU (before the provider): every observed type in CardType order, then -- when some type is unobserved
// -- ONE representative of the unobserved ones (the first in CardType order). Ordinals.
inline std::vector<int> TypeProtectionEngineMenu(const GameState& s, int player, int* inert_rep = nullptr)
{
    const std::uint32_t seen = TypeProtectionObservedTypes(s, player);
    std::vector<int> menu;
    int rep = -1;
    for (int t = 0; t < kCardTypeCount; ++t)
    {
        if (seen & Card::Bit(static_cast<CardType>(t))) { menu.push_back(t); }
        else if (rep < 0) { rep = t; }
    }
    if (rep >= 0) { menu.push_back(rep); }
    if (inert_rep) { *inert_rep = rep; }
    return menu;
}
