#pragma once
// P4 (control decks, = R6 of docs/design/duel-control-response-architecture.md section 8): THE MODAL MODE-MASK, the
// dependency-free half. A "choose one / two / one or more" spell lists its modes in PRINTED order in
// CardParams::modal_modes; a cast chooses a SUBSET of them (CR 700.2) plus one target per targeted mode (CR 601.2c),
// and that choice is a ModalPlan. It rides the plan Action (TurnSolver.h), the cast riders (CastRiders), the
// executor's StackEntry and the duel options' closures, so the executor (EffectHandler) and the rollout (apply_one)
// resolve the SAME plan through the one shared resolver (core/ModalSpell.h: ResolveModalSpell) -- lockstep.
// The enumerator (EnumerateModalPlans) and the resolver live in core/ModalSpell.h, which needs SpellEffects.h; this
// header holds only the enum and the POD so CardDatabase.h, GameState.h and TurnSolver.h can carry it.
#include <array>
#include <cstdint>
#include <string>

// Every mode a modal card may list (cards.json "modal_modes": the enumerator's NAME string, e.g. "CounterSpell").
// An unknown string is a LOAD ERROR (CardDatabase throws: fail closed).
enum class ModalMode : std::uint8_t
{
    CounterSpell,                 // "Counter target spell." (Cryptic, Archmage's Charm, Sublime)
    CounterSpellThatTargetsYou,   // "Counter target spell that targets you." (Dawn Charm)
    CounterAbility,               // "Counter target activated or triggered ability." (Sublime)
    BouncePermanent,              // "Return target permanent to its owner's hand." (Cryptic)
    BounceNonland,                // "Return target nonland permanent to its owner's hand." (Sublime)
    TapAllOppCreatures,           // "Tap all creatures your opponents control." (Cryptic; untargeted)
    YouDraw,                      // "Draw a card." (Cryptic; CardParams::modal_you_draw cards, untargeted)
    TargetPlayerDraws,            // "Target player draws N." (Charm 2, Sublime 1; CardParams::modal_target_player_draws)
    TokenCopyOwnCreature,         // "Create a token that's a copy of target creature you control." (Sublime)
    GainControlNonlandMvLe,       // "Gain control of target nonland permanent with MV N or less." (Charm; modal_steal_max_mv)
    PreventAllCombatDamage,       // "Prevent all combat damage that would be dealt this turn." (Dawn Charm; untargeted)
    RegenerateTargetCreature,     // "Regenerate target creature." (Dawn Charm; needs P9's shield -- see ModalSpell.h)
    DrawCardsLoseLife,            // "You draw N cards and you lose M life." (Promise of Power; untargeted)
    CreateTokenPtEqualsHandSize,  // "Create an X/X ... token, where X is the number of cards in your hand." (Promise)
    ExileAllArtifacts,            // Farewell's four untargeted modes (P2's exile bodies, ported: ModalSpell.h)
    ExileAllCreatures,
    ExileAllEnchantments,
    ExileAllGraveyards,
    // W1-6 (Drown in Dreams): the {X} modes. X is the CAST's chosen_x (Action::chosen_x / StackEntry::chosen_x, keyed
    // #XV), passed to ResolveModalSpell; the target is a player (tgt 0 = the caster, 1 = the caster's opponent).
    TargetPlayerDrawsX,           // "Target player draws X cards."
    TargetPlayerMillsX,           // "Target player mills N times X cards." (CardParams::modal_mill_x_multiplier)
    // Austere Command (Indestructible Control, 2026-12-28): four untargeted DESTROY-ALL modes, choose two. Each is a
    // P2 destroy (DestroyAllTogether: indestructible stays, a regeneration shield saves, tokens cease to exist, every
    // creature DIES), applied in printed order (CR 700.2 / 608.2c). The MV cut reads each creature's mana value as the
    // spell resolves (CR 202.3: a token that is not a copy, and a land, have MV 0; a copy has its original's MV).
    DestroyAllArtifacts,          // "Destroy all artifacts."
    DestroyAllEnchantments,       // "Destroy all enchantments."
    DestroyAllCreaturesMvLe3,     // "Destroy all creatures with mana value 3 or less."
    DestroyAllCreaturesMvGe4,     // "Destroy all creatures with mana value 4 or greater."
};

// The longest printed mode list a card may carry (Sublime Epiphany has five). CardDatabase throws above it.
inline constexpr int kMaxModalModes = 6;

// ONE CAST'S CHOICE. `mask` bit i = the card's modal_modes[i] is chosen. `tgt[i]` = mode i's target, meaningful only
// for a chosen TARGETED mode:
//   * a permanent mode (bounce, token copy, gain control, regenerate): the target's card.m_number in the state the
//     plan was enumerated on (a duel projection's number in the active side's state);
//   * TargetPlayerDraws (and W1-6's TargetPlayerDrawsX / TargetPlayerMillsX): 0 = the caster, 1 = the caster's opponent
//     (relative, so it survives the duel's two states);
//   * a counter mode: 0 = the window's object (the spell the window opened on; the duel driver counters it through
//     Option::counter -- the resolver never touches the stack). Ability objects (CounterAbility) have no window yet.
// mask == 0 = no plan (every non-modal cast, and an unpinned modal cast: ModalSpell.h's resolution default).
struct ModalPlan
{
    std::uint8_t mask = 0;
    std::array<int, kMaxModalModes> tgt{};

    bool Empty() const { return mask == 0; }
    bool Has(int i) const { return i >= 0 && i < kMaxModalModes && (mask & (1u << i)) != 0; }
    bool operator==(const ModalPlan&) const = default;
};

// The cards.json spelling of each mode (the enum's own name). Returns false for an unknown string.
inline bool ParseModalMode(const std::string& s, ModalMode& out)
{
    static constexpr struct { const char* name; ModalMode m; } kNames[] = {
        { "CounterSpell", ModalMode::CounterSpell },
        { "CounterSpellThatTargetsYou", ModalMode::CounterSpellThatTargetsYou },
        { "CounterAbility", ModalMode::CounterAbility },
        { "BouncePermanent", ModalMode::BouncePermanent },
        { "BounceNonland", ModalMode::BounceNonland },
        { "TapAllOppCreatures", ModalMode::TapAllOppCreatures },
        { "YouDraw", ModalMode::YouDraw },
        { "TargetPlayerDraws", ModalMode::TargetPlayerDraws },
        { "TokenCopyOwnCreature", ModalMode::TokenCopyOwnCreature },
        { "GainControlNonlandMvLe", ModalMode::GainControlNonlandMvLe },
        { "PreventAllCombatDamage", ModalMode::PreventAllCombatDamage },
        { "RegenerateTargetCreature", ModalMode::RegenerateTargetCreature },
        { "DrawCardsLoseLife", ModalMode::DrawCardsLoseLife },
        { "CreateTokenPtEqualsHandSize", ModalMode::CreateTokenPtEqualsHandSize },
        { "ExileAllArtifacts", ModalMode::ExileAllArtifacts },
        { "ExileAllCreatures", ModalMode::ExileAllCreatures },
        { "ExileAllEnchantments", ModalMode::ExileAllEnchantments },
        { "ExileAllGraveyards", ModalMode::ExileAllGraveyards },
        { "TargetPlayerDrawsX", ModalMode::TargetPlayerDrawsX },   // W1-6
        { "TargetPlayerMillsX", ModalMode::TargetPlayerMillsX },   // W1-6
        { "DestroyAllArtifacts", ModalMode::DestroyAllArtifacts },             // Austere Command
        { "DestroyAllEnchantments", ModalMode::DestroyAllEnchantments },
        { "DestroyAllCreaturesMvLe3", ModalMode::DestroyAllCreaturesMvLe3 },
        { "DestroyAllCreaturesMvGe4", ModalMode::DestroyAllCreaturesMvGe4 },
    };
    for (const auto& n : kNames) { if (s == n.name) { out = n.m; return true; } }
    return false;
}

// Does mode `m` take a target (CR 115.1)? The untargeted modes never make a spell fizzle (CR 608.2b).
inline bool ModalModeTargeted(ModalMode m)
{
    switch (m)
    {
        case ModalMode::CounterSpell:
        case ModalMode::CounterSpellThatTargetsYou:
        case ModalMode::CounterAbility:
        case ModalMode::BouncePermanent:
        case ModalMode::BounceNonland:
        case ModalMode::TargetPlayerDraws:
        case ModalMode::TokenCopyOwnCreature:
        case ModalMode::GainControlNonlandMvLe:
        case ModalMode::RegenerateTargetCreature:
        case ModalMode::TargetPlayerDrawsX:   // W1-6: target player
        case ModalMode::TargetPlayerMillsX: return true;
        default: return false;
    }
}
// Is mode `m` one of Austere Command's destroy-all modes (the pre-float axis, the sweeper readers)?
inline bool ModalModeDestroysAll(ModalMode m)
{
    return m == ModalMode::DestroyAllArtifacts || m == ModalMode::DestroyAllEnchantments
        || m == ModalMode::DestroyAllCreaturesMvLe3 || m == ModalMode::DestroyAllCreaturesMvGe4;
}
inline bool ModalModeCounters(ModalMode m)
{
    return m == ModalMode::CounterSpell || m == ModalMode::CounterSpellThatTargetsYou || m == ModalMode::CounterAbility;
}

// The plan's signature text / hash (TurnSolver's plan signatures, fold keys and labels): the mask, then each chosen
// mode's non-zero target. Two plans with equal keys are the same play.
inline std::string ModalPlanKey(const ModalPlan& p)
{
    std::string k = std::to_string(static_cast<int>(p.mask));
    for (int i = 0; i < kMaxModalModes; ++i)
    {
        if (p.Has(i) && p.tgt[static_cast<std::size_t>(i)] != 0)
        { k += ":" + std::to_string(i) + "=" + std::to_string(p.tgt[static_cast<std::size_t>(i)]); }
    }
    return k;
}
inline std::uint64_t ModalPlanHash(const ModalPlan& p)
{
    std::uint64_t h = 1469598103934665603ull ^ p.mask;
    h *= 1099511628211ull;
    for (int i = 0; i < kMaxModalModes; ++i)
    {
        h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.Has(i) ? p.tgt[static_cast<std::size_t>(i)] : 0));
        h *= 1099511628211ull;
    }
    return h;
}
