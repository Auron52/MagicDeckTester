# Cantrips response pruning review — 2026-12-22

Owner: Codex `cantrips_response_prune_review`; ROOT is the same-type backup and
sole implementation/build/run owner. Bounded objective: inspect the existing
priority host, identify a lawful provider-only experiment and its failure cases,
and deliver this report. No source/test changes, builds, simulations, index
operations, or commits were made. Bounded review complete at16:16UTC; goal
remained active through report verification and was completed on delivery.
25-minute status timer cell2 was armed and verified at16:09UTC, then retired
when this bounded work completed. No long process belongs to this review.
ROOT owns all followthrough and the tracked commit; the overall analysis goal
remains ACTIVE.

Reviewed private source `f733de28a1d8ed8225cc20b829b9ac9c267fc0bc`, test
`8c3935aa6a43a57b32e81bd7a4600a22251bca67`, behavior84f4a4f3;
CLAUDE.md and authoritative mtg-ai, mtg-rules, analyze-deck,
heuristic-optimization and coding-conventions skills; all17 actual card
definitions; latest verbatim USER bucket rulings in analysis-Cantrips.md and the
continuation. ROOT's reorder build154459/queued verification154810 are separate
work and this review supplies no execution result for their five new tests.

## Verdict

**Do not claim that resolving an already-cast cantrip before allowing another
instant is locally dominant.** There is a deterministic large-library
Brainstorm/Opt missed-kill construction below. Excluding low libraries, upkeep,
and Ring receipts does not address it. Having been able to cast Opt before
Brainstorm at an earlier node does not repair a restriction applied after
Brainstorm's payment and announcement have committed.

A default-OFF Cantrips-owned experiment is technically straightforward. The
conservative first variant should preserve all Brainstorm interleavings and all
automatic/non-main receipts, and defer only a clearly named subset, initially
opponent-targeted Bolt over a lone safe cantrip. This has a smaller plausible
cost benefit. A broader “no library-reading response while a library-reading
spell waits” variant remains an empirical heuristic with real counterexamples,
not an optimization justified by stack commutativity. No adoption recommended
from the evidence available here.

## What the current host actually does

`src/core/UpkeepPriority.h:78` `CollectUpkeepResponses` is the common searched and
replayed menu host. It emits mandatory trigger-placement/miracle choices first;
then tutor/land-search or full `SpellResolve`/`RingResolve` receipts, or pass;
then appends `GameEngine::UpkeepSpellOptions` at~242, activations, and explicit
mana choices; `RankedUpkeepResponses` assigns ordinals after construction.
`GameEngine.cpp:844` forwards spell collection to
`TurnSolver::CollectPrioritySpellActions` at168168, which gathers actions and
retains real instant-timing casts. In this actual list those instants are
Brainstorm, Opt, Manamorphose and Lightning Bolt. Probe is a sorcery despite its
life-paid option, as are Ponder/Preordain/Portent/Sleight.

`DecisionProvider.h:247` `DefaultUpkeepResponse` selects the d0/playout default;
its documentation explicitly says searched nodes fan admitted choices. Changing
it does not implement this prune. `GameEngine.h:82` opens upkeep, both main
phases, owned declare-attack segments and certain native cleanup segments; a
name containing “Upkeep” is not enough to identify the current timing context.
`ApplyUpkeepResponseStep` at~313 announces a response spell without resolving it;
each receipt/pass resolves only one object. `TurnSolver.cpp:130060` consumes
this same menu during main preparation. Thus the restriction must be visible to
menu validation/replay as well as the search, before ordinal assignment.

Smallest suitable API: add a default-allow provider predicate such as
`AllowPrioritySpellResponse(const GameState&, const Action&)`, called only while
appending candidate **Spell** responses in `CollectUpkeepResponses`. A candidate
argument permits a narrow Bolt variant and precise exclusions without rebuilding
all menus. The provider reads the live stack; a source number or a historical
plan prefix is insufficient. Keep all mandatory placement/resolution receipts,
all their existing disposition alternatives, and activation/payment handling.
No host “choose resolution[0]”, engine greedy decision, generic breadth cap,
mana-allocation branch, or new solver early return is needed.

CantripsProvider owns the judgement. Root/default provider permits everything.
Gate invocation to autonomous PaymentOwned control and bypass human play and
the applicable full `DecisionUnpruned()` gate. Explicit menus remain complete.
New `MTG_CANTRIPS_RESPONSE_PRUNE` defaults OFF through an appended per-job
HeuristicArm entry/shared reader, with ON/OFF/ON restoration in one process.
Do not use a process-static environment read for a pooled job's policy. A
provider answer must never cause an empty mandatory menu or renumber a stored
prefix under a different policy silently.

## Rules facts and static constructions

Priority exists after announcement and between object resolutions; responses
resolve before the older object. There is no priority during an individual
spell's resolution. Cast triggers wait above their spell, and a failed draw
causes loss at the next state-based check even if Brainstorm subsequently puts
cards back. These facts follow CR117.2e,117.3b–c,117.4,117.7,603.3 and704.5b in
the [official rules effective November6,2026](https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.txt).
The following examples are **static constructions, not executed fixtures or
observed seeded games**.

1. **Large-library same-turn lethal requires Opt above committed Brainstorm.**
   Main phase, land drop used, Brainstorm already paid and the sole spell on the
   stack. Hand contains only Opt. Exactly U and R remain payable after the
   Brainstorm payment. Opponent3; no available attacker or damage payoff is
   required for this supplied state. Library top is IslandA, IslandB, IslandC,
   Lightning Bolt, IslandD, followed by at least15 cards. Respond with Opt:
   bottomA, drawB; Brainstorm then drawsC/Bolt/D and puts back two Islands; cast
   Bolt with R for lethal. Resolve Brainstorm first: it drawsA/B/C. Keeping Opt
   requires putting two Islands on top. Opt can bottom one, but must draw the
   other; Bolt remains inaccessible with only R left. Putting Opt back cannot
   help. Three total lands already cover USER's floor; no lethal bucket override
   is involved. Both disposition pruning and full disposition search have the
   same difference. A fixture may also retain a newly cast, summoning-sick
   Guttersnipe with opponent3 after Brainstorm's cast trigger resolved: Opt's
   trigger leaves1, so reaching Bolt still distinguishes lethal. This version
   is compatible with three prior Bolt casts under that Guttersnipe (15damage)
   followed by Brainstorm's2; enough lands paid the earlier casts, leaving U/R.

   Suggested exact existing test seam (UNEXECUTED): in
   `test/unit/test_cantrips.cpp`, start `CS()`, set
   `stack_rules_observable=true`, `lands_played_this_turn=1`, opponent life3;
   add Island#1, Island#2, and Mountain#3 with `CP`; hand
   Brainstorm#50/Opt#51, and library Island#601/#602/#603, Bolt#604,
   Island#605 plus15 distinct numbered tail cards. Obtain Brainstorm's actual
   paid action from `GameEngine::UpkeepSpellOptions`, then
   `game.AnnounceUpkeepSpell` (not `ResolveC`, which skips announcement/payment).
   Assert exactly one Island paid, U/R remain, and the real stack is pending.
   Branch the copy at this committed state. Collect PaymentOwned menus with
   `CollectUpkeepResponses`; apply selected owned Spell/SpellResolve/Pass entries
   with `ApplyUpkeepResponseStep`. Enumerate legal resolution pins, checking the
   physical #604 in hand and a payable Bolt, rather than selecting menu.front.
   Response-Opt has a lethal completed line; all Brainstorm-first/then-Opt
   disposition pairs leave #604 undrawn. Repeat through the searched apply
   seam and controller-swapped setup, following existing owned Opt/Preordain
   tests at~1986. ROOT may choose the deployed-Guttersnipe version separately;
   it requires extra already-spent lands and does not fit the three-land setup.

2. **Deck-out rescue is a separate failure.** Pending Brainstorm with only two
   library cards, hand Bolt, payable R, opponent3. Bolt first wins; Brainstorm
   first attempts its third draw and loses. Putting two cards back does not
   erase that failed draw. An empty-library exclusion alone misses the case.
   Another ordering distinction: pending Opt, library3, held Brainstorm. Doing
   Brainstorm first can draw3/putback2 and leave Opt a safe draw; Opt first
   leaves only2 for Brainstorm. A guard based only on the top object's draw1
   misses the second case. No fixed “library>3” guard proves the general policy.

3. **Ponder/Brainstorm shuffle timing differs.** With Ponder committed, response
   Brainstorm can put two unwanted held cards back and Ponder can then shuffle
   them away. Ponder first followed by Brainstorm leaves its two putbacks on
   top. This proves different reachable states, not an executed earlier-win
   example. The same read/reorder/draw noncommutation applies to Opt and
   Preordain decisions; “all are cantrips” is not a proof.

4. **Portent and Ring are different boundaries.** Portent targets either library
   and its draw is a future upkeep trigger, not part of the current reorder.
   Brainstorm/Opt before a `NextTurnUpkeepDraw` receipt changes that draw; moving
   the response to main phase also crosses upkeep mana/draw boundaries. Ring
   loot has a compulsory draw/discard, Ring scry owns its controller's library,
   and temptation chooses the bearer with possible legend consequences. Preserve
   their full response menus. Check the **entire** stack, not just its top, when
   excluding these receipts: a spell response can be above an older Ring object.

5. **Cast damage, Talrand and payment stay observable.** Guttersnipe/FI can kill
   on a cast trigger before the waiting draw spell resolves. Talrand creates a
   blue2/2 flying Drake on cast; it has summoning sickness, but can be a legal
   bearer when an older temptation receipt eventually resolves. A pending
   legendary/bearer decision cannot be commuted merely by counting eventual
   tokens. Manamorphose pays its real upfront cost and chooses output colors
   before its draw: resolving it first increases available mana but also fixes
   colors before an above-stack Brainstorm/Opt could reveal a new need. That is
   not a universal payment/order dominance proof. Payer behavior and pending
   paid commitments must be tested through the real host, never by refunding
   the already-announced spell or branching mana allocations.

## Measurable variants and the size of the opportunity

**Narrow candidate:** defer only opponent-targeted Bolt above one owned cantrip
spell in our main phase, after all its cast triggers have resolved, with no
other stack/waiting objects, no draw replacements/foreign permanents and enough
library cards for its complete mandatory draw. Exclude Brainstorm/any put-back
or hand-discard payload: an accompanying singleton keep rule might remove the
held Bolt during resolution, so physical spell commutativity alone would not
justify that combined prune. Preserve all library-reading instant responses.
Passive-opponent damage commutes with a safe cantrip resolution in this
restricted setting; a delayed Bolt must use the actual pool after Manamorphose
resolves, without repricing its committed cost or assuming an unchosen output.
This
is a credible dominance argument to test, not an established source invariant
or measured win. Preserve self/creature-target Bolt responses and every ambiguous
state. If this is too small, do not broaden it by quietly reusing its argument.

**Broader experimental candidate:** exclude Brainstorm anywhere in the live
stack or held instant candidates, all non-main windows and all automatic/foreign
receipts anywhere in the stack; then defer the remaining library responses.
This avoids the concrete examples above but Opt/reorder/Manamorphose interactions
remain unproved. First collect an isolated OFF/ON census and quality oracle;
new evidence can justify a more specific rule. Do not call this whole proposal
safe merely because the exclusions are numerous.

The existing immutable three-arm development census is only one physical game,
seed7006/gi5/d5b20, source2a, same Release: baseline319083units;
bucket397522; firm-scry354354 (allT5, latter two actual turn records identical).
Firm-scry saves10.86% versus bucket but still costs11.05% above baseline.
Aggregate all-arm children789629/endpoints206345 include Spell55404/281 and
SpellResolve254454/181998; the endpoint number labels the **last** step only.
It neither identifies how many response spells were above pending cantrips nor
the eligible fraction after exclusions. It cannot establish that this response
rule buys most branching. Whole-disposition pin width is a separate source of
SpellResolve children; the new Ponder experiment is still unexecuted here.
No different clearly stronger existing Cantrips prune has demonstrated savings
in this review. Avoid another generic search optimization to fill that gap.

## Exact validation and handoff to ROOT

Before a broad A/B, author real-host fixtures for construction1 (both controllers,
exact two remaining mana, every putback/Opt choice, ON still admits its winning
response); construction2 (failed third draw remains fatal); Ponder shuffle after
Brainstorm; low-library Brainstorm before Opt; Portent delayed draw under upkeep
and compressed opponent upkeep; Ring loot/scry/bearer with a spell above the
receipt; Guttersnipe/FI lethal cast trigger before draw; Talrand token available
to an older bearer choice; and Manamorphose actual upfront payment/output color
selection plus a prior committed spell. Use physical identities and apply
through both executor and search; menu existence alone does not prove the draw
or payment result. Preserve full human/Explicit/unpruned menus and other
providers; test stale-script rejection and pooled ON/OFF/ON restoration.

For a narrow Bolt experiment, fixtures should prove the intended removed response
and that its delayed line is actually payable and reaches the same result, plus
all guard failures leaving it present. For a broader experiment, first require
the known winning Opt/Brainstorm line remains reachable rather than accepting
its loss as a performance tradeoff. Add eligible/deferred counters by actual
stack source/context and per-arm emitted children/endpoints; do not infer
attribution from the all-arm endpoint labels. Then compare same-binary per-game
turns/digests/work, shipped d3/d5 budgets and unbounded d8 recovery for every
slower game, disjoint held-out seeds, and decoupled shuffle ensembles where a
shuffle participates. Large runs use current-source PGO. Require real cost
saving and quality parity with every moved game explained before adoption.

ROOT next action: review this bounded result while its frozen reorder build and
verification finish; decide whether the narrow candidate merits measurement.
The preexisting original Ring four strict-floor missed-kill assertions remain
open (`all_checks_passed=false`). USER's lethal-floor exception is unanswered;
this review changes neither that policy nor no-trade defaults/control-mode.

## ROOT execution addendum — 2026-12-22 16:46 UTC

The first large-library Brainstorm/Opt construction is now execution-backed:
private test-onlycommit04d53d75e, unchanged sourcef733/testd45, immutable
OUTR/mtg-cantrips-test.pre-guard. Actual test
`Cantrips response safety: Opt above paid Brainstorm reaches a Bolt that resolving first cannot`
passed1case/428assertions, normal0 in pre-guard-response-isolated.log. It covers
bothcontrollers, full/pruned disposition policies, actual payment, all
resolution choices, physicalBolt604, actual R-paid kill, and searched-prefix
replay. Every Brainstorm-first/then-Opt outcome keeps604 in the library. No
response restriction was implemented or used. The other examples above remain
static/unexecuted. Two independent reorder followup fixtures had setup mistakes
and were repaired test-only; their first failed run supplies no engine-bug claim.
