# Wild Pair integrator brief -- shared rules for every implementation batch (binding)

You implement ONE batch of the Wild Pair deck onboarding in the worktree
`/workspaces/MagicDeckTester/.claude/worktrees/wildpair-20261225-claude` (branch `wip/wildpair-20261225-claude`).
Edit ONLY files in that worktree. Never touch `references/`, other worktrees, or the primary checkout
`/workspaces/MagicDeckTester` (read-only; you may READ its build/Release/compile_commands.json for compile flags).

## PHASE RULE (USER, verbatim): "You don't need to do any parts that need the CPU, but can just do the inference heavy parts at the start for now." "(until the others are done in which case we should continue with it)"
So: NO builds (no ./build.sh, no cmake, no make/ninja), NO engine runs, NO unit-test runs, NO box_lane jobs. The box is
saturated by other analyses. The ONLY compile allowed is `-fsyntax-only` on a SINGLE edited translation unit at a time
(take the flags for that TU from /workspaces/MagicDeckTester/build/Release/compile_commands.json, swap the source path
to the worktree's file and the include dirs to the worktree's src/, drop -o/-c, add -fsyntax-only; run them one after
another, never in parallel). git and python text tooling are fine. NO `timeout` anywhere (no `timeout N`, no Bash timeout
parameter).

## USER rulings (verbatim)
- ENGINE heuristic-free inside the search window: "Only heuristics in the provider are allowed to interfere with the search and there just to prune options."
- "In general, my rule is that we should not be branching on mana. Handling any complexity this brings is the mana solver's job."
- Target player: "targeting the player is correct, though the better way to do this is actually allow either and heuristically prune the target to be yourself" (direction per ability; the prune lives in the provider).
- "I do indeed want to collapse unnecessary search as much as possible even if it causes us to search further. Wasted work is wasted work regardless of the situation." A sound dominance or identity fold is default ON; a lossy narrowing is default OFF and a USER decision.
- The idle pass ("do nothing more") must remain at every search root. No unbudgeted-only changes. MTG_* flags only via EnvOn. Every effect in BOTH worlds (executor and rollout).
- Never rewrite cards.json with json.dumps; edit textually. Cast order, mulligan policy and card deferrals are USER decisions: state them, take a default, keep going.
- Every clause is implemented or bracket-noted with WHY. Any deferral is PROVISIONAL and goes in your report as a USER decision, with the default you took. Never block on a question: state it, take the default, continue.
- No greedy pick inside the search window (CLAUDE.md "NO GREEDY PICK INSIDE THE SEARCH WINDOW"): a decision with search depth remaining is branched (provider may order/restrict), never picked.
- Do not branch the game search on mana allocation (CLAUDE.md, USER 2026-12-16).

## Required reading before editing
CLAUDE.md (worktree), `.claude/skills/mtg-rules.md`, `.claude/skills/coding-conventions.md`, `.claude/skills/analyze-deck.md`
sections 2c/2c-bis/2c-ter/2d, `tools/play/DECISIONS.md` if you wire a viewer decision, the ledger
`docs/design/analysis-Wild Pair.md`, and the research notes for your batch in `docs/design/wildpair-research/`
(they hold file:line citations and drafts; line numbers may drift as earlier batches land -- re-grep).
Oracle text: `docs/design/wildpair-research/oracle.txt` (Scryfall) -- paste mana_cost/P/T verbatim from it.

## How to work
- Precedent first: copy the shape of the nearest existing card/param (the research names them). Executor (EffectHandler/
  SpellEffects/AIEngine/GameEngine) and rollout (TurnSolver apply_one / SimulateToEnd) must stay in lockstep; prefer a
  single shared helper both call.
- New params: CardParams field in src/cards/CardDatabase.h, parse in BuildParamsFromJson (CardDatabase.cpp), and check
  whether the card hash / signature / LandAbilityClasses / audit scripts need the key. Gate new per-deck behaviour on a
  deck trait stamp where the codebase does that (so other decks stay byte-identical).
- cards.json: edit textually (python string insertion or the Edit tool), never json.load+json.dumps. Validate after with
  `python3 -c "import json;json.load(open('src/cards/data/cards.json'))"`.
- Write unit tests for what you implement in the repo's existing unit-test style (find test/unit/ and a sibling test for
  the precedent you copied; register new files in the CMake list if tests are listed there). Do NOT build or run them.
  Scenarios likewise (find the existing scenario format) -- written, not run.
- `-fsyntax-only` each edited TU, one at a time, and fix errors. Note in your report which TUs you syntax-checked.
- Commit in coherent steps (message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`), then
  `git push origin HEAD` (the wip branch only). Never push `phase-1-2-deck-analyzer`, never use push_queue.
- Update the ledger's per-card table rows / commit list for your batch (keep edits small; the orchestrator owns the rest).

## Context rule (USER directive): when your context passes ~250K tokens, finish the current step (never leave a file
half-edited), commit WIP if consistent, write a handoff file `logs/wildpair/<batch>-handoff.md` (done with hashes; what
remains in order; every USER ruling above VERBATIM; open questions), push, and stop with a short report naming that file.
Normally stop between 250K and 350K; 400K is the never-exceed limit.

## Report back (compact, <1000 words)
Commits; per-card status; files touched; tests/scenarios written (paths); TUs syntax-checked; PROVISIONAL deferrals with
defaults; genuine USER questions; anything the next batch must know (changed function names, new helpers).
