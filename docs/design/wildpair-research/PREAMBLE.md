# Wild Pair research brief -- shared rules (read fully; these are binding)

You are a READ-ONLY research subagent for the Wild Pair deck onboarding (MagicDeckTester, an MTG goldfish simulator).
Code to read: /workspaces/MagicDeckTester/.claude/worktrees/wildpair-20261225-claude (branch wip/wildpair-20261225-claude).
Do NOT edit any file in any tree. Do NOT build, run the engine, run unit tests, or use box_lane (the box is saturated by
other analyses; PHASE RULE from the USER, verbatim: "You don't need to do any parts that need the CPU, but can just do the
inference heavy parts at the start for now."). git/grep/python text tooling only. NO `timeout` anywhere. Never touch
references/, other worktrees, or the primary checkout /workspaces/MagicDeckTester (read-only). Never push anything.
Scratch you may write: /workspaces/MagicDeckTester/build/scratch/claude-wildpair/research/ (write your full findings
there as <yourtopic>.md, and return a COMPACT summary).

Authoritative oracle text + P/T + rulings (fetched from Scryfall 2026-12-25): 
/workspaces/MagicDeckTester/build/scratch/claude-wildpair/research/oracle.txt  -- use ONLY this, never recall.
Read first: CLAUDE.md in the worktree, .claude/skills/mtg-rules.md, .claude/skills/analyze-deck.md sections 2a-2d
(implementation tiers, 2c-ter viewer decision buckets), tools/play/DECISIONS.md (viewer decision registry).

## USER rulings (verbatim, binding on every design you propose)
- ENGINE heuristic-free inside the search window: "Only heuristics in the provider are allowed to interfere with the search and there just to prune options."
- "In general, my rule is that we should not be branching on mana. Handling any complexity this brings is the mana solver's job."
- Target player: "targeting the player is correct, though the better way to do this is actually allow either and heuristically prune the target to be yourself" (direction per ability; the prune lives in the provider).
- "I do indeed want to collapse unnecessary search as much as possible even if it causes us to search further. Wasted work is wasted work regardless of the situation." A sound dominance or identity fold is default ON; a lossy narrowing is default OFF and a USER decision.
- The idle pass ("do nothing more") must remain at every search root. No unbudgeted-only changes. MTG_* flags only via EnvOn. Every effect in BOTH worlds (executor and rollout).
- Never rewrite cards.json with json.dumps; edit textually. Cast order, mulligan policy and card deferrals are USER decisions: state them, take a default, keep going.
- Every clause is implemented or bracket-noted with WHY (a bracket note is acceptable only for a genuinely inert-in-goldfish or Tier-4 clause). Any deferral is PROVISIONAL (USER decision).

## Context rule (USER, verbatim spirit): when your context passes ~250K tokens, finish the current step, write your
findings file, and stop with a short report naming that file. 400K is the never-exceed limit. Keep reads targeted:
TurnSolver.cpp is ~169K lines -- grep, then read windows; never read it whole.

## What to return (compact; your full notes go in your scratch .md)
Per card: {name, tier (1-4), cards_json_entry draft (exact JSON text, mana_cost pasted from oracle.txt, P/T, oracle_text
with bracket notes), cpp_changes:[{file, function/approx line, what, executor-or-rollout-or-both}], viewer_decisions:
[{choice, bucket A/B, wiring}], deferrals:[{clause, why inert, PROVISIONAL}], open_questions}. Name existing
precedents (param names, functions, cards) you would reuse, with file:line. Flag anything where the engine's current
model makes a clause impossible without a larger change.
