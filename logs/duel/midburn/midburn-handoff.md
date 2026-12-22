# Midrange Burn duel (stage 1 -> 2) -- HANDOFF / checkpoint

Worktree `.claude/worktrees/duel-midburn`, branch `wip/duel-midburn` (from `origin/wip/duel-int` 33d43e73f). Push ONLY
`wip/duel-midburn`; never feature/control-mode or phase-1-2-deck-analyzer. Commits end with
"Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". Scratch: `build/scratch/duel/midburn/` (primary checkout).
Builds: `bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- <cmd>` (max 2 slots); never take claude_box.lock /
control-mode/BOX.lock. Never `timeout`, never run the viewer, never touch references/, leave the primary checkout's
test/ref_bench.json and o1.txt / r*.txt alone. Do not rebase while a build of this tree runs or is queued.

## OWNER: Codex session (handed over 2026-12-22 by the Claude subagent; the Claude waiter was stopped)
* Branch tip with all code: 92edde49c on wip/duel-midburn (later commits on top are handoff-text only).
* Running: lane job PID 1558199 (scripts/box_lane.sh -> chain1.sh); do NOT kill it. Completion marker:
  /workspaces/MagicDeckTester/build/scratch/duel/midburn/chain1/DONE ("OK build=0 units=<rc> duel=<rc>" or "FAIL build rc=N").
  Current step: chain1/STAGE. Wait with a PID/marker loop, e.g.
  `while kill -0 1558199 2>/dev/null && [ ! -f .../chain1/DONE ]; do sleep 30; done` (never pgrep -f).
* Next steps (no subagent tools needed): follow "Remaining, in order" below from step 2: build/unit failures ->
  fix + requeue chain1 in the lane (`bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- bash build/scratch/duel/midburn/chain1.sh`);
  then read the 16 traces, goldfish identity check, lever A/B (parent sizes it), update findings.md, push
  wip/duel-midburn only, report.

## USER rulings in force (verbatim, from docs/design/duel-small-set-stages.md and duel-review-set1-plan.md)
* "Let's actually replace Burn with Midrange Burn in our set." / "Because Burn is actually not a real deck we are
  using, just a one constructed by an agent."
* "I would like to have all of them able to play against each other before adding any other decks to that set."
* Stages: "1 -> 2 is just you going through an implementing everything that is 1v1 specific 2 -> 3 is additional
  inference to check for any missing possibilities and playing many test 1v1 games and perhaps even a agent play mode."
* "Another step we will need for many decks in the process is a heuristic creating one to make performance more
  acceptable and address quality concerns. Ideally you would suggest some up front before I even begin to review and
  test 1v1 deck play (based on performance or quality issues) and then we can add more later after I begin testing."
* "We may need to fiddle with the existing heuristics for 1v1. It's important that we don't just take the goldfish
  heuristics at face value. The existing five colour heuristic does not consider life loss."
* Burn order: B1 "That could be fine, but a lot of the time you want to hit different targets with blood and blaze and
  kill them both. However, if there is one high-value or only target that has 5 or less toughness hitting with both,
  blood first makes sense."; B2 "That makes sense to me."; B3 "Yes, we should consider this option." (Burn's levers live
  on wip/duel-burn-order; only the Blaze signature fix 5c05854bf is cherry-picked here.)
* Burn duel mulligans: "I would just leave it as-is pending a new mulligan table that we will eventually generate more
  applicable to 1v1." Orders: "For an order I want a full list with one item per position always."

## Done (commits on wip/duel-midburn, pushed; REBASED 2026-12-22 onto origin/wip/duel-int 7798276cf)
* 12fc52b35 cherry-pick of 5c05854bf (Searing Blaze opposing-creature pin keyed in both plan signatures).
* c112ce19c planeswalker support (projected loyalty, MsgKind::Loyalty, searched attack-a-planeswalker fan + combat
  routing + 704.5i at combat end, MTG_DUEL_PW_LEAF lever), Fireblast current land type, off-turn Magma Jet scry,
  MTG_MIDBURN_DUEL_GENERIC_DISCARD lever, test/unit/test_duel_midburn.cpp.
* c09ca8c50 off-turn Price of Progress (NonbasicBurnOptions) + Lavamancer at AfterCast when threatened, findings.md.
* 9861f3a59 audit.md + handoff. e72cdb542 test include fix.
* Syntax check (gcc -fsyntax-only on every touched TU): all of mine passed; the only TurnSolver error was the BASE
  branch's (DestroyUpToArtEnchOptions arity, fixed on duel-int, hence the rebase); the test needed
  DamageReflection.h via SpellEffects.h.

## Running (all in build/scratch/duel/midburn/)
* chain1 (`chain1.sh`), lane job PID in `chain1.pid` (1558199; queued in the lane at 2026-12-22 ~11:45Z):
  ./build.sh -> bin/mtg.mb1 (+ .commit) -> FULL units (`chain1/units.log`, ends "rc=") -> the 16-game duel check
  (`check1/manifest.json`, `check1/logs`, `check1/trace`, `check1/batch.out|err`). Markers: `chain1/STAGE`,
  `chain1/stages.log`, `chain1/DONE` ("OK build=0 units=<rc> duel=<rc>" or "FAIL build rc=").
  Arm a waiter on `chain1/DONE` (a file test loop), never pgrep -f.

## Remaining, in order
1. (syntax step done.)
2. When chain1/DONE lands: FAIL build -> read `chain1/build.log`, fix, requeue chain1 (lane). Units: every case must
   pass (test_duel_midburn.cpp is new; the fan test and the leaf test rest on assumptions: GenericProvider's AttackWith
   attacks with a lone Swiftspear vs an empty board; the idle plan exists with no actions; DefenderLeaf's board term
   is reached with a provider) -- root-cause, never weaken a test.
3. Read the 16 traces (`check1/trace/*_duel.json`, logs in `check1/logs`): grep `unsupported:`, aborts in batch.err,
   `SLOW-GAME`; look for Chandra being attacked (`[duel]`/combat lines), Loyalty messages ("loyalty #"), off-turn PoP
   ("Price of Progress -> each player"), Lavamancer after a cast, Fireblast vs Seas, face-vs-creature burn choices vs
   Stompy/Merfolk, Searing Blaze targets. Fix what is a defect; list misplays.
4. Goldfish identity: Midrange Burn goldfish digest must be unchanged except where a rules fix explains it (run a
   small goldfish batch of Midrange Burn on bin/mtg.mb1 vs a baseline built from 33d43e73f + e8d06082b, or confirm
   via the smoke tier on the integrated tip).
5. A/B for the two levers (arms C / P=MTG_DUEL_PW_LEAF / D=MTG_MIDBURN_DUEL_GENERIC_DISCARD via flags + duel.b_flags:
   `make_manifest.py <out> N '{"MTG_DUEL_PW_LEAF": true}'`), sized by the parent (big box), then the USER questions
   in findings.md get numbers.
6. Update findings.md; push wip/duel-midburn; report to the parent.

## Measurements
(none yet)

## Parent addendum 2026-12-22: removal-timing principle (USER, verbatim) -- applies to instant burn used as removal

*"Essentially the best timing for a removal spell is as late as possible, but before the target does something
negative to us (or positive for the opponent) or becomes untargetable. So that could be damaging us, it could be
reducing spells, it could be getting creatures through our blocks, it could be enabling a combo. We often would want
to bounce in response to sterling grove as well because that drastically limits our options. Similarily the reasons
you need to bounce Parallax Wave in response to Opalescence are that they can combo and remove your board and that
Parallax Wave becomes essentially untargetable."*

For Midrange Burn: an instant burn spell aimed at a creature/permanent should have a searched window at the last
point before the target acts (its attack / damage, a lord pumping attackers through our blocks, a cost reducer before
its spells) or becomes untargetable (e.g. in response to Sterling Grove vs EE), with "hold" always beside it. Do not
build it as a fixed main-phase cast. If this is out of your current scope, record it as owed in your handoff.
Full text: docs/design/duel-open-questions-2026-12-22.md, "Removal timing, general principle".

Cost reducers, USER 2026-12-22, verbatim: *"For spell reduction the reason you need to target the creature early is
that the player has priority on their turn, so if you let them cast something with the reduction they can and you
can't prevent them from getting the reduction."* -> the last window against a cost reducer is BEFORE its controller's
first main phase (our turn, end step at the latest, or their upkeep/draw step); the active player gets priority first,
so a response to the reduced spell is too late.
Follow-up, USER verbatim: *"Technically it would make sense to offer it main phase if the target is newly played, but
we cannot stop them from getting one cost reduction."* -> for a reducer cast THIS main phase, also offer a window at our
first priority after it resolves (in response to their next spell, which keeps its reduction, or when they pass).

## Parent addendum 2026-12-22: "as late as possible" timing principle (USER, verbatim)

*"Essentially the reasoning for the removal cast timing I mentioned is that later is always better if it has no
negative effects both because we get more information and because it is usually easier to cast them off guard. For
example if we are bouncing a creature in their attack phase after attackers are declared we can often take advantage
of that in blocking. Technically this is also true for creature deployment and other things. You do it as late as
possible while still casting it where you are allowed to and not missing out on any benefits. So this would mean that
a Kumena's Speaker would typically be deployed main 2 if casting and end of the opponents turn if using vial, whereas a
lordif you have creatures that can attack would be deployed main 1 while casting and the attack phase after blockers
are declared when using vial. A lord deployed with no board would be done in the same timing as Kumena's Speaker."*

Meaning (duel only; goldfish must not move):
- Every action at the LATEST point where it is legal and still collects all its benefits (information + surprise).
- Merfolk: a creature adding nothing to this turn's attack (Kumena's Speaker; a lord with no creature able to attack)
  is hard-cast MAIN 2, Vial-put at the END of the opponent's turn. A lord with creatures that can attack: hard-cast
  MAIN 1, Vial-put in combat AFTER blockers are declared. Bounce/removal on an attacker: after attackers are declared.
- Shape (NO-GREEDY): all timings stay searched options. The rule is the provider's ORDER (latest no-loss timing offered
  first) plus a TIE-BREAK (equal searched value -> the later timing). The search value cannot see the benefit
  (clairvoyant samples; the opponent model is never surprised), which is why the tie-break is needed.
- Full text: docs/design/duel-open-questions-2026-12-22.md, "As late as possible".

### Follow-up (USER, verbatim) -- REPLACES the tie-break shape above: it is a PRUNE

*"I don't think we need to do greedy to prune this. We can prune the earlier timings after verifying that they are
worse. This is not actually a greedy decision, just a provider heuristic that we can test. That said, it is a really
important rule and I'm sure we won't be able to test it in every case. I believe we can verify that it holds, though,
and logically it does as well. But where this can go south is if we miss a benefit for the opponent or a detriment for
us from waiting or on the other end overcorrect for a perceived benefit/detriment and cast too early."*

- Build: a provider prune (lever, default OFF until verified, then ON) removing EARLIER timings when a premise check
  says waiting loses nothing. Search still branches over what remains; hold / do-nothing never pruned.
- Premise check = per-card, side-agnostic list of early benefits / waiting costs (attacks or blocks this turn, lord
  pumps this turn's attackers, cantrip info used this turn, mana free now but not later, an opponent window closing,
  Vial counter mismatch later, ...). Any hit keeps the early timing.
- Verify both failure modes: (a) missed benefit -- DPE on every pruned decision + paired A/B; root-cause each
  non-clairvoyant loss (second seed set; both sides) and extend the premise list; (b) overcorrection -- count
  decisions where the premise kept an early timing and it was taken; DPE a sample to see whether later was as good.
- Report the counts + A/B to the parent for the USER.

### Second follow-up (USER, verbatim): how a human plays; cantrips first; counterspell decks hold draws

*"But essentially this does make sense because it fits with how a human plays. A human typically makes a plan from what
the cards they have in hand and then plays out the spells as late as they can without suffering any drawback. This
means a lot of things get cast main 2. Sometimes you need to cast something earlier because of mana being lost across
phases. The human usually plays cantrip draw effects before any of the other spells (even if they are instant) to
solidify the plan. Note that in counterspell decks draw is handled differently, you instead hold the draw until you see
whether you need to counter something and draw at their end of turn if not. That can even make sense if you have no
counterspell in hand because the opponent usually doesn't know whether you do or not."*

- Premise list gains: mana lost across phases (pool empties) keeps the early timing.
- Cantrips FIRST (draws, instants included, before the turn's other spells): the prune never pushes a cantrip later.
- Counterspell decks: instant draws are held until it is clear no counter is needed, then cast at the opponent's end
  step, even with no counter in hand (bluff). Per-deck property; Cyclone (Remand) is the small-set candidate -- confirm
  with the parent/USER before building. The opponent model does not price the bluff today; record that gap.

### Third follow-up (USER, verbatim)
*"Our opponent model does experience the effect of a bluff, though, since some of the futures will have disruptive
cards in hand. I guess we are lacking a serious counterspell deck, though."*
-> The bluff IS priced (the opponent's samples redraw our hidden hand). No small-set deck is a counterspell deck:
Cyclone keeps cantrips FIRST; the hold-draws rule waits for a future counterspell deck. Ignore "confirm Cyclone" above.

### Fourth follow-up (USER, verbatim) + a parent correction
*"The counterspell deck thing is actually more of a "your deck is filled with instants". When that is the case you may
as well hold the draw until the end of turn or, if you have enough mana, when you really need an answer."*
-> The property is INSTANT-HEAVY, not "counterspell deck": hold instant draws to the opponent's end step, or with
spare mana until an answer is needed. CORRECTION: Cyclone runs FOUR Remand (15/39 nonland instants incl. 4 Brainstorm,
4 Brainsurge, 1 LTP, 2 Song). Whether Cyclone counts is open with the USER; do not build it until answered.

### Fifth/sixth follow-ups (USER, verbatim): the windows of a held instant draw
*"The end of turn draw case I was thinking of is where it taps you out, but you may as well cast it earlier (in
response to a threat for example) if you don't have answers and have some extra mana."*
*"Counterspell decks particularly can benefit from drawing in response to a spell as long as it is one you want to
counter. If you don't care then the draw can wait."*
-> Windows (searched, hold beside them): (1) opponent's end step when the draw taps us out; (2) earlier, e.g. in
response to a threat, when we hold no answer and have spare mana; (3) counterspell deck: in response to a spell we
want to counter (not one we don't care about). Prune an earlier draw only when it taps us out, or we already hold an
answer, or the spell on the stack is not worth countering. Cyclone = open USER Q15 (default yes, plus an own-turn
exception when the draw can change this turn's play).
