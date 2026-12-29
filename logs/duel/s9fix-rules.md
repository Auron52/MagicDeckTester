# s9fix-rules: rules / engine correctness items from the set9 duel review (2026-12-29)

Branch `wip/s9fix-rules` off `origin/wip/ctl-int13` (e5f3cc098, int13d2). Reviews: `logs/duel/set9-review/*.md` (primary
checkout). No builds or unit runs here (inference-first brief); every changed file was `g++ -fsyntax-only` checked with
ctl-int11's compile flags. The parent's combined build runs the tests and the repros below.

| item | finding | mechanism | fix | kind |
|---|---|---|---|---|
| 1 | Image-Ulamog's attack trigger exiles nothing | the copier's side never received the other side's library | reads_lib also when the deck can copy / steal a reader | rules fix, no flag |
| 2 | Sink into Stupor on Parallax Wave fizzled after the Wave's response | F1 response moved battlefield indices; the spell's index target was not re-found | F1 options set `remap_spell_targets` | rules fix, no flag |
| 3 | suspended Rift Bolt hit Burn's own face | SEARCHED, one sample, win-turn scored: r0 Fireblasts the lands away to put EE at 3, then EE holds and Burn never wins; r1 wins only because EE races at higher life | NOT FIXED: needs duel K-sample / win% scoring in the node (build + A/B) | - |
| 4 | O-Ring and Force of Vigor both pinned to one Sol Ring | FV's pin was made on the emission board; no cast-time target check | a pinned FV whose pinned target left is not cast (CR 601.2c) | rules fix (sound fold), no flag |
| 5 | no fetch response to a PUT Terastodon's trigger | the fetch-response menu only knew a CAST Terastodon / a direct target | read the put carrier's Terastodon targets (Natural Order / Ghalta) | completeness, under the existing MTG_DUEL_FETCH_RESPONSE (ON) |
| 6 | Seas #2 on the land Seas #1 already islandized | hosts tie (nothing prices islandize); battlefield order picked | no-op islandize hosts ordered after the opposing lands it changes | ORDER only, `MTG_DUEL_ISLANDIZE_NOOP_LAST` default ON (USER question below) |

## Item 1. Phantasmal Image copying Ulamog, the Ceaseless Hunger: no attack exile (S9__Cyclone__Merfolk__00 seq 94, 129)

**Mechanism.** The copy itself is right: `ApplyEnterAsCopySwap` makes the Image's card Ulamog's printed card
(`CopiableCardOf` strips the projection suffix), so `CaptureAttackExileTopTriggers` / `ApplyAttackExileDefenderTop`
(SpellEffects.h) find `attack_exile_defender_top 20` on it. But `ApplyAttackExileDefenderTop` returns at once when
`!state.opponent_library_dealt`, and a duel side's state only gets the other side's library when the view carries it
(`DuelChannel.cpp` Project: `v.has_library`), which the driver sends only to a READER: `Side::reads_lib =
ReadsOpponentLibrary(own mainboard)` (DuelRunner.cpp setup). Merfolk's list holds no library reader, so its state had no
opposing library and the copied trigger did nothing. (A real Ulamog on Merfolk's side would have failed the same way;
the B-side Ulamog that worked in S9__EE__Cyclone__02 is Cyclone's own card.)

**Fix.** `duel::AcquiresOpposingAbilities(mainboard)` (an enter-as-copy card, or a modelled steal: Archmage's Charm's
mode, the exchange-on-enter, the tap-N steal, Curse of Unbinding) and the two-list `ReadsOpponentLibrary(mine, other)`:
true when mine reads, or when mine can acquire and the other list reads. DuelRunner's setup uses it, so the copier's
views carry the library (hidden as for any reader) and the copy's exile crosses as `ExileTop`. The scorer/forecast views
follow `Side::reads_lib` already. Disclosed: a steal route not in that list keeps the old behaviour.

**Kind.** Rules fix, no flag. It moves play for any deck with an enter-as-copy / steal card facing a library-reading deck
(Merfolk vs Cyclone in the small set): its views now carry a library (a small cost) and its own forecasts see the mill.

**Should change.** S9__Cyclone__Merfolk__00 seq 94 (r7 attack: A's library 38 -> 18) and everything after; seq 129.
**Repro:** the job, rounds 6-9; check for `[duel-msg] ... from=B exile-top 20` after B's r7 attack.
**Unit:** test_duel.cpp "Duel library: mill and exile-top ..." (new CHECKs).

## Item 2. Sink into Stupor on Parallax Wave did not bounce it (S9__Merfolk__EE__00 seq 53-55)

**Mechanism.** EE's after-cast answer "Parallax Wave exiles Kumena's Speaker, Lord of Atlantis before it leaves"
(`EnchantedEveningDuel.cpp`, the F1 `leaving_wave_spends` options, `Counter::None`: the spell still resolves) exiles the
caster's creatures in the caster's state. The spell's permanent target is a battlefield INDEX; the two creatures sat
before the Wave's projection, so the index no longer named the Wave. The window driver re-finds targets by card number
only for options with `remap_spell_targets` (DuelRunner.cpp GenericWindow `remap`; DuelExchange `n.fin.remap`), and the
F1 options never set it (every other option in that menu that moves permanents and lets the spell resolve does). The
stale index failed Sink's re-check (CR 608.2b), the spell went to the graveyard, and the Wave kept its counters with
Speaker and Lord exiled under it.

**Fix.** The F1 options set `remap_spell_targets = true`. The Wave is then re-found, Sink bounces it, and its leave
trigger returns Speaker and Lord (summoning sick).

**Kind.** Rules fix, no flag. **Should change:** seq 55 onward (the Wave returns to EE's hand, Speaker + Lord come back).
**Repro:** S9__Merfolk__EE__00 round 4, A main 1 (`MTG_DUEL_STOP_AFTER_ROUND=4`). **Unit:** test_ee_fix.cpp "EE fix F1:
Sink into Stupor on a lone Parallax Wave" (now checks the flag, and that the exile moved the Wave's index).

## Item 3. Suspended Rift Bolt at Burn's own face (S9__EE__MBurn__01 seq 42)

**Verdict: NOT FIXED. The pick is SEARCHED, not mis-mapped. The defect is in what the node's rollouts score, and
pinning it needs one more traced replay than this brief allowed.**

**Where the choice is made.** The real upkeep node, `TurnSolver::ChooseRealResolutionSuspendBurn`
(src/ai/TurnSolver.cpp ~136389; called from `AIEngine::DecideResolutionSuspendBurn`, src/ai/AIEngine.cpp ~3980).
It is the s8fix-burn2 item 2a shape: one `CastOffSuspend` copy per `FixedBurnCandidates(..., all_legal=true)` rank,
`SimulateToEnd` each, and a non-zero rank only on a strictly earlier win turn. The menu at T3 is
`[EE's face {0}, our face {-1}]`. The node runs with `all_legal=true`, so the small set keeps the self line as the USER
ruled. Replay 1 and replay 2 both print the REAL node line:

    [suspend-burn-node] T3 Rift Bolt width=2 rank=1 d4 r0=T16 r1=T8

`max_turns` is 15, so `T16` means NO WIN within the horizon at every iterative-deepening pass (d0..d3 all give r0 = 16).
`r1` (Bolt our own face) wins on T8. The cast then maps rank 1 to our face, consistent with the node. So the menu, the
pin and the cast all agree. The four forecast-internal node lines before it (EE modelling Burn's turn,
`max_turns` 20) all pick rank 0 (`r0=T4..T9`, `r1=T21`).

**What the rollouts show (replay 3, `MTG_DUEL_LA_TRACE=1` + `MTG_TRACE_SOLVE_TURN=3`, last pass of the node).**
- r0 (EE 15 -> 12): Burn's lookahead burns EE to 2-5 life by T4-T5 (Skewer, Fireblast; EE enters its T4 at 3 in 128 of
  the pass's opponent turns). From there EE's model (Burn's development forecast of EE plus the race lookahead) **holds
  every blocker** ("opp holds 4 of 4": two Presences, Wave, Evening, all creatures under Opalescence) and never attacks.
  In the rollouts that reach T9-T15, **EE stays at exactly 3-5 life for up to ten Burn turns while Burn sits at 20 with
  only Chandra's Incinerator**. Midrange Burn runs 30+ burn spells (Bolt, Chain Lightning, Rift Bolt, Skewer, Fireblast,
  Price of Progress, Searing Blaze, Light Up the Stage, Lavamancer, Chandra), and none of them ever reaches EE's face in
  any r0 rollout. That cannot be what Burn's real draws would do.
- r1 (Burn 20 -> 17): EE stays healthier (9-15), so its model keeps attacking with the animated Presences and Wave. They
  are tapped on Burn's turn, so Incinerator (6/6 trample) connects: EE goes 9 -> 3 on T7-T8 and the rollout finds a T8 win.
  (Some r1 rollouts die instead: `us=-268435456`, `dmgev::kLostLife`, on T8. `SimulateToEnd` scores those as no-win
  through `SimulateEndAndStartNextTurn` false, so they are not the T8.)

So the 3-point own-face hit "wins" only because the opponent model attacks at higher life and leaves itself open. The
face hit loses because, in Burn's rollouts, a low-life EE that holds back can never be finished. The second half is the
defect: Burn's post-window turns (the depth-limited playout past T6) do not deal noncombat damage to EE for 10 turns.

**Not confirmed (needs replay #4, over this brief's cap of 3):** WHY Burn's later rollout turns deal no face damage. The
candidates, in order:
1. Burn's draws in the blind view (`blindsearch::View`, salt "SBRN") are empty, or are unknown placeholders, so nothing
   castable is drawn after the search window.
2. The playout policy beyond the horizon points its burn at EE's Opalescence creatures (FixedBurnCandidates rank order
   under the duel provider) instead of the face.
3. The mana: the r0 lines that cast Fireblast sacrifice both of Burn's only two Mountains on T3.

The trace needed: the same single-game manifest, `MTG_SUSPEND_BURN_NODE_TRACE=1 MTG_TRACE_SOLVE=1
MTG_TRACE_SOLVE_TURN=9 MTG_DUEL_STOP_AFTER_ROUND=3`, cut at the first `rank=1` node line after
`[duel-turn] ... round=3 side=A`, as `build/scratch/s9fix-rules/burn3/run.sh` does. That shows the T9 solve inside the
r0 rollouts: Burn's hand, library size and candidates.

**Why no fix was shipped.** Neither "never hit our own face here" nor "prefer face on a T8-vs-no-win split" is sound. The
first is a self-target prune, which the USER restricted to the new control decks; the small set keeps self-target lines.
The second overrides a searched result. The fix belongs in whichever rollout component starves Burn of damage, and that
component is not yet identified.

**Which set9 seq should change once it is fixed:** S9__EE__MBurn__01 seq 42 (the T3 upkeep Rift Bolt goes to EE's face).

**Repro:** `build/scratch/s9fix-rules/m_burn.json` (single job S9__EE__MBurn__01, gi 9831), run with the set9 binary
under the lane command in the brief plus `MTG_SUSPEND_BURN_NODE_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=3`. The node line
appears in round 3 side B after ~25 min of single-thread CPU. Replay 3's filtered trace (225,689 lines, from round 3
side A's end to the node line) is `build/scratch/s9fix-rules/burn3/err.txt`. r0's last pass is lines ~159366-194773
and r1's is 194774-225688.

**Kind:** none shipped. A correct fix would be a play change (the rollout model).

### Item 3, replay 4 (coordinator-approved): the mechanism, and why there is still no clean fix

Same manifest and lane. `MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=6 MTG_TRACE_SOLVE_BOARD=1` prints Burn's board, hand
and lives under every searched T6 decision inside the node's rollouts (and inside round-3 forecasts). Filtered output:
`build/scratch/s9fix-rules/burn4/err.txt` (12,263 lines, ending at the same `rank=1 d4 r0=T16 r1=T8` node line).

The three suspects, in order:
1. **No usable draw in the hidden-info copy: NO.** `blindsearch::View` (AIEngine.cpp, `BlindInPlace` -> `nclib::BlindCopy`)
   only reshuffles the unseen cards. The library is intact, and the rollouts draw real cards: Chandra's Incinerator,
   Monastery Swiftspear, Chandra Torch of Defiance, Fiery Islet, Searing Blaze. The node does score ONE sampled order per
   rank (one blind copy, one forecast). That matters below, but it is not the "nothing drawn" defect.
2. **The late-turn default play aims burn at creatures: NO.** Past the window (T7+, `depth <= 0` -> `Solve(...,
   GreedyPermit(HorizonLeaf))`, TurnSolver.cpp ~148503) Burn has nothing to aim. In the traced T6 boards Burn holds
   Chandra, two Searing Blazes, Skewer and Swiftspear: no 1-mana face burn. It also has no mana to cast them (point 3).
3. **Fireblast leaves Burn with no lands: YES. This is what starves the face-hit rollouts.** Of 1,548 traced T6 Burn
   boards, **none holds a Mountain**. 1,127 are completely empty, and the rest hold only Incinerator, Swiftspear or a
   freshly played Fiery Islet. Burn had exactly two Mountains at the T3 upkeep. In r0 EE enters its T3 at 9 and its T4 at
   3 (replay 3). The 6 points between come from Burn's searched T4, which casts Fireblast (sacrifice two Mountains, 4
   damage) plus Skewer. Every candidate in those passes scores `win=16` (no win), so the pick between them is made by the
   graded no-win leaf (`tb`). That leaf prefers lower opponent life, so it picks the line that spends the whole mana base
   to put EE at 3. After that Burn is landless and topdecking, with no castable face burn in its sampled draws. EE, at 3,
   holds every blocker ("opp holds 4 of 4"), so the rollout never wins (r0 = T16).

**Why r1 (our own face) scores T8 instead.** r1's searched turns also Fireblast (its T6 boards are landless too: life
10-13, empty board). The difference is EE's lookahead behaviour. Its life stays at 9-15, so the race model attacks with
the animated Presences and Wave (T7: `combat atk=3 ... us=1 them=9`). The attackers stay tapped through Burn's turn, and
Burn's Incinerator connects; in some rollouts that closes by T8. So the self-hit's "win" comes from the opponent model
racing, and the face hit's "no win" from the same model holding back at 3 life. The deciding asymmetry is the opponent
model's hold-or-race choice, keyed on its own life. Burn's real draws are not involved.

**Mechanism, stated once.** `TurnSolver::ChooseRealResolutionSuspendBurn` (TurnSolver.cpp ~136389) scores each rank
with ONE `SimulateToEnd` win turn on ONE blind copy and ONE development forecast. It reads no graded leaf and no win
probability, so "T8 in this one sample" strictly beats "no win in this one sample". The duel's own root decisions do not
work that way: they score over the NC-K joint samples (K=8) and break no-win ties on the graded leaf / survival key
(`leafeval::WinProbOn`, `MTG_DUEL_DEATH_RANK`). The node inherited the goldfish shape of the rebound node
(`ChooseRealResolutionRebound`, just above it). In a duel, one sample's opponent behaviour decides it. In this sample,
lowering EE's life makes EE stop attacking, so the line that damages EE looks worse. That is backwards under the USER's
win-probability objective, and it rests on a single sample.

**Why no fix is committed (and nothing is flagged on).**
- The sound fix is to score the node the way the duel root scores. On a duel side: evaluate each rank over the same NC-K
  samples, compare win probability (wins within the horizon across samples), and break ties with the published graded
  leaf / survival key. That touches the K-sample plumbing in AIEngine / DuelRunner, and it changes play on every
  suspend-burn (and rebound) arrival in duels. It needs a build, units, the recovery check and a held-out duel A/B. It
  cannot be written and checked with syntax-only.
- **Returning -1 (unsearched, rank 0 = face) on duel sides** would make this seq correct. It would also be a greedy pick
  inside the search window, which the no-greedy hard rule forbids.
- **A self-target prune** for the small set is ruled out by the USER (small-set decks keep self-target lines).
- **Leaf-only change** (break the node's no-win ties on the leaf, and score a single sample's no-win with the
  survival key): not enough here. r1 is a strict win-turn improvement (T8 < T16), not a tie.

**Owed (for whoever takes it, with a build):** the duel K-sample / win-probability scoring for
`ChooseRealResolutionSuspendBurn` and `ChooseRealResolutionRebound` (play change, default ON once the A/B passes).
After it, S9__EE__MBurn__01 seq 42 should send the Bolt at EE's face. The node line here (`r0=T16 r1=T8`) is the
regression repro. Separately, the T4 Fireblast that spends Burn's whole mana base on a no-win plateau is chosen by the
graded no-win leaf's "lower opponent life" preference. That is the leaf's design, not a defect, but it is why every r0
future is landless.

## Item 4. Oblivion Ring and Force of Vigor at the same Sol Ring (S9__Stompy__EE__01 seq 89-97)

**Mechanism.** Every world's plan was `Oblivion Ring + Force of Vigor>FV700046`. The typed-destroy post-pass
(TurnSolver.cpp, the `fv_pins` block) pins Force of Vigor's target sets on the EMISSION board, where the Sol Ring is
still there; in the line, O-Ring's mandatory enters trigger exiles it first (its only opposing nonland target). Neither
apply world checked the pin at the cast: `ResolveDestroyUpToArtEnch` re-checks at resolution and destroys nothing, so the
Force was cast for {2}{G}{G}. The line scored exactly as O-Ring alone (the card loss is not priced by win turn), and list
order kept it. `DestroyUpToArtEnchPinIllegalOn` (the human menu's check) would not have caught it either: it treats a
number found in exile as a permanent that may enter later in the plan.

**Fix.** `DestroyUpToArtEnchCastLegal` (SpellEffects.h): a pinned number not on the battlefield at the cast cannot be
chosen (CR 601.2c), so the pinned cast is not made: nothing paid, the card stays in hand. Lockstep in
`AIEngine::CastSpellFromHand` and TurnSolver's apply_one (beside the Needle Drop gate; the viewer is told through
`PlayReportDrop`). A number that enters earlier in the same plan is on the battlefield by then; a target still on the
battlefield but no longer legal (a lock-entrant set cast before the entrant) keeps the resolution re-check as before.

**Kind.** Sound fold / rules fix, no flag: the refused line's legal equivalent (Force with the remaining targets, or
"FV" with none) is its own pinned variant, and not casting is always enumerated. **Why the vote scored it:** a tie on win
turn with O-Ring alone; after the fix the line collapses into O-Ring alone. **Should change:** seq 91 (no Force cast;
EE keeps it for Stompy's turn). **Repro:** S9__Stompy__EE__01 R6 B main 1. **Unit:** test_duel_sweep2_fixb.cpp
"s9fix-rules item 4" (predicate + ApplyPlan with and without the Sol Ring).

## Item 5. No response to an opposing Terastodon trigger (S9__Stompy__EE__02 seq 30-32)

**Mechanism.** Terastodon was not cast: Natural Order -> Ghalta -> Terastodon put from hand. The set6 fetch response
(`opresp::FetchResponseMenu`, OpponentResponses.cpp) is offered in the after-cast window of a spell that takes the fetch
(`SpellTakesFetch`): a direct target, or a CAST creature with an enters-destroy trigger. Natural Order is neither, so
the menu was empty and no window opened; the put Terastodon's trigger itself never opens a window (a put is not a cast).

**Fix.** `SpellTakesFetch` also reads the spell's put carrier (`<name>@TD<n>,...#K<k>`, SpellEffects.h
`SplitTeraPutChoice`, through Ghalta's `@GH` suffix): a carrier whose Terastodon targets name our fetch takes it; an
unpinned put of an enters-destroy creature counts as a cast one does. The crack is offered in response to the spell, the
cast Terastodon's own stated approximation (one priority earlier than the trigger); after the response the s8fix-pin
re-decide re-picks the put's targets on the new board (they are chosen when the trigger goes on the stack, so this is
the rules' order). Not covered: a put by an ability (Call of the Wild's activation).

**Kind.** Completeness (a missing searched option), under the existing `MTG_DUEL_FETCH_RESPONSE` (default ON).
**Should change:** seq 30 (an after-cast window on Natural Order with "Wooded Foothills cracked in response" offered).
**Repro:** S9__Stompy__EE__02 round 3, A main 1. **Unit:** test_duel_landchoice.cpp "FETCH RESPONSE" (new CHECKs).

## Item 6. Spreading Seas #2 on the land Seas #1 already islandized (S9__Cyclone__Merfolk__00 seq 125; S9__Stompy__Merfolk__01 seq 46)

**Mechanism.** No fold or prune: every legal host is a variant (TurnSolver.cpp, the Aura host block; Seas can target an
opponent's land, so the interchangeable-host fold does not run). Nothing in Merfolk's model of the opponent's next turns
prices an islandized land, so every opposing host scores the same, and the first in order wins: `OrderLandHateHosts`
(opposing first) then `IslandizeHostOrder` (MER4; NEED off) keep battlefield order, which listed the already-islandized
land first in both games (Mountain #25; Forest #20). The trace lists show only the top 8 lines, all on that host.

**Fix.** `DuelBase::IslandizeNoOpLast` (called last by DuelBase's and MerfolkDuel's `IslandizeHostOrder`, so it also
orders the kicked Tide Shaper's list): opposing lands on which "is an Island" changes nothing (already islandized:
`LandTypeChangedToIsland`; or a basic whose only land type is Island: `duelprov::IslandizeIsNoOp`) move after the
opposing lands it would change, a stable partition inside the opposing slots. Every host stays a variant.

**Kind.** ORDER only (not lossy; completeness kept), `MTG_DUEL_ISLANDIZE_NOOP_LAST` default ON (=0 restores the old
order). **MTG_DUEL_LANDHATE_NEED** (USER-owned, OFF, unchanged): with NEED on, a no-op host already has zero need and
would sort last, so for THIS case the fix makes NEED unnecessary; NEED's ranking among the lands that do change (which
colour the victim needs most) is untouched and still the USER's call. The real gap (the forecast does not price an
islandized land) is not fixed here. **Should change:** S9__Stompy__Merfolk__01 seq 46 (Seas on Forest #25),
S9__Cyclone__Merfolk__00 seq 125 (Seas on Xander's Lounge or Mountain #26). **Repro:** either seq. **Unit:**
test_duel_threat_tiers.cpp "s9fix-rules item 6".

## USER question
- Item 6's order (`MTG_DUEL_ISLANDIZE_NOOP_LAST`): an ordering heuristic for Merfolk's islandize hosts, default ON
  (it only breaks ties among equally scored hosts, never removes one). Keep it ON?
