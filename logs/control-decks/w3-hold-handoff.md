# W3-HOLD handoff (write-ahead, uncompiled)

Branch `wip/w3-hold` (worktree `.claude/worktrees/w3-hold`), base `wip/w3-r45` a85cf0510. Pushed.

## Done (commits)
- 3985be28f H1: ForecastEvent + cast recorder (PlayForecast / GameEngine::ResolveStack via duelhook::t_fc_cast_record), shared decls (g_react_live, t_react_probe, GameState::scripted_opp_reaction + expiries + NC clear, LookaheadCfg census/responder seam).
- 4b762fbab H0+H2+H3: census; event walk in LookaheadOpponentCombatImpl; duel/DuelHold.{h,cpp} (reaction menu = provider's real DuelResponseMenu on a mirrored active state); BoundaryFan `react_` odometer axis (TurnSolver.cpp); pin folds (Dominance Build + 3 TurnSolver key sites); sizeof tripwire 1944 -> 1968 (MEASURE); SecondMainUnproductive / m2 fast-skip respect the axis; test/unit/test_w3_hold.cpp.
- a5a21b907 H4 part: MTG_DUEL_HOLD_PAY (DuelBase::PaymentHoldUp), MTG_DUEL_HOLD_PLAYOUT (playout rule) -- both DEFAULT OFF.
- f6298c2b8 probe ownership fix.

## Remaining, in order
1. First compile + units (`W3-HOLD`), sizeof tripwire, D identity (decks without instant-speed reactions), I identity.
2. H3b: non-counter after-cast options (Vial put, cycling in response, burn at a threatening spell), AfterAttackers flash blockers, on_resolve_push follow-ups.
3. H3 budget: W0/W1/W2 waves + per-link unit price (inert at b0) -- not built; cost risk.
4. H4 rest: FovForecast continuation runs the responder's end-step rule (window coherence); deck ORDERS (Merfolk deploy-first, instant-heavy hold-first) -- USER-owned.
5. H5: Remand/Lapse counterfactual (struck permanents currently never return: over-values them).
6. H6: Counterspells cards' options flow in automatically through DuelResponseMenu once WP-C1..C9 land; FoF/Charm ResChoice digits already supported (decider 1).

## USER rulings in force (verbatim, from the brief / design)
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (2026-12-22)
- "holding up remand and brainsurge is a real play for cyclone. ... So we can stop their development if it is significant and develop ourselves if it isn't."
- "Normally they should be countering stuff, but when there aren't relevant spells to counter or other ways to develop things to your benefit you might have to sit back and do nothing."
- Hold/deploy prunes start as ORDERS; per-opponent prunes only with data.
