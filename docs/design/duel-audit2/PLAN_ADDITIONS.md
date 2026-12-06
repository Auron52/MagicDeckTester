# Additions to duel-audit-round2.md section 5 (parent session 9343bb0f, 2026-12-06). Integrate into the audit doc at base9.

| WP | Scope | Branch base | Status |
|---|---|---|---|
| WP16 + Q6 | Giants Pyroclasm cast gate (kills >= 1, double Pyroclasm counts) | wip/duel-wp16 | folded in, identity/A-B queued |
| WP19e | CL Unexpectedly Absent (Q3) + Heliod counter target | wip/duel-wp18b | running |
| WP20 | CG gift policy (Warden => always gift) + Forbidden Orchard real tap timing in duels (Q4) | wip/duel-wp18b | running |
| WP21 | Fetch prune per USER 12-06 ruling + SearchFetchCrack common random numbers | wip/duel-wp11 | running |
| WP22 | Onboarding X1 empty duel classes all decks (+subclass registry), X4 cant_block, X11 board-lethal blocker term | wip/duel-wp11 | running |
| WP4 + verify8 | add VERIFY8 bug 1 (re-exile link by (number, source)) and bug 2 (EOT effects between turns) + R2-4 protection from colours + R2-8 Wave in response to annihilator | wip/duel-wp3 | after WP3 |
| WP14a | EE Wave-spend valuation: SearchWaveBlocks / DefenderLeaf treat exile as permanent; value the return at 0 counters (VERIFY8) | wip/duel-wp3 | after WP3, parallel with WP4 |
| X2 | Removal gates (OffersTuckRemovalCast, Swords Remedy gate, Equipment removal) in duel classes | after WP19e | queued |
| A9 | Creative Technique: EE receives its demonstrate copy (free spell from EE's library); copy-or-not searched for Breaching | after WP4/WP8 (channel message) | queued |
| A12 | Opponent public zones (graveyard, exile, hand/library size) cross the channel where a card uses them (Deathrite Shaman, graveyard hate on key pieces) | with WP8 / X8 | queued |
| refs doc | duel-references.md updated with A10-A16 rulings (hash + permanent branch per frozen engine; no re-freeze; undo option; public info) | wip/duel-s1 doc | agent |
| WP14a (amended) | + A5 tutor-ordering arms (after vs ahead under visible threat) + A6 EE cast-order draft (land enchantments first) for USER review | wip/duel-wp3 | after WP3 |
| WP14 (amended) | + A1 Devil (a)-case searched defender choice (take 4 vs resolve), with annihilator's defender choice | after WP4 | queued |
| WP23 | Block prune v2 (A2): explicit combat-trick flags in cards.json + shared-blocker-feasible prune; re-measure; default ON | wip/duel-wp3 | after WP3 |
| base9 | + A3: race/develop/develop_alt duel defaults in code (BatchRunner.cpp:242-250) | integration | at integration |
| WP10 note | A4: Mill must counter/kill well -> Mill's counters are a first case for the response windows | engine chain | note |
| FoV (DONE 12-06) | wip/duel-fov fd39ca4b6: keys fov_window_close=opp and fov_window_k (default off); 48 duels: EE wins 29/29/28/28 (base/opp/k4/opp+k4); total duel CPU +-1%; window CPU k4 3.1x, opp+k4 3.3x. Defect: K aggregation SUMS keys over shuffles, the 1000 "never dies" clock swamps it (giants e159 flip) -> FoV-2: per-shuffle tally vs pass (or capped clock), then re-measure K. 085d561f3 fixes cumulative side-thread CPU (old duel-CPU totals may be inflated). | wip/duel-fov | integrate in base9 (check whether base8 already holds the FoV windows) ; FoV-2 after base9 |
| WP4 note | WP4 also implemented R2-7 (annihilator: defender-searched sacrifice via t_annihilator / SearchAnnihilator / DefenderSacClasses) with R2-8; R2-9 (Chain Lightning copy) deferred (no gauntlet deck copies it). WP14 is reduced to A1 Devil (a)-case searched + EE lock-piece valuation (R2-47). | wip/duel-wp4 | note |
| WP19e (handed off 290K) | UA built (74d0cba36, 65478b4ca; Tuck channel message, shared tuck routine fires leave triggers, hexproof check in fallback pick). Chain PID 1589018 (identity -> 150 CL base8 jobs new -> 150 on wp18b binary), markers build/scratch/duel/wp19e/CHAIN.DONE|STOPPED, then analyze.sh. REMAINING: analyze; reference replays for the other UA decks (Angels, Kithkin, Kitty, Lifegain Heliod Combo, Martyr, Mill, White Knights) -- human-play paths changed. Handoff .claude/worktrees/duel-wp19e/logs/duel/duel-wp19e-handoff.md | wip/duel-wp19e | parent launches successor on CHAIN marker |
| Heliod counter target | engine plan-level axis (~60 TurnSolver sites, attack_reanimate_choice pattern) -> engine chain (with WP19a) | engine | queued |
| Known library positions | determinisation must keep publicly known library positions (a card tucked at depth X; also Brainstorm/LTP put-backs) instead of reshuffling them, so CL's search sees EE redraw an X=0 tuck (sound fix, not a provider order) | engine (Determinise) | queued after base9 |
| WP20 (stopped 427K) | built+units+identity (55376e40c, bf4518f0a): Orchard Spirit on tap (duel), end-step gift-only tap, gift + War-Riders decided at the turn boundary by next-turn search, Warden/Suture prune. A/B queued: build/scratch/duel/wp20/ab_loop.sh (300 CG duels, old arm wp18b binary), markers wp20/ab/DONE|STOPPED, then ab_report.py + replay flips + WP20 row. Handoff .claude/worktrees/duel-wp20/logs/duel/duel-wp20-handoff.md | wip/duel-wp20 | parent launches ONE Sonnet finisher for WP19e + WP20 when both markers land |
| WP20b | gift-only Orchard tap in OUR main phase (not dominated: end-step tap + untap + main tap = an extra Spirit before Massacre Wurm) | after base9 | queued |
