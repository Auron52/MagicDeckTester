#include "LandfallElementalsDuel.h"
// Landfall Elementals duel overrides (see LandfallElementalsDuel.h). The out-of-line DuelName() anchors the class's
// vtable in this file.
#include "../../cards/CardDatabase.h"
#include "../../core/GameState.h"

#include <algorithm>

const char* LandfallElementalsDuel::DuelName() const { return "LandfallElementalsDuel"; }

std::string LandfallElementalsDuel::DuelMulliganKey() const
{
    return DuelBase<LandfallElementalsProvider>::DuelMulliganKey() + "|" + Opp().Key();
}

// R2-58 / USER ruling 10. The goldfish Harbinger rule (LandfallElementalsProvider::TutorCandidates) never offers Fury
// or Foundation Breaker -- LFE's only answers. In the duel each is APPENDED (a restriction relaxed; the search still
// scores every admitted target and the decline) "in the specific situations where they are good":
//   * Fury (etb_damage_divided_creatures)  <=> the opponent "plays small creatures": the profile's small_creatures bit,
//     or (the Q6 reading of the same words, ruling 5) an opposing creature with toughness <= 2 on the battlefield now
//     (Opalescence bodies count);
//   * Foundation Breaker (etb_destroy_artifact_enchantment_optional) <=> the opponent "relies on certain Artifacts or
//     Enchantments": the profile's relies_on_art_ench bit.
// Classified by params, never by name. A list the goldfish already returned whole (rule off, MTG_UNPRUNE=tutor, or its
// never-a-whiff fallback) already holds them: nothing to add.
std::vector<std::string> LandfallElementalsDuel::TutorCandidates(const GameState& s, int controller,
                                                                 const CardParams& pp) const
{
    std::vector<std::string> out = LandfallElementalsProvider::TutorCandidates(s, controller, pp);
    const bool harbinger = !pp.wish_from_sideboard && !pp.tutor_from_graveyard && pp.tutor_to_top
        && std::find(pp.tutor_types.begin(), pp.tutor_types.end(), "Elemental") != pp.tutor_types.end();
    if (!harbinger) { return out; }
    bool small = Opp().small_creatures;
    for (const Permanent& p : s.battlefield)
    {
        if (small) { break; }
        if (p.controller_index == controller || p.def_absent) { continue; }
        if ((p.card.IsCreature() || p.is_animated) && p.EffectiveToughness() <= 2) { small = true; }
    }
    const bool art_ench = Opp().relies_on_art_ench;
    if (!small && !art_ench) { return out; }
    const std::vector<std::string> all = GenericProvider::TutorCandidates(s, controller, pp);
    for (const std::string& c : all)
    {
        if (std::find(out.begin(), out.end(), c) != out.end()) { continue; }
        const CardDefinition* d = CardDatabase::Instance().Lookup(c);
        if (d == nullptr) { continue; }
        if ((small && d->params.etb_damage_divided_creatures > 0)
            || (art_ench && d->params.etb_destroy_artifact_enchantment_optional))
        { out.push_back(c); }
    }
    return out;
}
