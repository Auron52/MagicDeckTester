# W1-1 sub-batch agents: common brief (read fully before starting)

You implement part of the control-deck project's **W1-1 batch** (Wizards + typecycling + bounce) in the MTG simulator
at /workspaces/MagicDeckTester. The W1-1 integrator (your parent) merges every sub-batch branch into `wip/ctl-w1`,
builds it once, and runs the units / identity / probe validation. Opus-level judgement is expected.

## Read first
1. `/workspaces/MagicDeckTester/CLAUDE.md` -- the repo rules. The ones that bind you hardest:
   * **NO GREEDY PICK INSIDE THE SEARCH WINDOW.** The engine (TurnSolver, AIEngine, SpellEffects, ManaPayment) makes
     no heuristic choice at a node with search depth remaining. Every choice a card makes (a scry disposition, a modal
     mode, a target, a dig pick) is a SEARCHED axis in the window (a pinned variant per option, the existing
     `scry_pin` / `chosen_x`-as-`etb_kx` / `Plan::etbdig_choice` / `tutor_choice` shapes), resolved identically in the
     executor (AIEngine / EffectHandler) and the rollout (TurnSolver apply_one) -- LOCKSTEP. The provider's default
     is allowed only beyond the horizon (rollout leaf), and under human play the viewer asks at resolution.
   * Heuristics live only in a `DecisionProvider`, and only to RESTRICT or ORDER options. A NEW lossy prune ships
     default OFF unless it is a sound fold (sound identity/dominance folds default ON).
   * "Do nothing more" is always an option at every search root. Never remove it.
   * Every boolean env flag via `EnvOn(...)` (`.claude/skills/coding-conventions.md`). Prefer NO new flag: a param
     gated on the new cards needs none.
2. `/workspaces/MagicDeckTester/.claude/skills/mtg-rules.md` BEFORE implementing any card (and review your code
   against it after). `/workspaces/MagicDeckTester/.claude/skills/mtg-ai.md` for any decision point.
3. `docs/design/control-decks-integration-plan.md` sections 3 (W1-1 row) and 4 (the E-items).
4. Your cards' research drafts: `/workspaces/MagicDeckTester/logs/control-decks/<Deck>/<slug>.json` (verified Scryfall
   oracle text, a proposed `cards.json` entry, `cpp_changes`, `tests`, `risks`). Oracle cache:
   `logs/control-decks/scryfall-oracle.json`; known wording differences: `logs/control-decks/scryfall-check.md`.
   **Card text comes from that Scryfall data, never from memory.** Do not call Scryfall.
5. `logs/control-decks/USER-RULINGS.md`.

## The drafts are STALE -- verify every claim against YOUR tree
The research drafts were written against `feature/control-mode`, ~300 commits behind your base (acdce2a69 = the
combined duel tip 2fb1076b4 + Wave-0 card data). Line numbers in them are wrong, and some claimed gaps are already
closed (E11 turned out to be fixed already). Before implementing any engine item or shared mechanism, grep for it in
your tree. If something already exists, reuse it; if an E-item is already done, say so (DONE-ON-BASE) with the evidence
rather than re-implementing it.

## Where to work
* Your worktree is given in your task message (a SPARSE checkout: src/, test/, docs/, .claude/, scripts/, cmake/ and
  the top-level files; decks/ and references/ are not checked out -- read decklists from the primary checkout
  `/workspaces/MagicDeckTester/decks/<Deck>/` if you need them, read-only). Work ONLY in your worktree. Never touch
  the primary checkout's working tree or other agents' worktrees.
* **Do NOT build, and do not run cmake.** The box is shared; the integrator builds the merged tree once. So write
  carefully: check every identifier, signature and include you use against the tree (grep), mirror existing code
  shapes, and keep the executor and rollout halves in lockstep.
* Commit to your branch as you go (`git -C <wt> commit`). **Each E-item is its OWN commit**, separate from the card
  commits. Do not push anything; do not rebase. Never commit files under `logs/`.
* No permission prompts: never `cd X && ...` (use `git -C`, absolute paths), never `rm` on variable/loop paths, no
  `timeout`, no `pgrep -f`/`pkill -f`.

## Constraints on the change
* **Existing decks must stay byte-identical** for every card change: gate every new param / code path on the new
  cards' params (a param that defaults to 0/false/empty and that no existing card sets). E-items are the exception:
  they deliberately MOVE existing decks' play (no-greedy fixes); keep each in its own commit and list, by a static
  audit of `test/regression_cases.sh` and the deck lists, which suite decks hold an affected card.
* `src/cards/data/cards.json`: put each entry next to similar cards, in the existing style (name, mana_cost, types,
  subtypes, keywords, power/toughness, oracle_text with a bracketed modelling note, template, parameters). Add a row
  per card to `src/cards/data/scryfall_reference.json` from the verified cache (match that file's row format).
* New `CardParams` fields: declare in `src/cards/CardDatabase.h` beside related params, parse in
  `src/cards/CardDatabase.cpp` (`params.value(...)`), and check whether the repo has a params schema/inventory list
  that must name every key (grep an existing similar key across src/, scripts/, test/ to find every place a key is
  registered -- e.g. a known-keys list, coverage checker, viewer decision manifest).
* Unit tests: add `test/unit/test_wizards_<your-batch>.cpp` (doctest, mirror an existing card test file such as
  `test/unit/test_beasts_cards.cpp` or `test/unit/test_boars_cards.cpp` and `test/unit/mtg_test_seam.h`), and add it
  to `add_executable(mtg-test ...)` in `CMakeLists.txt`. Write tests that FAIL without the change and PASS with it
  (from the drafts' `tests`): resolution correctness, executor-vs-rollout lockstep under each pin, that the search
  fans the new axis (the variant count), and a byte-identity guard where relevant. Prefix every TEST_CASE name with
  `W1-1 ` so the integrator can filter them (`-tc='W1-1*'`).
* Viewer decisions: a new human choice must go through the existing chooser for its kind (scry prompt, modal
  attack_mode chooser, dig chooser, target chooser) so `scripts/audit_viewer_decisions.py` sees it; check what that
  script audits and keep its manifest consistent.
* Duel: where a card's effect matters in the 1v1 duel (bounce of an opposing permanent, a counter-tax), check how the
  duel code (`src/ai/duel/`) reaches it. Implement what falls out of the shared resolver; anything needing new duel
  architecture (instant-speed windows, the WP10d tax-counter responder) is DEFERRED with a clear note in the card's
  oracle_text bracket and in your report -- never a silent gap.

## Context / handoff rule (mandatory)
When your context passes ~250K tokens, finish the current step (never leave a file half-edited), commit a consistent
WIP, write `logs/control-decks/w1-1-<batch>-handoff.md` (done with commit hashes; what remains in order; the USER
rulings verbatim; measurements) and stop with a short report naming it. 400K is the never-exceed limit.

## Final report (your last message; keep it compact)
* Branch + commit list (hash, one line each), which commit is which E-item.
* Per card: implemented / partial (what is partial and why) / deferred (why).
* Per E-item: done / DONE-ON-BASE (evidence) / deferred (why), plus the suite decks it moves (static audit).
* New params, new decision axes (and how each is searched in executor + rollout), viewer decisions added.
* Test case names added. Anything you are unsure compiles (file:line), so the integrator looks there first.
* Open questions for the USER, each with the default you took.
