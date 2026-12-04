# Keep Mana — does the weak depth-0 policy break the search's rollouts? (evaluation brief)

USER (2026-12-03), verbatim: *"We might want to evaluate whether the depth 0 problems are breaking anything for
rollouts. If they are we might need to do a bit of work there."* and then: *"Essentially I'm not worried about depth 0
much in particular, but I am concerned about having really low quality leaves."*

**So the target is LEAF QUALITY, not d0 play as such.** d0's own win rate is only interesting as a cause. The core
measurement is: how wrong are the values the search assigns at its leaves (the beyond-horizon playout's win turn, and
the no-win tie-break), compared with a stronger evaluation of the SAME leaf position, and does that error change
which plan the search commits to.

Your job is the EVALUATION: decide, with evidence, whether d0's weaknesses cost the searched play (d3/d5) win turns
through the leaves, and if so, which weaknesses and how much. Propose fixes, ranked by payoff. Do NOT ship a fix in
this task. You may build an env-gated PROBE to test a hypothesis (see "Building"), but it stays default-off and
uncommitted on the shared branch unless the parent says otherwise.

## Setup
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana`, branch `keepmana-analysis` (LOCAL; never push).
  Use absolute paths; never `cd` inside a compound command; never wrap commands in `timeout`.
- Read: `CLAUDE.md` (NO GREEDY rule, completeness rule, the adoption bar), `.claude/skills/analyze-deck.md` section
  "5i. Rollout-quality diagnosis" and `docs/design/dragonstorm-d0-divergence-digest.md` (the method and its two
  guardrails: COUNT != COST; judge option-prunes on SHIPPED-config play, prefer information-ADDING rules), and the
  ledger `docs/design/analysis-Keep Mana.md` (Standing decisions, Phase A, Phase B incl. "Disclosed gaps", Cost work,
  5a, 5b).
- Card data: `src/cards/data/cards.json` (Rule 0; never from memory).
- Another agent (phase C) is editing `src/ai/ManaPayment.*`, `src/ai/EngineFlags.h`, `test/unit/test_keep_mana.cpp`
  and rebuilding `build/Release`. Do not touch those files or that build. For measurements use the FROZEN binary
  `build/scratch/keepmana/mullab/mtg` (commit 8638e11df; autonomous play is identical to what phase C will land).

## CPU: 2 threads (`taskset -c 4-5`) until the parent tells you more cores are free. USER cap: 6 for the session.
Pool runs into ONE `mtg --batch <manifest>` where you can. Wait on runs with a `run_in_background` waiter on a DONE
marker (`setsid nohup ... & echo $!` returns setsid's PID, not the child's).

## Known facts to start from
- 5b (seed 2002): d0 avg 7.700 with **111/300 unwon by T8**; d3 b10 6.167 (60 g); d5 b20 6.133 (30 g).
- Phase B: "Depth 0 never runs the loop: d0 does not offer a second Emrakul while one is ours (the duplicate-legend
  gate, USER 2026-08-29 / 2026-11-18). Searched play (d >= 1) and the rollouts inside it do." The beyond-horizon playout
  IS greedy d0, so a leaf whose loop starts past the horizon is valued without it. The duplicate-legend gate is a USER
  ruling: if it turns out to matter, report it with evidence; do not change it.
- The no-win tie-break (`GradesNoWinLeaf`, opponent life) prices stored mana/ramp at zero (5c2 failure mode).
  Seed 2031 gi29: Myriad Landscape never activated, Kruphix never cast, unwon at b1000.
- Cost: ~90% of a game's units are mulligan bottom-trial games (no keep table). For diagnostic runs you may set
  `MTG_BOTTOM_ROLLOUTS=0` on BOTH arms of any comparison (it changes kept hands, so say so); never compare across it.

## Questions to answer
0. **Leaf fidelity (the headline).** Sample leaf positions the d3/d5 search actually evaluates (or the root
   positions of real decisions, if leaf states are hard to dump), and compare the leaf's value (playout win turn, or
   the tie-break when unwon) against a stronger evaluation from the same position (searched continuation at more
   depth / large budget). Report the error distribution (exact / off by 1 / off by 2+ / "no win" when a win exists),
   which card patterns drive the large errors, and how often the error flips the search's chosen plan. Look for an
   existing dump/instrument first (`mtg --list-flags`; value-leaf generation tooling labels positions with a searched
   truth -- `.claude/skills/value-leaf.md` and its scripts may already do most of this).
1. **What does d0 fail to do in this deck?** Classify d0's misplays (5i steps 1-2: `MTG_DIVERGENCE_LOG` +
   `scripts/rollout_divergence_digest.py`, single-threaded, a few hundred decisions over >= 2 train seeds; and/or read
   d0 games' logs). Expected suspects: the Emrakul loop (duplicate-legend gate), Eye tutor use, Myriad activation,
   using banked/retained mana, Kozilek/Ulamog casting from retained pools, Awakening/Reclamation sequencing. Cost-weight
   by win-turn impact, never by count.
2. **Do those misplays reach the search's leaves?** How often does a rollout reach the horizon in a position where a
   kill or loop is available that d0 then fails to realise? Use existing instruments first (`MTG_ROLLOUT_STATS`,
   `--list-flags` for others); a small env-gated counter probe is fine if nothing existing answers it.
3. **Does it cost searched play win turns?** Per game: take d3 b10 / d5 b20 games and compare against a stronger
   reference on the same seeds (more depth at large budget, e.g. single games at `--depth 8 --budget-ms 0` where
   tractable, or d6/d7 at a big budget). Attribute each slower game: leaf misvaluation (the line was beyond the horizon
   and d0 could not see it), budget starvation, keep/bottom, or other. An information-adding probe (e.g. a provider
   lethal model that recognises "Eye + enough retained mana -> the Emrakul loop wins") that improves d3/d5 is the
   strongest evidence; report its effect paired, with every per-game move explained.

## Building (only if you need a probe)
Build in your OWN worktree: `git worktree add .claude/worktrees/keepmana-d0eval <current keepmana-analysis HEAD>`
(never `/tmp`), then `MTG_BUILD_JOBS=2 ./build.sh` inside it (taskset -c 4-5). Every new flag goes through
`EnvOn` (`.claude/skills/coding-conventions.md`). Leave the worktree in place; do not remove it.

## Context rule
At ~250K context: finish the step, write `logs/keepmana/d0eval-handoff.md` (findings with numbers and paths, what
remains in order, running jobs + DONE markers, the USER quote above verbatim) and stop with a short report naming it.
400K is the never-exceed limit.

## Report (short)
Verdict: does d0 break the rollouts for this deck (yes / no / partly), with the evidence (numbers, seeds, paths).
Each d0 weakness ranked by measured win-turn cost to SEARCHED play. Proposed fixes, ranked, each marked
information-adding vs option-pruning, and any that touch a USER-owned rule called out. Append a section
"## d0 / rollout evaluation" to the ledger (do not commit the ledger; the parent commits).
