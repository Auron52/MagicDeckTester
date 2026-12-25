#!/usr/bin/env python3
"""E3b mechanical edits: thread a Vial put's copy pin (Action::enchant_target) through apply_vial / deploy_via_vial."""
import re, sys
W = sys.argv[1]

def edit(path, pairs):
    p = f"{W}/{path}"
    s = open(p).read()
    for old, new, cnt in pairs:
        n = s.count(old)
        if n != cnt:
            sys.exit(f"{path}: expected {cnt} of {old!r}, found {n}")
        s = s.replace(old, new)
    open(p, "w").write(s)

ts_calls = [
    ("apply_vial(a.card_name, a.tutor_target.str(), a.scry_pin, a.chosen_x);",
     "apply_vial(a.card_name, a.tutor_target.str(), a.scry_pin, a.chosen_x, a.enchant_target);", 4),
    # signature
    ("""    auto apply_vial = [&](const std::string& name, const std::string& etb_pin = std::string(), int look_pin = -1,
                          int vial_kx = 0)""",
     """    auto apply_vial = [&](const std::string& name, const std::string& etb_pin = std::string(), int look_pin = -1,
                          int vial_kx = 0, int copy_pin = 0)""", 1),
    ("""                const int src_bi = ChooseCopyEntrantIndex(state, state.active_player_index, 0, *copt);
                if (src_bi >= 0)
                {
                    ApplyEnterAsCopySwap(perm, state.battlefield[src_bi], *copt, hand_it->m_number, state.turn_number);""",
     """                // E3b (W1-4): the put's searched copy pin (copy_pin: a source m_number, -1 the decline, a CopyRankPin
                // same-line rank; 0 = unpinned -- rollout leaves, human play). Lockstep twin: deploy_via_vial.
                const int src_bi = ChooseCopyEntrantIndex(state, state.active_player_index, copy_pin, *copt);
                if (src_bi >= 0)
                {
                    ApplyEnterAsCopySwap(perm, state.battlefield[src_bi], *copt, hand_it->m_number, state.turn_number);""", 1),
    ("""                rec.chosen_x = vial_kx;   // E5: the replay hands the same ETB-choice pin (0 for every other put)
""",
     """                rec.chosen_x = vial_kx;   // E5: the replay hands the same ETB-choice pin (0 for every other put)
                rec.enchant_target = copy_pin;   // E3b: ...and copies the same source (0 for every other put)
""", 1),
    # has_vial dedups (two)
    ("""                    && cands[existing].chosen_x == cands[j].chosen_x   // E5: ETB-choice pins too
                    && cands[existing].scry_pin == cands[j].scry_pin) { has_vial = true; break; }   // W1-1: own-ETB look pins""",
     """                    && cands[existing].chosen_x == cands[j].chosen_x   // E5: ETB-choice pins too
                    && cands[existing].enchant_target == cands[j].enchant_target   // E3b: copy pins too
                    && cands[existing].scry_pin == cands[j].scry_pin) { has_vial = true; break; }   // W1-1: own-ETB look pins""", 2),
    # PlanSignatureFast kSigV
    ("""                if (vd && CastCarriesEtbChoice(*vd)) { w.Put("#EC"); w.Int(act.chosen_x); }
                w.End(); break;""",
     """                if (vd && CastCarriesEtbChoice(*vd)) { w.Put("#EC"); w.Int(act.chosen_x); }
                // E3b: a Vial put's searched copy pin (Phantasmal Image), the cast's #CP; value-gated (0 = no bytes).
                if (vd && vd->params.EntersAsCopy() && act.enchant_target != 0) { w.Put("#CP"); w.Int(act.enchant_target); }
                w.End(); break;""", 1),
    # autonomous dedup key
    ("""                    const std::string sc = act.scry_pin >= 0 ? "#SC" + std::to_string(act.scry_pin) : std::string();
                    if (vd && vd->params.etb_destroy_nonbasic_land_optional)""",
     """                    std::string sc = act.scry_pin >= 0 ? "#SC" + std::to_string(act.scry_pin) : std::string();
                    // E3b: a put's searched copy pin rides with it (#CP, PlanSignatureFast's key). Value-gated, so
                    // every unpinned put keeps the bare name.
                    if (vd && vd->params.EntersAsCopy() && act.enchant_target != 0)
                    { sc += "#CP" + std::to_string(act.enchant_target); }
                    if (vd && vd->params.etb_destroy_nonbasic_land_optional)""", 1),
]
edit("src/ai/TurnSolver.cpp", ts_calls)

ai = [
    ("deploy_via_vial(a.card_name, a.tutor_target.str(), a.scry_pin, a.chosen_x);",
     "deploy_via_vial(a.card_name, a.tutor_target.str(), a.scry_pin, a.chosen_x, a.enchant_target);", 5),
    ("deploy_via_vial(ca.card_name, ca.tutor_target.str(), ca.scry_pin, ca.chosen_x);",
     "deploy_via_vial(ca.card_name, ca.tutor_target.str(), ca.scry_pin, ca.chosen_x, ca.enchant_target);", 1),
    ("deploy_via_vial(extra.actions[ci].card_name, extra.actions[ci].tutor_target.str(), extra.actions[ci].scry_pin, extra.actions[ci].chosen_x);",
     "deploy_via_vial(extra.actions[ci].card_name, extra.actions[ci].tutor_target.str(), extra.actions[ci].scry_pin, extra.actions[ci].chosen_x, extra.actions[ci].enchant_target);", 1),
    ("""    auto deploy_via_vial = [&](const std::string& name, const std::string& etb_pin = std::string(), int look_pin = -1,
                               int vial_kx = 0)""",
     """    auto deploy_via_vial = [&](const std::string& name, const std::string& etb_pin = std::string(), int look_pin = -1,
                               int vial_kx = 0, int copy_pin = 0)""", 1),
    ("""                const int src_bi = ChooseCopyEntrantIndex(state, state.active_player_index, 0, *copt);""",
     """                // E3b (W1-4): the put's searched copy pin (0 = unpinned: the heuristic / the human chooser).
                // Lockstep twin: TurnSolver's apply_vial.
                const int src_bi = ChooseCopyEntrantIndex(state, state.active_player_index, copy_pin, *copt);""", 1),
]
edit("src/ai/AIEngine.cpp", ai)

mp = [
    ("""static bool IsDependentAttachSpell(const Action& a)
{
    if (a.kind != Action::Kind::CastFromHand) { return false; }""",
     """static bool IsDependentAttachSpell(const Action& a)
{
    // E3b (W1-4): a Vial put of an enter-as-copy creature pinned to a same-line RANK follows the plan's entrants too.
    if (a.kind == Action::Kind::ActivateVial) { return CopyPinIsRank(a.enchant_target); }
    if (a.kind != Action::Kind::CastFromHand) { return false; }""", 1),
    ("""                    if (o.kind == Action::Kind::CastFromHand && CopyPinIsRank(o.enchant_target)) { continue; }""",
     """                    if ((o.kind == Action::Kind::CastFromHand || o.kind == Action::Kind::ActivateVial)
                        && CopyPinIsRank(o.enchant_target)) { continue; }""", 1),
]
edit("src/ai/ManaPayment.cpp", mp)
print("ok")
