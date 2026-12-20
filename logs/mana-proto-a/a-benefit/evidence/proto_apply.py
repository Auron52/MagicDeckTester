import sys
p=sys.argv[1]
s=open(p).read()
def rep(old,new,count=1):
    global s
    n=s.count(old)
    assert n==count, (n,old[:80])
    s=s.replace(old,new)

HELPER = r'''
// SAME-PLAN HASTE SUPPLY (MTG_SAME_PLAN_HASTE_SEQ, DEFAULT ON; =0 -> as before). Prototype (a-benefit study,
// 2026-12-20). Two shapes the enumerator's flat gate under-prices -- both a mana creature cast THIS plan that taps
// the turn it lands -- and nothing rescued them, so the lines were unfindable at every budget (mana-oracle ENUM-GAP;
// prototype A's augment found them, the source of most of its Elves gain):
//   (1) a static haste GRANT cast earlier in the same plan (Concordant Crossroads: grants_haste over all creatures
//       or a covered subtype). The rock stamp (CollectActions' hasted-creature branch) credits the BOARD's lords
//       only, so "Crossroads, Priest, Visionary" read as if the Priest made nothing;
//   (2) a hasted SCALED dork (Priest of Titania, Elvish Archdruid) after the plan's other counted creatures: the
//       stamp is ScaledDorkEntryYield (board count plus itself), a lower bound, so "Mystic, Priest, Visionary"
//       under a board Crossroads was priced one short.
// The value is an UPPER bound on what those dorks add beyond their stamps for the selection `sel` (nullptr = every
// candidate, the odometer's bound). > 0 marks the subset as interacting: SubsetPayableSequential, which pays each
// cast in order on a real board, is the arbiter (rescue-only), so an over-estimate only costs a walk.
static bool SamePlanHasteSeqOn()
{
    static const bool on = EnvOn("MTG_SAME_PLAN_HASTE_SEQ", true);
    return on;
}
static bool PlanGrantCoversDork(const CardDefinition& g, const CardDefinition& d)
{
    if (!g.params.grants_haste) { return false; }
    if (g.params.affects_all_creatures) { return true; }
    for (const std::string& sub : g.params.subtypes_affected)
    { for (const std::string& ds : d.card.m_subtypes) { if (sub == ds) { return true; } } }
    return false;
}
static int SamePlanHasteSupply(const GameState& state, const std::vector<Action>& cands, const std::vector<int>* sel)
{
    if (!SamePlanHasteSeqOn() || !RockRampEnumEnabled() || !HasteDorkCastCreditOn()) { return 0; }
    const int me = state.active_player_index;
    const std::size_t n = sel != nullptr ? sel->size() : cands.size();
    auto at = [&](std::size_t i) -> const Action&
    { return cands[sel != nullptr ? static_cast<std::size_t>((*sel)[i]) : i]; };
    int supply = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const Action& a = at(i);
        if (a.kind != Action::Kind::CastFromHand || a.def == nullptr) { continue; }
        const CardDefinition& d = *a.def;
        if (!d.card.IsCreature() || (d.tmpl != CardTemplate::ManaDork && !d.params.mana_rock)
            || d.params.enters_tapped || d.params.gy_land_exile_mana
            || d.params.mana_per_life_gained || d.params.mana_per_own_power) { continue; }
        const bool board_haste = d.card.HasKeyword(Keyword::Haste) || HasHasteFromLords(d.card, state.battlefield, me);
        bool plan_grant = false;
        for (std::size_t k = 0; !board_haste && !plan_grant && k < n; ++k)
        {
            if (k == i) { continue; }
            const Action& g = at(k);
            plan_grant = g.kind == Action::Kind::CastFromHand && g.def != nullptr && PlanGrantCoversDork(*g.def, d);
        }
        if (!board_haste && !plan_grant) { continue; }
        int y = ManaProducedPerTap(d);
        if (IsScaledManaDork(d))
        {
            y = ScaledDorkEntryYield(state, me, d);
            for (std::size_t k = 0; k < n; ++k)
            {
                if (k == i) { continue; }
                const Action& c = at(k);
                if (c.kind == Action::Kind::CastFromHand && c.def != nullptr && c.def->card.IsCreature()
                    && ScaledDorkCountsCard(c.def->card, d.params)) { ++y; }
            }
        }
        const int extra = y - static_cast<int>(a.rock_mana.Total());
        if (extra > 0) { supply += extra; }
    }
    return supply;
}
'''
rep("static int DorkGrowthXPotential(const GameState& state, int skip)\n",
    HELPER + "static int DorkGrowthXPotential(const GameState& state, int skip)\n")
rep("    int pending_enter_haste_bound = 0;\n",
    "    int pending_enter_haste_bound = 0;\n    const int plan_haste_bound = SamePlanHasteSupply(state, cands, nullptr);   // SAME-PLAN HASTE SUPPLY\n")
rep("    haste_unlock_bound += pending_enter_haste_bound;\n",
    "    haste_unlock_bound += pending_enter_haste_bound;\n    haste_unlock_bound += plan_haste_bound;\n")
rep("                pending_enter_haste = watcher && dork;\n            }\n",
    "                pending_enter_haste = watcher && dork;\n            }\n"
    "            const int plan_haste_sel = plan_haste_bound > 0 ? SamePlanHasteSupply(state, cands, &sel) : 0;\n"
    "            const bool pending_plan_haste = plan_haste_sel > 0;\n")
rep("                                                 || pending_enter_haste || pending_devotion_growth\n",
    "                                                 || pending_enter_haste || pending_plan_haste || pending_devotion_growth\n")
rep("                && !pending_enter_haste && !pending_devotion_growth && !pending_put_reducer\n",
    "                && !pending_enter_haste && !pending_plan_haste && !pending_devotion_growth && !pending_put_reducer\n")
rep("                          || pending_enter_haste || pending_devotion_growth || pending_put_reducer\n",
    "                          || pending_enter_haste || pending_plan_haste || pending_devotion_growth || pending_put_reducer\n")
rep("            int ef_ceiling = static_cast<int>((credited ? eff : pool).Total()) + aura_bonus;\n",
    "            int ef_ceiling = static_cast<int>((credited ? eff : pool).Total()) + aura_bonus + plan_haste_sel;\n")
rep("!pending_noncombat_discount && !pending_enter_haste && !any_reveal_cost",
    "!pending_noncombat_discount && !pending_enter_haste && !pending_plan_haste && !any_reveal_cost")
rep("        && enter_haste_unlock.empty() && growth_bound == 0 && land_growth_bound == 0\n",
    "        && enter_haste_unlock.empty() && plan_haste_bound == 0 && growth_bound == 0 && land_growth_bound == 0\n")
rep("        watcher |= d->params.other_nontoken_enters_counter_haste > 0;\n",
    "        watcher |= d->params.other_nontoken_enters_counter_haste > 0\n"
    "                || (EnvOn(\"MTG_SAME_PLAN_HASTE_SEQ\", true) && d->params.grants_haste && d->params.affects_all_creatures);\n")
open(p,'w').write(s)
print("patched")
