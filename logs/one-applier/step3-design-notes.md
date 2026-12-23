# One applier, step 3 remainder: findings and design for items 2 and 3 (2026-12-21)

Written by the step-3c agent. Items 2 and 3 were NOT implemented; this is what was learned about them, so the next
agent starts from it.

## Item 1 was not a route-replay problem

The 75 alchemist / EDF "log only, both won" searched moves of step 3b were not the Combo Off route at all. Repro
alchemist2hg d5 gi 1 (manifest: the smoke job with `games 1, game_index 1, seed 1002`): both arms log the same route
("combo route: win"). The applier then went on to play Forest, Utopia Sprawl, 2 x Arbor Elf, Seedcradle Witch and
Nourish. That is the hand-entry continuation (the route's Stroke of Genius draws are a hand entry) with no plan choice,
resolved by `BpUnbranchedCanon`. The executor does nothing there: at depth > 0 its hand-entry twin only arms the d0
second pass ("its continuation arrives through the committed script"), and this plan has no recorded continuation.
The game was already won, so only the log moved.

Tried and DROPPED (step 3c, `7e1b35aeb`, reverted in the follow-up commit): a won-stop in the lever's real apply
(`ApplyPlanLive`). It ended the apply at a continuation point reached after `OpponentHasLost`. It removed the 54
alchemist moves, but 11 EDF searched games moved in their place, with no census difference. Restricting the stop to
the deferred hand-entry site (site 10) still moved EDF d5 gi 8: both decks reach a site-10 occurrence after the win
(alchemist T5, EDF T4). On EDF the executor logs a run of `UNTAP_SOURCES` events after "Combo Off" that the applier's
canon continuation reproduces. On alchemist the executor logs nothing there. No simple "stop at a win" rule matches
the executor on both decks. The class therefore stays as it is: kind 1, log only, both won. The applier plays the
canon the search scored at an untargeted hand entry, and the executor skips it at depth > 0. If this needs to go,
the next step is to find which executor code emits EDF's post-win untaps (it is not the route; the route's own
events are inside the "Combo Off" line).

The "92 s/phase unbudgeted re-derivation" was the CENSUS copy's cost. `CopyApplyIsolation` swaps out the route memos
(`RouteMemosObserverSwap`), so the copy's `aaroute::Trial` misses and walks again. The lever path applies on the real
state with the game's memo intact, so `Trial` hits as it does for the executor. Measured: EDF d5 smoke lever ON 517 s
(units 1,375,646) against OFF 494 s (same units; the ON run also carried the post-apply and FD oracles). No route tape
needs to be fed to the applier.

The same open question remains for NON-won games: at depth > 0 the executor ignores a hand entry that no plan choice
targets, while the applier plays the canon there. The search scored the applier's behaviour, so the applier is the
scored line. Games where the two differ and the game is not over yet would show up as moved games in item 2/3 work.

## Item 2: recorded continuations (4,711 searched first-entry phases in the lever-OFF census)

What the census difference is (`s3-off-census.jsonl`, depth > 0, `rec > 0`, first entries): 230 phases are
fingerprint-different (4.9%), and another 72 are fingerprint-equal with a different digest log. By deck: cyclone 48,
hinata 38, niv 31, donate 15 + 12 (2HG), mirrorwing 12, buyback 10, th 9, cyclone2hg 8, hinata2hg 7, niv2hg 6,
worldfire 6 + 3, ... In the large majority the EXECUTOR casts more (`spells_cast` exec > apply). The record holds
casts at a NESTED occurrence that the plan's own choice fields do not encode. Example: donate2hg d5 gi 7 T5, plan
`land=(defer) + Treasure Cruise | bp[k4:Bloodstained Mire k0:Gitaxian Probe] bp_choice=0@0`. The executor also casts
Brainstorm, recorded in Gitaxian Probe's `breakpoint_casts` (Probe's draw is a nested occurrence). The bare apply
resolves that nested occurrence by canon / EMPTY. So the records are information the applier cannot re-derive, and
the applier needs them as input. Re-derivation alone would move ~5% of these phases away from the scored line.

The record format already matches the applier's own structure, because the applier WROTE it (search applies with
`out_breakpoint`):
- `bp_sink_push` / `bp_sink_pop` (ApplyPlanDirectBody): a push of the top-level sink onto an EMPTY sink stack opens
  main-level occurrence `main_bp_ord`, and the pop stamps every record appended meanwhile with `rec_bp_ord`.
- A cast inside a continuation whose resolution reaches a breakpoint pushes ITS record's `breakpoint_casts` as the
  sink (`my_bp_sink`), so nesting in the records equals nesting of occurrences in the apply.
- `ContPinFrame` tags the first record of each continuation with its during-cast pins (`Action::cont_pins`).

Proposed design (no struct change):
1. The lever takes `pinned` plans with records (`apply-rec`), committed searched lines only (as 3b).
2. `ApplyPlanLive` arms a thread-local PLAYBACK of `plan.breakpoint_actions` at the real apply's depth, and passes a
   scratch `out_breakpoint`. The sink machinery then runs as it did when the search recorded, so `main_bp_ord` and
   the sink stack mean the same thing in both.
3. In `bp_searched_plan`, before the canon / rank resolution and only at the armed depth: the SOURCE list for this
   occurrence is the segment `rec_bp_ord == main_bp_ord` when the sink stack holds only the top-level sink.
   Otherwise it is the `breakpoint_casts` of the ORIGINAL record at the same tree position as the replay record that
   owns `sink_stack.back()` (DFS over the scratch records for that pointer, then the same index path in the
   original). Build the continuation Plan from it: a `PlayLand` record becomes `land_to_play` / `land_decided`, the
   rest become `actions` in recorded order (`searched_order = true`), and pins come from `cont_pins`. An empty
   source means EMPTY (`land_decided = true`). Set `resolved = true` the way the route tape's `RouteBpTapeNext`
   branch does.
4. MISS rule: if the replay tree's shape departs from the original (a position with no counterpart, or a site
   change), stop playback for the rest of the apply and fall back to the applier's normal resolution. Count misses
   in the census (`one` = `apply-rec` + a miss counter) so smoke shows how often it happens.
5. Validate as for 3b: lever OFF byte-identical. Lever ON: moved recorded-continuation games should drop to the
   executor-replay drift only. That drift is where `replay_recorded` applies records with its own twin code
   (`rec_mana_casts`, `rec_pump_target`, `rec_payment_traits`, `rec_s9d_seg`, `rec_line_hold`). The applier
   re-derives those from the same Plan it applied at record time, so a difference there is executor drift (kind 1),
   not an applier error.
Risk to check first: the record fields above exist because the executor's replay had to reconstruct payment scopes;
the applier computes them from the Plan, so they should agree, but a Plan rebuilt from records loses Plan-level
fields that are not on any record (for example `land_slot`, `scry_choice` beyond `cont_pins`, `tutor_choice`). List
which Plan fields `apply_continuation_*` reads and confirm that each one survives the round trip.

## Item 3: stop-at-breakpoint hook + re-solve (fresh / tail / unverified, 266 + 3,140 searched phases)

The executor's behaviour at an untargeted occurrence (`resolve_draw_breakpoint`, AIEngine.cpp):
- a verified committed line (`ExecMirrorsUnreplayedBp`): canon / EMPTY via `BpUnbranchedCanon`, which is the
  applier's own default. 3b already relies on this.
- otherwise, at depth > 0: `SolveWithLookahead(blindsearch::View(state, _bsv, 0x4250 + bp_depth), is_pre_combat,
  m_lookahead_depth, m_max_turns, &DecisionBudget(), true, m_search_post_combat, m_shared_tt)` under
  `turncensus::SiteTag(kSiteBpResolve)`, inside `CantripOrderScope` (site, bound hand, plan casts, condemn flag,
  karoo_deferred, ManaSourceCount, site_activated, TurnSeq, new-only, pre_plan_acts) and `BpContinuationScope`.
  Then `adopt_resolve_post_apply(extra)` and the re-solve's land under `MTG_BP_RESOLVE_LAND`.
The applier's `bp_searched_plan` already opens `CantripOrderScope` and `BpContinuationScope` at the deferred site
(the lockstep pair). So the hook is: a TakeTurn-provided resolver (`std::function<Plan(GameState&, int site, int
depth)>`) installed for the live apply's depth and called in `bp_searched_plan` where the executor would re-solve
(not targeted, and not `ExecMirrorsUnreplayedBp`). Its result is used as `extra`. This is a callback rather than a
throw-and-resume, so the apply's own continuation appliers then run it as for any other continuation.
`ApplyPlanLive`'s won-stop (3c) is the first use of the "real apply knows it is the real apply" scope.
The 4 "bp_choice re-derived outside the solve context" moves of 3b (boars, bruna) belong here: the executor
resolves inside the re-solve's scopes, and the applier does not.
