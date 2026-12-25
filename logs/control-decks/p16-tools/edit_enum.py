import sys
p = sys.argv[1]
s = open(p).read()
anchor = '''                    ev = 1;   // the zero-target action (banks the loyalty), emitted below
                }
                else if (ab.effect == "fetch_forests_tapped")
'''
assert s.count(anchor) == 1
new = '''                    ev = 1;   // the zero-target action (banks the loyalty), emitted below
                }
                else if (ab.effect == "animate_target_noncreature_artifact_mv")
                {
                    // P16 Karn, the Great Creator +1 (SpellEffects.h ApplyLoyaltyAbility). The TARGET is searched:
                    // one action per IDENTITY CLASS of legal target (KarnAnimateTargetLegal: either side's
                    // noncreature artifact we can target; opposing duel projections deferred), plus the "up to one"
                    // ZERO-target action (always offered; emitted below by the generic tail).
                    // THE TARGET FOLD IS AN EXACT IDENTITY FOLD (the Nissa +1 shape): two "plain" permanents of the
                    // same definition and controller -- no counters of any kind, nothing attached to or by them, no
                    // chosen colour or name, the same tapped / entered-this-turn state -- differ only by their
                    // per-copy number, so animating either reaches the same board up to that number. Any other
                    // target is its own class. HUMAN PLAY: one representative target plus the zero-target action;
                    // the full legal set is asked at resolution.
                    struct KarnCls { const CardDefinition* def; int ctrl; bool tapped; bool fresh; };
                    std::vector<KarnCls> seen;
                    for (const Permanent& q : state.battlefield)
                    {
                        if (!KarnAnimateTargetLegal(state, state.active_player_index, q)) { continue; }
                        const CardDefinition* qd = CardDatabase::Instance().LookupCached(q.card);
                        bool attached = q.equipped_to != 0 || q.aura_attached_to != 0;
                        for (const Permanent& e : state.battlefield)
                        {
                            if (attached) { break; }
                            if (e.aura_attached_to == q.card.m_number || e.equipped_to == q.card.m_number)
                            { attached = true; }
                        }
                        const bool plain = qd != nullptr && q.counters.empty() && !attached
                                        && q.storage_counters == 0 && q.charge_counters == 0
                                        && q.chosen_color < 0 && q.lens_imprinted_land.empty();
                        if (plain)
                        {
                            bool dup = false;
                            for (const KarnCls& c : seen)
                            {
                                if (c.def == qd && c.ctrl == q.controller_index && c.tapped == q.tapped
                                    && c.fresh == q.entered_this_turn) { dup = true; break; }
                            }
                            if (dup) { continue; }
                            seen.push_back({ qd, q.controller_index, q.tapped, q.entered_this_turn });
                        }
                        const int mv = q.card.m_mana_cost.ManaValue();
                        Action a;
                        a.kind = Action::Kind::ActivateLoyalty; a.card_name = p.card.m_name;
                        a.hand_index = -1; a.cost = ManaCost{}; a.sac_source_id = p.card.m_number;
                        a.loyalty_ability = li; a.enchant_target = q.card.m_number;
                        // Ordering score only (the rollout prices the body and the dead 0/0): our own artifact as an
                        // attacker, an opposing 0-mana-value one as a kill.
                        a.eval = q.controller_index == state.active_player_index
                                     ? std::max(1, mv * DMG * std::max(0, ExpectedAttacks(state) - 1))
                                     : (mv == 0 ? DMG : 1);
                        a.is_noncreature = true;
                        actions.push_back(std::move(a));
                        if (HumanPlayActive()) { break; }
                    }
                    ev = 1;   // the zero-target action (banks the loyalty), emitted below
                }
                else if (ab.effect == "wish_artifact_or_own_exile")
                {
                    // P16 Karn, the Great Creator -2: one action per searched PIN (KarnWishPins: the decline, then
                    // each distinct sideboard artifact name, then each distinct own face-up exile artifact name),
                    // carried as Action::tutor_target -- the cast_option both worlds' ApplyLoyaltyAbility calls
                    // already pass. Offered to a human alike (every pin is a legal choice).
                    for (const std::string& pin : KarnWishPins(state, state.active_player_index))
                    {
                        Action a;
                        a.kind = Action::Kind::ActivateLoyalty; a.card_name = p.card.m_name;
                        a.hand_index = -1; a.cost = ManaCost{}; a.sac_source_id = p.card.m_number;
                        a.loyalty_ability = li; a.tutor_target = pin;
                        a.eval = pin.empty() ? 1 : DMG;   // ordering only
                        a.is_noncreature = true;
                        actions.push_back(std::move(a));
                    }
                    continue;
                }
                else if (ab.effect == "fetch_forests_tapped")
'''
s = s.replace(anchor, new)
open(p, 'w').write(s)
