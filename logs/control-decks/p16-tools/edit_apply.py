import sys
p = sys.argv[1]
s = open(p).read()
anchor = '''            if (pick >= 0)
            { ResolveUntapLandAnimate(state, controller, state.battlefield[pick].card.m_number, ab.amount); }
        }
    }
    else if (ab.effect == "fetch_forests_tapped")
'''
assert s.count(anchor) == 1
new = '''            if (pick >= 0)
            { ResolveUntapLandAnimate(state, controller, state.battlefield[pick].card.m_number, ab.amount); }
        }
    }
    else if (ab.effect == "animate_target_noncreature_artifact_mv")
    {
        // P16 Karn, the Great Creator +1: "Until your next turn, up to one target noncreature artifact becomes an
        // artifact creature with power and toughness each equal to its mana value." The target is SEARCHED
        // (elk_target = its m_number; 0 = the "up to one" zero-target choice, which still banks the loyalty). A
        // target no longer legal at resolution (gone, already a creature, now hexproof from us) is not affected
        // (CR 608.2b; the cost is paid). The P15 hook does the layers (4: Creature, 7b: base P/T = mana value, prior
        // types kept, CR 205.1b) and ExpireMvAnimations ends it at the beginning of the controller's next turn, in
        // both worlds. A 0-mana-value artifact becomes a 0/0 and dies at the SBA checkpoint (CR 704.5f).
        // EQUIPMENT: an Equipment that becomes a creature can't equip a creature unless it has reconfigure
        // (CR 301.5c) and becomes unattached as a state-based action (CR 704.5n): done here, at the moment it becomes
        // one. HUMAN PLAY: a targeted action is re-asked over the full rules-legal set (the enumerated target is
        // only the default); the zero-target action asks nothing.
        if (elk_target != 0)
        {
            int pick = -1;
            for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
            {
                const Permanent& q = state.battlefield[static_cast<std::size_t>(i)];
                if (q.card.m_number == elk_target && KarnAnimateTargetLegal(state, controller, q)) { pick = i; break; }
            }
            pick = human_target(ab_sign, "becomes an artifact creature with power and toughness equal to its mana "
                                         "value until your next turn",
                                [&](const Permanent& q) { return KarnAnimateTargetLegal(state, controller, q); },
                                pick);
            if (pick >= 0)
            {
                Permanent& q = state.battlefield[static_cast<std::size_t>(pick)];
                if (q.equipped_to != 0)
                {
                    const CardDefinition* qd = CardDatabase::Instance().LookupCached(q.card);
                    if (!(qd && qd->params.reconfigure_cost.has_value())) { q.equipped_to = 0; }
                }
                const std::string tname = q.card.m_name.str();
                const int mv = q.card.m_mana_cost.ManaValue();
                ApplyMvAnimationUntilNextTurn(state, pick, controller);
                if (g_play_event_sink && !g_tap_speculating)
                {
                    EmitPlayEvent(state.turn_number, "ability",
                                  d->card.m_name.str() + " " + ab_sign + ": " + tname + " becomes a "
                                  + std::to_string(mv) + "/" + std::to_string(mv) + " artifact creature until "
                                  "your next turn");
                }
                TypeStaticsSbaCheckpoint(state);   // a 0/0 (mana value 0) is put into its owner's graveyard
            }
        }
    }
    else if (ab.effect == "wish_artifact_or_own_exile")
    {
        // P16 Karn, the Great Creator -2: "You may reveal an artifact card you own from outside the game or choose
        // a face-up artifact card you own in exile. Put that card into your hand." The card is SEARCHED: the action's
        // pin (cast_option = Action::tutor_target) names it -- a sideboard name, or "EX:<name>" for an exile copy --
        // and an empty pin is the "you may" decline (the loyalty is still paid). See ResolveKarnWish.
        ResolveKarnWish(state, controller, cast_option, d->card.m_name.str());
    }
    else if (ab.effect == "fetch_forests_tapped")
'''
s = s.replace(anchor, new)
open(p, 'w').write(s)
