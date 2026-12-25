#!/usr/bin/env python3
"""P13 commit 1: route the open-coded spell-cost-reducer predicates through CardDatabase.h's family.
Each replacement must match exactly once. Usage: c1_sites.py <tree>"""
import sys, os
tree = sys.argv[1]
TS = 'src/ai/TurnSolver.cpp'
REPL = [
# S1 EtbPutTargetReducesSpells
(TS, "{ return !t.params.reduces_spell_subtype.empty() || t.params.chooses_creature_type || !t.params.reduces_spell_color.empty(); }",
     "{ return IsGenericSpellCostReducer(t.params); }   // P13: clauses (1) (2) (4)"),
# S2 EtbPutReducerAmount
(TS, """        const int amt = (t->params.reduces_spell_color.empty() ? 0 : 1)
                      + ((!t->params.reduces_spell_subtype.empty() || t->params.chooses_creature_type)
                         ? std::max(1, t->params.reduces_spell_subtype_amount) : 0);""",
     """        const int amt = GenericSpellReductionCeiling(t->params);   // P13: the walk's per-clause steps"""),
# S3 PushEtbPutPhantoms
(TS, """        const bool reduces = with_reducers && (!t->params.reduces_spell_subtype.empty()
                                               || !t->params.reduces_spell_color.empty());""",
     """        // P13: printed-subtype and colour reducers only, as before -- a chosen-type (Incubator) or imprint (Anvil)
        // phantom has made no as-enters choice, so it discounts nothing.
        const bool reduces = with_reducers && (ReducesSpellByPrintedSubtype(t->params)
                                               || ReducesSpellByColor(t->params));"""),
# S4 CountSameTurnReducers credit lambda
(TS, """        if (!d->params.reduces_spell_subtype.empty() || d->params.chooses_creature_type)
        {
            uint16_t id;""",
     """        if (ReducesSpellBySubtype(d->params))
        {
            uint16_t id;"""),
(TS, """        if (d->params.reduces_spell_color.empty()) { return; }
        const std::string& c = d->params.reduces_spell_color;""",
     """        if (!ReducesSpellByColor(d->params)) { return; }
        const std::string& c = d->params.reduces_spell_color;"""),
# S5 supply-short proof
(TS, """            if (cp.etb_untap_lands > 0 || cp.untap_x_mana_sources
                || !cp.reduces_spell_subtype.empty() || !cp.reduces_spell_color.empty())
            { return false; }""",
     """            // P13: + the imprint reducer (Anvil); no chosen-type term, as before (see the P13 site list).
            if (cp.etb_untap_lands > 0 || cp.untap_x_mana_sources
                || ReducesSpellByPrintedSubtype(cp) || ReducesSpellByColor(cp) || ReducesSpellByImprint(cp))
            { return false; }"""),
# S6 joins_for_mana
(TS, """                                 || def.params.hinata_cost_reducer
                                 || !def.params.reduces_spell_subtype.empty()
                                 || def.params.chooses_creature_type
                                 || !def.params.reduces_spell_color.empty()""",
     """                                 || def.params.hinata_cost_reducer
                                 || IsGenericSpellCostReducer(def.params)   // P13: (1) (2) (4)"""),
# S7 UnlockOrderDfsEligible
(TS, """        if (d != nullptr && (!d->params.reduces_spell_subtype.empty() || d->params.chooses_creature_type
                             || !d->params.reduces_spell_color.empty())) { return false; }""",
     """        if (d != nullptr && IsGenericSpellCostReducer(d->params)) { return false; }   // P13"""),
# S8 payoff-prune reducer sink: Medallion-only by design
(TS, """        else if (reducer_pays && !d->params.reduces_spell_color.empty() && !d->card.IsLand())""",
     """        else if (reducer_pays && ReducesSpellByColor(d->params) && !d->card.IsLand())   // P13: colour only, by design"""),
# S9 MayPrecedeCantrip
(TS, """    if (!d->params.reduces_spell_color.empty())   { return true; }   // cost reduction (Medallions)
    if (!d->params.reduces_spell_subtype.empty()) { return true; }   // (Goblin Warchief)""",
     """    // Cost reduction: Medallions (1), Goblin Warchief (2, printed), Semblance Anvil (4). P13: no chosen-type term,
    // as before (see the P13 site list).
    if (ReducesSpellByColor(d->params) || ReducesSpellByPrintedSubtype(d->params) || ReducesSpellByImprint(d->params))
    { return true; }"""),
# S10 budget_can_grow
(TS, """            || CostFallsAsCreaturesEnter(d.params) || !d.params.reduces_spell_color.empty()
            || !d.params.reduces_spell_subtype.empty()""",
     """            || CostFallsAsCreaturesEnter(d.params) || ReducesSpellByColor(d.params)
            || ReducesSpellByPrintedSubtype(d.params) || ReducesSpellByImprint(d.params)   // P13"""),
# S11a ManaPruneBound colour bail (+ imprint, unconditional like the Medallion's)
(TS, """    { if (a.def && !a.def->params.reduces_spell_color.empty()) { return std::numeric_limits<int>::max(); } }""",
     """    { if (a.def && (ReducesSpellByColor(a.def->params) || ReducesSpellByImprint(a.def->params)))   // P13: + Anvil
      { return std::numeric_limits<int>::max(); } }"""),
# S11b ManaPruneBound subtype bail
(TS, """        { if (a.def && (!a.def->params.reduces_spell_subtype.empty()
                        || a.def->params.chooses_creature_type))
          { return std::numeric_limits<int>::max(); } }""",
     """        { if (a.def && ReducesSpellBySubtype(a.def->params))
          { return std::numeric_limits<int>::max(); } }"""),
# S12 SubtypeReducerAction
(TS, """    return a.def != nullptr && (!a.def->params.reduces_spell_subtype.empty() || a.def->params.chooses_creature_type);""",
     """    return a.def != nullptr && ReducesSpellBySubtype(a.def->params);"""),
# S13 ManaGateWouldHelp-style block
(TS, """            || (a.def && (CostFallsAsCreaturesEnter(a.def->params)
                          || !a.def->params.reduces_spell_color.empty()
                          // Subtype reducers (Dragonspeaker / Incubator) -- the missing-bail fix,
                          // see ManaPruneBound (MTG_SUBRED_BAIL).
                          || !a.def->params.reduces_spell_subtype.empty()
                          || a.def->params.chooses_creature_type))""",
     """            || (a.def && (CostFallsAsCreaturesEnter(a.def->params)
                          // The generic reducers (P13: Medallion, the subtype reducers -- the missing-bail
                          // fix, see ManaPruneBound (MTG_SUBRED_BAIL) -- and the imprint reducer).
                          || IsGenericSpellCostReducer(a.def->params)))"""),
# S14 BuildManaGateIndex t.block
(TS, """        t.block = ((a.def && (CostFallsAsCreaturesEnter(a.def->params)
                              || !a.def->params.reduces_spell_color.empty()
                              // Subtype reducers -- the missing-bail fix (MTG_SUBRED_BAIL note
                              // at ManaPruneBound); selecting one disables the gate exactly like
                              // a Medallion, since consider() credits what this term cannot.
                              || !a.def->params.reduces_spell_subtype.empty()""",
     """        t.block = ((a.def && (CostFallsAsCreaturesEnter(a.def->params)
                              // The generic reducers (P13 family: colour, subtype printed or chosen,
                              // imprint) -- the missing-bail fix (MTG_SUBRED_BAIL note at ManaPruneBound);
                              // selecting one disables the gate exactly like a Medallion, since consider()
                              // credits what this term cannot.
                              || IsGenericSpellCostReducer(a.def->params)"""),
(TS, """                              || (a.def->params.cost_less_per_cycle_or_discard > 0
                               || a.def->params.cost_less_per_opponent_noncombat_damage)
                              || a.def->params.chooses_creature_type))""",
     """                              || (a.def->params.cost_less_per_cycle_or_discard > 0
                               || a.def->params.cost_less_per_opponent_noncombat_damage)))"""),
# S15 t.red
(TS, """            t.red  = (a.def->params.reduces_spell_color.empty() ? 0 : 1)
                   + ((!a.def->params.reduces_spell_subtype.empty() || a.def->params.chooses_creature_type)
                      ? std::max(1, a.def->params.reduces_spell_subtype_amount) : 0)
                   + ActionGyCastReducerAmount(a)""",
     """            t.red  = GenericSpellReductionCeiling(a.def->params)   // P13: (1) (2) (4) steps
                   + ActionGyCastReducerAmount(a)"""),
# S16 ritual-group drop pass
(TS, """        if (!d->params.reduces_spell_color.empty())  { return; }
        if (d->params.ritual_float_gy_self_bonus)    { ++gy_self; }""",
     """        if (ReducesSpellByColor(d->params) || ReducesSpellByImprint(d->params)) { return; }   // P13: + Anvil
        if (d->params.ritual_float_gy_self_bonus)    { ++gy_self; }"""),
# S17 leaf reducer credit (opt-in, Medallion-only)
(TS, """    for (const Action& ra : cands) { if (ra.def && !ra.def->params.reduces_spell_color.empty()) { any_reducer = true; break; } }""",
     """    for (const Action& ra : cands) { if (ra.def && ReducesSpellByColor(ra.def->params)) { any_reducer = true; break; } }   // P13: colour only (opt-in credit)"""),
# S19 joint-payment preceding reducers
(TS, """                if (rp.reduces_spell_color.empty() && rp.reduces_spell_subtype.empty()
                    && !rp.chooses_creature_type && rp.reduces_graveyard_cast_generic <= 0)
                { continue; }""",
     """                if (!IsGenericSpellCostReducer(rp) && rp.reduces_graveyard_cast_generic <= 0) { continue; }   // P13"""),
# S20 same-subset reducer gate
(TS, """        if (d != nullptr && (!d->params.reduces_spell_subtype.empty() || d->params.chooses_creature_type
                             || !d->params.reduces_spell_color.empty()))
        { any_reducer = true; break; }""",
     """        if (d != nullptr && IsGenericSpellCostReducer(d->params)) { any_reducer = true; break; }   // P13"""),
# S23 any_reducer
(TS, """        if (ra.def && (!ra.def->params.reduces_spell_color.empty()
                       || !ra.def->params.reduces_spell_subtype.empty()
                       || ra.def->params.chooses_creature_type))
        { any_reducer = true; break; }""",
     """        if (ra.def && IsGenericSpellCostReducer(ra.def->params)) { any_reducer = true; break; }   // P13"""),
# S25 exact-feasibility interacts
(TS, """                if (ef_on && c.def && (!c.def->params.reduces_spell_subtype.empty()
                                       || !c.def->params.reduces_spell_color.empty()
                                       || (c.def->params.chooses_creature_type
                                           && c.def->params.reduces_spell_subtype_creature_only)))""",
     """                // P13: + the imprint reducer; Herald's Horn (chosen type, any spell) stays out, as before.
                if (ef_on && c.def && (ReducesSpellByPrintedSubtype(c.def->params)
                                       || ReducesSpellByColor(c.def->params)
                                       || ReducesSpellByImprint(c.def->params)
                                       || (c.def->params.chooses_creature_type
                                           && c.def->params.reduces_spell_subtype_creature_only)))"""),
# S26
(TS, """                    || (c.def && (!c.def->params.reduces_spell_color.empty()
                                  || !c.def->params.reduces_spell_subtype.empty()
                                  || c.def->params.chooses_creature_type))""",
     """                    || (c.def && IsGenericSpellCostReducer(c.def->params))   // P13"""),
# GoldFishRunner stamp
('src/runner/GoldFishRunner.cpp', """        auto reduces = [](const CardParams& p)
        {
            return !p.reduces_spell_color.empty()
                || !p.reduces_spell_subtype.empty()
                || p.chooses_creature_type
                || (!p.reduces_subtype_colored_subtype.empty()
                    && p.reduces_subtype_colored_cost.has_value());
        };""",
     """        // P13: THE class predicate (CardDatabase.h), the walk's four clauses -- never a narrower copy.
        auto reduces = [](const CardParams& p) { return IsSpellCostReducer(p); };"""),
# DecisionProviders mana-relevant card
('src/ai/DecisionProviders.cpp', """            || !pp.reduces_spell_color.empty() || !pp.reduces_spell_subtype.empty()
            || !pp.reduces_subtype_colored_subtype.empty() || pp.hinata_cost_reducer""",
     """            || ReducesSpellByColor(pp) || ReducesSpellByPrintedSubtype(pp) || ReducesSpellByImprint(pp)   // P13
            || !pp.reduces_subtype_colored_subtype.empty() || pp.hinata_cost_reducer"""),
('src/ai/DecisionProviders.cpp', """    return !d.params.reduces_spell_subtype.empty()
        || d.params.chooses_creature_type
        || !d.params.reduces_subtype_colored_subtype.empty();""",
     """    return ReducesSpellBySubtype(d.params) || !d.params.reduces_subtype_colored_subtype.empty();   // P13 family"""),
]
# S18 / S24: the two gate_relevant twins (identical text, two occurrences)
TWIN_OLD = """                || (cands[j].def && (CostFallsAsCreaturesEnter(cands[j].def->params)
                                     || !cands[j].def->params.reduces_spell_color.empty()))"""
TWIN_NEW = """                || (cands[j].def && (CostFallsAsCreaturesEnter(cands[j].def->params)
                                     || ReducesSpellByColor(cands[j].def->params)
                                     || ReducesSpellByImprint(cands[j].def->params)))   // P13: + Anvil"""

ok = True
files = {}
def get(f):
    if f not in files: files[f] = open(os.path.join(tree, f)).read()
    return files[f]
for f, old, new in REPL:
    s = get(f)
    n = s.count(old)
    if n != 1:
        print(f'FAIL count={n} in {f}: {old[:90]!r}'); ok = False; continue
    files[f] = s.replace(old, new)
s = get(TS)
n = s.count(TWIN_OLD)
if n != 2: print('FAIL twin count', n); ok = False
else: files[TS] = s.replace(TWIN_OLD, TWIN_NEW)
if not ok: sys.exit(1)
for f, s in files.items():
    open(os.path.join(tree, f), 'w').write(s)
print('applied', len(REPL) + 2)
