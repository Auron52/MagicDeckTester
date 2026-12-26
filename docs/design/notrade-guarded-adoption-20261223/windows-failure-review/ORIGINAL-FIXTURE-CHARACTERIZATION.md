# Original immutable Slivers fixture: callable characterization recipe

**PROPOSAL ONLY; UNAPPLIED, uncompiled, runtime UNRUN.** Preserve the original fixture and negative log. ROOT can add the following temporary test after the original `DROP-COVERED` test in `test/unit/test_mana_oracle.cpp`, where Board/Hand/SetLibrary/CastAction/PlanOf/OracleEnvPin/Joined are already visible. No production helper or source seam is needed for the basic native-versus-oracle distinction.

Do not apply the controlled EDF replacement before capturing this. Keep the exact original board, hand, library, unstamped deck bits and already-zero opponent life. Use the heuristic arm, because the no-trade environment reader is cached. All `CHECK`s below are nonfatal so both arms are logged; an arm that lacks a real drop must remain a failing original diagnostic premise, not silently pass as covered.

```cpp
TEST_CASE("DIAG no-trade: characterize original already-won Slivers drop")
{
    EnsureOracleCards();
    struct RestoreArm
    {
        heurarm::Arm saved = heurarm::t_arm;
        ~RestoreArm() { heurarm::t_arm = saved; manaoracle::ClearRefineMemoPerGame(); }
    } restore;
    // Retain every other inherited arm; print/store the process environment.
    // This test must run alone in fresh processes with the known adoption environment.
    for (int bound : { 0, 1 })
    {
        CAPTURE(bound);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND] = static_cast<std::int8_t>(bound);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_LIFE_GUARD] = 1;
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND_DIAG] = 0;
        manaoracle::ClearRefineMemoPerGame();
        GameState s = Board({ "Secluded Courtyard", "Sliver Hive", "Mutavault",
                              "Cavern of Souls", "Hatchery Sliver" });
        s.players[0].life = 20;
        s.players[1].life = 0;
        Hand(s, { "Predatory Sliver", "Plated Sliver" });
        SetLibrary(s, std::vector<std::string>(20, "Plated Sliver"));
        const TurnSolver::Plan plan = PlanOf({ CastAction(s, "Predatory Sliver"),
                                               CastAction(s, "Plated Sliver") });
        MESSAGE("ARM=", bound, " mana_untapper=", s.deck_has_mana_untapper);
        const manaoracle::LineAudit a = manaoracle::AuditLine(s, true, plan);
        MESSAGE("AUDIT arm=", bound, " audited=", a.audited, " full=", a.engine_full,
                " dropped=", a.dropped, " payable=", a.payable, " partial=", a.partial,
                " other_order=", a.other_order);
        if (a.engine_full)
        {
            const bool scripted_cover = manaoracle::CoversEngineOutcome(s, true, plan, true);
            MESSAGE("SCRIPTED COMPLETE COVER arm=", bound, " cover=", scripted_cover);
            CHECK(scripted_cover);
        }
        for (const auto& payment : a.pays)
        { MESSAGE("ORACLE PAYMENT ", payment.what, " ", payment.text,
                  " keep=", payment.keep_floating, " engine=", payment.engine); }

        GameState applied = s;
        std::vector<std::string> cast_drops, act_drops, reasons;
        {
            RevealLogPause quiet;
            TurnSolver::ObserverIsolationScope isolate;
            PlayDropSinkScope cast_sink(&cast_drops, &reasons);
            struct RestoreActSink
            {
                std::vector<std::string>* saved = g_act_drop_sink;
                ~RestoreActSink() { g_act_drop_sink = saved; }
            } act_sink;
            g_act_drop_sink = &act_drops;
            TurnSolver::ApplyPlan(applied, plan, true);
        }
        MESSAGE("NATIVE arm=", bound, " cast_drops=", Joined(cast_drops),
                " act_drops=", Joined(act_drops), " reasons=", Joined(reasons),
                " casts=", applied.spells_cast_this_turn,
                " life=", applied.players[0].life, "/", applied.players[1].life,
                " energy=", applied.players[0].energy_counters,
                " opponent_lost=", OpponentHasLost(applied),
                " self_lost=", SelfHasLost(applied));
        for (const Card& c : applied.players[0].hand)
        { MESSAGE("NATIVE HAND ", c.m_name.str(), "#", c.m_number); }
        for (const Permanent& permanent : applied.battlefield)
        { MESSAGE("NATIVE BF ", permanent.card.m_name.str(), "#", permanent.card.m_number,
                  " tapped=", permanent.tapped, " token=", permanent.is_token); }
        const ManaPool* pools[] = { &applied.floating_mana, &applied.floating_creature_mana,
                                   &applied.floating_bigspell_mana };
        for (int pool = 0; pool != 3; ++pool)
        {
            const ManaPool& m = *pools[pool];
            MESSAGE("NATIVE POOL ", pool, " WUBRGC*=", m.white, "/", m.blue, "/",
                    m.black, "/", m.red, "/", m.green, "/", m.colorless, "/", m.wild);
        }
        MESSAGE("NATIVE HASTE=", applied.floating_haste_c);
        CHECK(a.audited);
        CHECK(a.engine_full == (cast_drops.empty() && act_drops.empty()));
        CHECK(OpponentHasLost(applied));
        // Preserve the old classifier fixture's real-drop premise as a negative
        // if the current default payer no longer drops anything.
        CHECK_FALSE(cast_drops.empty() && act_drops.empty());
        for (int won : { 0, 1 })
        {
            OracleEnvPin pin("MTG_ORACLE_DROP_WON", won ? "1" : "0");
            const auto verdict = manaoracle::PlanVerdict(s, true, plan, { plan });
            MESSAGE("VERDICT arm=", bound, " won_cover=", won, " ", Joined(verdict));
            const std::vector<std::string> expected{ won ? "DROP-COVERED" : "APPLY-DROP" };
            CHECK(verdict == expected);
        }
    }
}
```

`GameLogger.h` already included by this test file declares `PlayDropSinkScope`, the dropped-cast/reason sinks, and `g_act_drop_sink`. `GameState.h` provides `OpponentHasLost`; `DamageEvents.h` provides `SelfHasLost` (already reached through this test file's `SpellEffects.h`; an explicit include is also valid). The isolation scope keeps diagnostic warm-up from leaking native caches into the paired application; retain both direct-apply and AuditLine endpoints and investigate disagreement rather than normalizing it. The draft must still be compiled against the exact new test tree; API inspection is not compiler validation.

After admission at a noncompeting boundary, ROOT builds through `./build.sh release -- --target mtg-test`, records new source/test tree pins and actual exits, and runs this single diagnostic case in a fresh process. Capture stdout and stderr verbatim, including the expected assertion failure if ON lacks the old drop premise. The unchanged original case remains separately runnable.

Available existing fresh-process diagnostics (set before binary startup):

```sh
MTG_TAPDBG=1 MTG_PAY_REFINE_TRACE=1 MTG_PAY_REFINE_STATS=1 \
  build/Release/mtg-test --test-case='DIAG no-trade: characterize original already-won Slivers drop'
```

`MTG_TAPDBG` prints EngineApply entry/end boards even when real-resolution tracing is inactive; per-tap `[tapdbg]`/`[paydbg]` output additionally requires the existing real-resolution context. Do not silently set `g_real_resolution` for the primary comparison: that is a different diagnostic context. `MTG_PAY_REFINE_TRACE` prints candidate/source/selected-payment details for refinements that reach the enumeration, but the no-trade early return is before that trace site. `MTG_PAY_REFINE_STATS` reports aggregate eligibility/resource/zero-net counters at process exit, not per-call eligibility. Missing trace lines do not prove which guard fired.

For exact eligibility and the first diverging payment, use debugger breakpoints on `RefinePaymentImpl`'s eligibility branch (`ManaOracle.cpp:3703`) and `PayRefineAfter`'s retained/substituted-payment branch (`ManaPayment.cpp:14146`), capturing pre/post pools, life/energy, tapped IDs, ceiling and bill. A temporary source instrumentation patch would need its own source pin and runtime certification; none is proposed/applied here.

Interpretation: `engine_full` moving false→true with the original complete payment still available establishes a changed native-drop premise. Unchanged native drop plus lost oracle witness/partial output establishes a checker-path issue requiring root cause. A real nonterminal resource/turn loss would be a separate production counterexample; an already-won diagnostic board does not establish it. The controlled EDF replacement only restores stable classifier coverage.
