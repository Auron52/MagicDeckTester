import sys
p = sys.argv[1]
s = open(p).read()
old = '''        ab.effect == "exile_all_opponent_artifacts_creatures"
                                               ? ("at " + std::to_string(ab.amount)
                                                  + "+ life over starting: exile Ajani and your opponents' artifacts and creatures") :
                                                 ab.effect;'''
new = '''        ab.effect == "exile_all_opponent_artifacts_creatures"
                                               ? ("at " + std::to_string(ab.amount)
                                                  + "+ life over starting: exile Ajani and your opponents' artifacts and creatures") :
        ab.effect == "animate_target_noncreature_artifact_mv"
                                               ? "until your next turn, up to one target noncreature artifact becomes an "
                                                 "artifact creature with P/T equal to its mana value" :
        ab.effect == "wish_artifact_or_own_exile"
                                               ? "put an artifact card you own from outside the game or face-up exile into your hand" :
                                                 ab.effect;'''
assert s.count(old) == 1
s = s.replace(old, new)
old2 = '''    return walker_name + ": " + LoyaltyAbilityText(d->params.loyalty_abilities[ability_index]);
}
'''
new2 = '''    return walker_name + ": " + LoyaltyAbilityText(d->params.loyalty_abilities[ability_index]);
}

// P16: the part of a loyalty action that the ability text does not say -- which searched VARIANT it is -- for an
// ability whose variants are not board targets (those are re-asked at resolution). Karn, the Great Creator's +1 is
// "up to one" target: its zero-target variant must read differently from the targeted one, or the line checker's
// dedup folds the two. Its -2 is one variant per wished NAME plus the decline. Empty for every other ability, so
// every existing label is unchanged.
inline std::string LoyaltyVariantSuffix(const std::string& walker_name, int ability_index, int enchant_target,
                                        const std::string& tutor_target)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(walker_name);
    if (!d || ability_index < 0
        || ability_index >= static_cast<int>(d->params.loyalty_abilities.size()))
    { return std::string(); }
    const std::string& e = d->params.loyalty_abilities[static_cast<std::size_t>(ability_index)].effect;
    if (e == "animate_target_noncreature_artifact_mv" && enchant_target == 0) { return " -- no target"; }
    if (e == "wish_artifact_or_own_exile")
    {
        if (tutor_target.empty()) { return " -- reveal nothing"; }
        if (tutor_target.rfind("EX:", 0) == 0) { return " -- " + tutor_target.substr(3) + " (from exile)"; }
        return " -- " + tutor_target + " (from outside the game)";
    }
    return std::string();
}
'''
assert s.count(old2) == 1
s = s.replace(old2, new2)
old3 = '''inline bool NissaAnimateTargetLegal(const GameState& s, int controller, const Permanent& q);
'''
new3 = '''inline bool NissaAnimateTargetLegal(const GameState& s, int controller, const Permanent& q);
// P16 Karn, the Great Creator (defined beside NissaAnimateTargetLegal): the +1's target legality and the -2's
// searched pins.
inline bool KarnAnimateTargetLegal(const GameState& s, int controller, const Permanent& q);
inline std::vector<std::string> KarnWishPins(const GameState& s, int controller);
inline void ResolveKarnWish(GameState& s, int controller, const std::string& pin, const std::string& walker);
'''
assert s.count(old3) == 1
s = s.replace(old3, new3)
open(p, 'w').write(s)
