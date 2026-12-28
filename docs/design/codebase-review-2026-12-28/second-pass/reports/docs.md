# Review: docs/, CLAUDE.md and .claude/skills

Read-only. Nothing was built or run. Paths are relative to the snapshot. "Counted" means a script over the snapshot
(all `.md .py .sh .cpp .h .js .json .txt` files, matching by file name). READ means I read the passage.
None of these changes can alter play. Unless an item says otherwise, it is byte-identical and touches only Markdown.
Two practical facts for whoever acts on this:

- A push that touches only `docs/`, `CLAUDE.md` or `.claude/` is ungated, so it costs other sessions no rebuild.
- 374 of the 1,283 design files are named in `src/` comments. Moving one of those means editing `src/`, which is gated and forces a
  rebuild. **Archive only files that no code names.** The lists below obey that.

## State in one table (counted)

| | Count | Size |
|---|---|---|
| Files under `docs/design/` | 1,284 | 32.5 MB |
| Top-level `.md` | 981 plus the index | 29.7 MB |
| ... linked from the index (`docs/design/README.md`) | 115 | |
| ... not in the index | 866 | |
| ... named by no other file | 204 | 2.9 MB |
| Deck ledgers (`analysis-*.md`) | 85 | 11.6 MB |
| Loose `.py` / `.patch` / `.json` / `.csv` | 50 | 0.65 MB |
| `CLAUDE.md` | 1,245 lines | 105 KB |
| 11 skills | | 473 KB |

`code-pruning-and-refactor-backlog.md` recorded 533 `.md` files here on 2026-10-17, so the directory has roughly doubled in ten weeks.

---

## Findings, most valuable first

### docs-1. The rule on lossy pruning says two things; the USER should state which governs what (value: high)
**READ.**
- `CLAUDE.md:547-549`: a lever that changes what the engine can find at unlimited budget "is **lossy and is out** — no quality A/B at the shipped budget can buy it in".
- `CLAUDE.md:523-526`: a lossy narrowing must "earn it, default OFF until measured", that is, an A/B can buy it in.
- `CLAUDE.md:363-365`: "A lossy narrowing or heuristic still earns adoption through a held-out A/B".
- `CLAUDE.md:161-162`: heuristics in a provider may "RESTRICT or ORDER options (a tested one-option prune ... is fine)". Such a prune also hides lines at any budget.
- `heuristic-optimization.md:36-65` (Rule 0b) forbids caps, and `:67-87` (Rule 0c) makes one option the provider default.

These fit together if the first is about engine machinery and the others about provider heuristics. Rule 0c says so in one sentence
(`:79-81`); `CLAUDE.md` never does. An agent reading only the first will reject provider prunes the USER wants. One reading only the
second will ship an engine cap behind an A/B.
**Change:** put one table at the top of a merged "Search rules" section: (a) engine: identity folds and proven dominance, on by default;
(b) engine: anything else that hides a line, never, use a price or a wave; (c) provider: may prune, needs a held-out A/B, or the USER
where the policy is the USER's. **This is my reading, so the USER must confirm it.** Lines: about 10 added. Risk: misstating a ruling if
unconfirmed. Effort S.

### docs-2. The journal rule and two skill passages describe a resume gate that was removed (value: high)
Extends item 12 of `tooling.md`, which found the `CLAUDE.md` half.
**READ.** The engine: "THE CAP R IS NOT AN IDENTITY FIELD -- A RECIPE CHANGE CARRIES EVERY ROLLOUT (USER 2026-10-19 ...)"
(`src/analyzer/ExhaustiveKeep.cpp:4146`). `scripts/mullgen.sh:616-624` agrees. Still saying the opposite:
- `CLAUDE.md:962-969`: lists R in the gate and orders "match the recipe to its R".
- `.claude/skills/mulligan-profile.md:45-50`: the gate keys on "... / R / PlayIdentityAllows", and "the opposite of the recipe/R mismatch that destroyed one".
- `.claude/skills/mulligan-profile.md:194-196`: the same field list ("cap `R`").
- `docs/design/journal-r-guard-discards-valid-floor-work.md:3`: "deferred, diagnosed, not implemented". It has since been implemented.
- `scripts/mullgen.sh:648-659`: messages for an R mismatch that can no longer be reached, because R is never put in `want`.

**Change:** drop R from the lists and mark the design doc DONE. Keep the rest of the rule: copy the journal aside first, and read which
field refused. The dead branch in `mullgen.sh` is about 14 lines (counting its R sentence at `:657-658`); that edit may be gated.
**Benefit:** an agent holding an R=30 journal will not restart or refuse a legitimate `complete` run. Risk: low. Effort S.

### docs-3. The onboarding order in `analyze-deck` contradicts the current pipeline (value: high)
**READ.**
- `analyze-deck.md:352-369` (Stage 4): mulligan generation "is the **LAST stage and the USER kicks it off**". It cites `deck-onboarding-hardening.md`, "Pipeline ordering", which says the same.
- `analyze-deck.md:367-369`: any later engine change "invalidates it".
- `CLAUDE.md:689-697`, `mulligan-profile.md:72-74`, `value-leaf.md:67-71`: the order is profile, mulligan, value leaf (USER 2026-10-18).
- `mulligan-profile.md:145-165`: a finished table is not invalidated by later commits.

**Change:** Stage 4 should say "not part of analyze; the order afterwards is in CLAUDE.md" and drop the invalidation claim. Add a dated
note to `deck-onboarding-hardening.md`. Whether the USER still starts the mulligan stage personally is not settled by the later ruling.
Keep that sentence and ask. Lines: about 15. Effort S.

### docs-4. `analyze-deck` tells agents to add overnight rows at the old, expensive shape (value: high)
**READ.** `analyze-deck.md:395-399`: "overnight d0 x4 @2000, d3 x4 @1000 b20, d5 x4 @500 b40". The ruling of 2026-10-10 is that a new deck
enters with d0 4x2000, d3 4x400 b10, d5 4x300 b20 and grows at keep-table adoption (`regression-testing.md:805-833`, `CLAUDE.md:677-681`).
A deck without a keep table is at its dearest at that point (Bruna was 28.6% of the tier).
The same passage (`:413-416`) lets the USER sign off `regression_tiers:too_slow` and never mentions the 0.65x cost bar, which comes nearly 600 lines later.
**Change:** replace the shape with a link to "Sizing a deck's overnight rows", and name the cost gate as step 0. Lines: about 6. Effort S.

### docs-5. The overnight cadence is still contradicted in five places and one more skill (value: high)
The rule (`CLAUDE.md:354-365`) is occasional, about once a day, never between fixes. **READ**, still saying otherwise:
- `regression-testing.md:298`: the heading "If your evidence says a tier WILL regress, rebaseline that tier NOW". The body below it says the opposite.
- `regression-testing.md:75`: cadence "any time — see below".
- `regression-testing.md:87-94`: "If you have a reason to think a tier is stale, just run it", resting on a 12 min 52 s figure. The table 15 lines above gives 73 min, and 10 h 52 min on the 12-thread box.
- `regression-testing.md:351-379`: tells the story of an un-rebaselined overnight tier as a fault, with "This is not hypothetical either".
- `value-leaf.md:532-533`: "an overnight tier for anything that moves a `value_trust_depth`". Its own `:291` says overnight is left to the periodic run.

Also `heuristic-optimization.md:132-134` and `:312` say to confirm on the overnight tier; the rule asks for a scoped, pooled held-out A/B.
**Change:** retitle the section "The overnight tier: periodic, about once a day", delete the 12-minute note, and fix the other lines.
About 25 lines removed. Effort S.

### docs-6. The heuristic-tuning loop breaks three standing rules (value: high)
**READ.** `heuristic-optimization.md:117-125`, the recipe an agent will copy:
- `for V in 0 1 2 3; do MTG_RANK_VARIANT=$V bash test/regression.sh --smoke > /tmp/sweep_v$V.txt; done`. This is one invocation per arm, which `CLAUDE.md:464-481` forbids. Full smoke now takes 89-157 min on the 12-thread box (tooling review), so four arms are most of a working day.
- It writes results to `/tmp`; the rule is `logs/` or `build/scratch/`.
- The selector is raw `getenv`, where `coding-conventions.md` rule 3 asks for `EnvInt`. An environment variable also cannot differ between jobs of one batch, which is why the loop exists.

**Change:** rewrite steps 3-5 around a registered per-job flag and one `mtg --batch` manifest holding every arm.
`[[regression-cadence]]` at `:287` points at someone's private memory; delete it. About 15 lines. Effort S.

### docs-7. The index misleads: 866 of 981 documents are missing, and it lists shipped work as open (value: high)
**Counted / READ.** `docs/design/README.md` was last changed on 2026-08-28 (git log). It opens with "108 documents, ~1.6 MB" and promises
that without it "a measured dead end gets re-implemented". It lacks 26 documents that `CLAUDE.md` or the skills cite, among them
`no-greedy-in-search-window.md`, `keepgen-no-off-switches.md` and `horizon-honest-leaf.md`. Tags contradicted by the document's own header:

| Document | Index says | Document says |
|---|---|---|
| `searched-cleanup-discard.md` | DEFERRED, "ships OFF" | ADOPTED, default on (`src/ai/AIEngine.cpp:760` agrees) |
| `slivers-restricted-mana-tap-order-bug.md` | OPEN | both bugs fixed 2026-07-26 |
| `fallback-budget-renewal-handoff.md` | DEFERRED, "Set up, never measured" | DONE / SUPERSEDED |
| `escalation-beam-verify.md` | OPEN | ADOPTED and SHIPPED 2026-07-19 |
| `same-turn-cost-reduction-fidelity.md` | OPEN | fix built behind a flag, only the A/B is owed |
| `bottomcards-undercount-beyond-maxmull.md` | OPEN | largely moot; `max_mull` is fixed at 6 |

I checked nine index rows of this kind and six were wrong.
**Change:** stop writing the index by hand. Give each live document a three-line header (`Status:` with a fixed vocabulary, `Area:`,
`Summary:`) and generate the index from it, with a `--check` mode like `scripts/sync_codex_skills.py` has. Keep the "Dead ends" table by
hand: it is the valuable part. At least 434 files, ledgers included, have no "Status" text at all, so do this after the archive pass.
Two manual sweeps (2026-09-03, about 90 documents; 2026-10-17, about 70) did not last, which is the case for generating it.
Effort M. Risk: none.

### docs-8. Shorten CLAUDE.md to about 40 KB without dropping a ruling (value: high)
Extends item 12 of `tooling.md` with sizes and an outline. **Counted**, characters per rule:

| Rule | Lines | Characters |
|---|---|---|
| Push queue | 725-829 | 10,200 |
| Regression suite before generators, cost bar | 615-688 | 7,075 |
| Play server and references | 101-156 | 4,832 |
| Two-hour status timer | 420-463 | 4,349 |
| Budget and completeness | 542-588 | 4,334 |
| Collapse wasted search | 492-530 | 3,397 |
| Host drive or build volume | 889-925 | 3,296 |
| Never block on a question | 247-285 | 3,209 |
| Generation order | 689-724 | 3,134 |
| The skill sections, together | 1036-1245 | about 16,000 |

Much of the length is incident history, and the skill sections repeat what each skill's introduction says. The full outline is in
"Proposed CLAUDE.md" below. Effort M. Risk: softening a ruling, so check that each of the 97 `*"..."*` quotations is still present
in either `CLAUDE.md` or the linked file, and let the USER read the diff.

### docs-9. Archive or delete about 300 files that nothing in the code names (value: medium)
**Counted.** Lists by action are at the end. In short:

| Action | Files | Size |
|---|---|---|
| Remove from the tree: loose scripts, patches and JSON receipts | 50 | 0.65 MB |
| Remove, keeping each README: 18 `cantrips-*` / `notrade-*` evidence directories | 180 | 1.14 MB |
| Archive now: handoffs, checkpoints and run records last dated before 2026-12-15 | 53 | 1.85 MB |
| Archive when the owner confirms the work is closed: the same kinds, dated later | 48 | 0.89 MB |
| Archive: documents that call themselves superseded | 10 | 0.09 MB |

**Change:** archive means `git mv` to `docs/archive/<year-month>/`, with a grep for each file name in the same commit to fix links.
Before moving a handoff, copy any open item or USER ruling into the live document. For example,
`handoff-mana-chain-to-claude-2026-11-17.md` (698 KB, the largest document) ends with "User decisions and operational constraints".
The saving is in searching, not disk: these files fill every grep over `docs/`. Risk: losing an unlisted open item, hence the read-first step.
Effort M.

### docs-10. The same ruling is copied into three to five files, and the copies drift (value: medium)
**Counted / READ.**
- The 0.65x paragraph, with the same USER quotations: `CLAUDE.md:632-677`, `analyze-deck.md:996-1020`, `mulligan-profile.md:68`, `value-leaf.md:62`, `regression-testing.md:763-778`.
- "Never block on a question", with the Mirrorwing story: `CLAUDE.md:247-285`, `mulligan-profile.md:100-115`, `value-leaf.md:85-100`, `analyze-deck.md:5`.
- PGO+LTO: `CLAUDE.md:28-39`, and a section each in `mulligan-profile.md`, `value-leaf.md`, `deck-screening.md`, `regression-testing.md`.
- "Only a heuristic may narrow the search": `analyze-deck.md:56-105` and `mtg-ai.md:53-90`.

docs-2, -3, -5 and -11 are each a copy that was missed when the rule changed.
**Change:** one owner per rule; everywhere else one sentence and a link. Suggested owners: cost bar, `regression-testing.md`; narrowing,
`mtg-ai.md`; blocking, `CLAUDE.md`; PGO, `CLAUDE.md`. Roughly 150-200 lines removed (estimate). Effort M.

### docs-11. The Sonnet pin that CLAUDE.md overrides is still in the skills (value: medium)
**READ.** `CLAUDE.md:198-212` says pick the model on difficulty and "OVERRIDES the `model: 'sonnet'` pin in `.claude/skills/claude-play.md`".
The pin is still at `claude-play.md:319-327`, `analyze-deck.md:37`, `:579` and `:585`. `claude-play.md:290` also says a Codex parent uses
Codex agents, which a fixed Sonnet instruction contradicts.
**Change:** fix the skills, then delete the override paragraph from `CLAUDE.md`. Keep the 15-20 game size as guidance.
About 12 lines removed. Effort S.

### docs-12. Large parts of `mtg-ai.md` describe a design that no longer exists (value: medium)
**READ and counted.**
- `:21`: "The current engine fires triggered abilities immediately rather than queuing them on the stack ... sufficient for the current mono-red burn card set". `EntryType::Triggered` occurs 26 times in `src/`.
- `:129`: "when the first two-colour deck is added".
- `:177-300`: rule-based land, spell and attack selection. The skill itself says at `:475` that search is the primary route.
- `:316-342`: `evaluateBoard`, which exists nowhere in `src/`. Its pseudocode also counts the player's life twice. `canWinThisTurn` and `landDropsAvailable` do not exist either.
- `:445-452`: "Only the rollout leaf is charged. Interior node expansion is free." The engine now charges at many places besides the leaf: `namespace unitsite`, `src/ai/TurnSolver.cpp:1585-1599`, lists second-main, main-phase, wave and lookahead loops.

`CLAUDE.md:1102` sends agents here "Before implementing any AI decision point ... for the heuristic ordering", which steers them towards
the greedy choices the engine rule forbids.
**Change:** delete `:177-342` (first check whether target-selection or X-value notes there are still used), rewrite the introduction and
the budget section, and keep the invariant, budget triage, provider and hard-constraint sections. About 170 lines removed. Effort M.

### docs-13. `mtg-rules.md` card stubs are in the wrong language and shape (value: medium)
**READ.** `mtg-rules.md:636-712` gives stubs such as `class [CardName]ETBTrigger extends TriggeredAbility { ... boolean ... === ... }`:
TypeScript, one class per card. The engine is C++ and cards are `cards.json` entries with parameters. `effectivePower`, used in the
skills, is `EffectivePower` in the code.
**Change:** replace the stubs with a pointer to `analyze-deck.md` 2c (the implementation ladder) and one real `cards.json` example.
About 75 lines removed. The rules reference itself (`:12-360`) looked sound where I skimmed it. Effort S.

### docs-14. `mulligan-profile.md` contradicts itself on pooling, resuming and what to commit (value: medium)
**READ.**
- `:134-137` and `:150-153` say the merge refuses sidecars from different commits; `:549-550` says "merge rejects mismatch". `:378-382` says pooling gates on the play digest, and the code agrees (`src/analyzer/ExhaustiveKeep.cpp:7528-7535`: the commit is only a fallback for old files).
- `:511-522` shows resuming with a raw `mtg-analyze ... --gen-mulligan complete`. The normal path is `mullgen.sh run`, and the default recipe is `fast` (`:311`).
- `:644` says commit the `.raw.json`; `:649` says commit the `.gz` and that the uncompressed file is ignored.
- `:178-181` builds in a worktree under `/tmp`. So does `regression-testing.md:545`. Both break the worktree rule (`CLAUDE.md:860`).

**Correction to `tooling.md` item 12:** `test/exhaustive_chunked_gen.sh` is named at `:524` only to say it was deleted. That line is right.
About 20 lines. Effort S.

### docs-15. The rule for deleting a losing flag differs between two files (value: medium)
**READ.** `CLAUDE.md:314-315`: "an agent's own dead lever gets deleted" (no question needed). `coding-conventions.md:42-45`: "delete the
losing branch (with user sign-off, per backlog D2)", and it asks every adopted change to keep an `MTG_LEGACY_*` escape hatch. The first
review counted 3,247 `MTG_*` names, so this text shapes how that number grows.
**Change:** state three cases: an agent's own rejected experiment, delete it and say so; a flag holding a USER-owned decision, ask; an escape
hatch for an adopted change, remove it after a stated period. The period is the USER's to set. About 6 lines. Effort S.

### docs-16. Smaller stale statements in CLAUDE.md (value: medium)
All READ. New here:
- `:462`: "the hourly timer is what catches the ones that slip through". The interval has been two hours since 2026-10-24.
- `:62-70`: the Codex-only paragraph on waiters. Move it to `AGENTS.md`, which already holds the Codex rules.
- `:860-863`: says `/workspaces` is the container's overlay and the repository is `/workspaces/MagicDeckTester2`. On this machine it is `/workspaces/MagicDeckTester` (a 9p mount). Both names can be right on different containers, so write "the repository root" instead.
- `:924-925`: "keep concurrent worktree builds to two", against "Run ONE big process at a time (... full-core build)" at `:90`. Say that small-lane builds are the exception.

Already reported by `tooling.md` item 12 and still present: "six-source" (`:23`, `:756`), the doubled "STILL BATCH" bullet (`:738`, `:772`), "rarely fails" (`:852`).
"six-source" also appears at `regression-testing.md:47`. Effort S.

### docs-17. References to documents that do not exist (value: low)
**Counted.** 36 missing design-document names, 13 of them cited from code, scripts or tests:
`bruna-line-critical-levers.md` (`EngineFlags.h`), `orchard-deck-slowdown-recovery.md` (`DecisionProviders.cpp`, `TurnSolver.cpp`),
`canonical-nowin-order-dependence.md`, `heuristic-adoptions.md`, `keep-model-label-noise-vs-transfer.md`, `value-model-shrink.md`, and
seven ledger names with the space dropped or the case changed (such as `analysis-KittyEquipment.md`).
In the skills: `test/TIMINGS.md` is listed as committed (`regression-testing.md:38`, `:785`) but is not in the tree, and
`logs/viewer-issues-plan.md` (`analyze-deck.md:267`) is in an ignored directory.
114 `[[name]]` links in `docs/design/` are in the style of private agent memory, which `CLAUDE.md:1016-1025` forbids for shared documents; I did not
check how many resolve. **Change:** a small checker for `CLAUDE.md` and the skills now. Leave the `src/` comments until those files are
being edited anyway, to avoid a rebuild for a comment. Effort S.

### docs-18. Ledgers have grown past being readable (value: low)
**Counted.** 85 ledgers, 11.6 MB; the largest are Eldrazi Displacer Flicker (685 KB), Maze's End (597 KB) and Shades (341 KB). At about four characters per token,
the first is some 170,000 tokens, most of an agent's working limit. `scripts/verify_deck.py:672-685` finds a ledger by exact name, so files
must stay in place.
**Change:** when a deck closes, move its session logs to `docs/archive/ledgers/<deck>.md` and leave the summary, approved deferrals, USER
decisions, open items and the generated `verify_deck` block. Ask for this as the last step of `analyze-deck` Stage 6; do not do 85 at once.
Check which headings `verify_deck.py` parses before cutting. Effort M per batch.

### docs-19. Stray files at the repository root (value: low)
READ through git; the export omits them. `params.is_aura` is empty, added 2026-09-01 with an unrelated fix. `RESUME-cyclone-int.txt` is a
one-off integration note from 2026-10-29. `Specification.txt` is the original brief: move it to `docs/`.
`.claude/settings.local.json` is tracked, though it is meant to be personal, and allows `cmake --build` and Windows paths to a `test_deck.txt`.
**Change:** delete the first two, move the third, untrack the last. Effort S.

---

## What is healthy
- The Codex arrangement: `AGENTS.md` is 57 lines, and `.agents/skills/*` are generated pointers with a `--check` mode. No copies to drift.
- Apart from the retired names used deliberately as history, every script and flag named in `CLAUDE.md` and the skills exists (scripted check).
- All 116 index links resolve.
- `deck-update-summary.md`, `coding-conventions.md` (except docs-15) and `value-leaf.md`'s main procedure read as current.

## Proposed CLAUDE.md
Pattern for every rule: the order in one or two sentences, the USER's words where they define it, the date, and a link. History moves
to `docs/rules/<topic>.md`, moved whole and not rewritten. Sizes are targets, not measurements.

| Section | Holds (existing rules by line) | Target | History goes to |
|---|---|---|---|
| 1. Purpose and map | `:5`; where rules, skills, designs and ledgers live; the skill table | 2 KB | |
| 2. Hard stops | Play server and references (`:101`, `:999`); journals (`:954`); worktrees and storage (`:860`, `:889`); who may cancel a run (`:397`); no timeouts (`:389`) | 7 KB | `rules/irreplaceable-data.md` |
| 3. Search rules | One table (docs-1), then no greedy (`:157`), no mana branching (`:180`), always do nothing (`:531`), budget (`:542`), collapse (`:492`), no unbudgeted-only (`:589`) | 7 KB | `rules/search.md` |
| 4. Whose decision | USER-owned decisions (`:286`), what is a question (`:308`), never block (`:247`), full orders (`:341`) | 5 KB | `rules/decisions.md` |
| 5. Running work | Build (`:9`), concurrency and lane (`:72`), one pooled batch (`:464`), overnight cadence (`:354`), timer and waiter (`:420`, `:50`) | 6 KB | `rules/running-work.md` |
| 6. Decks | Suite gate and the 0.65x bar in five lines (`:615`), generation order (`:689`), folders (`:985`), no candidate lists (`:934`) | 4 KB | `regression-testing.md` (cost bar) |
| 7. Landing | Rebase only (`:367`), push queue in ten lines (`:725`), CI (`:830`) | 5 KB | `rules/push-queue.md` |
| 8. Agents | Fan-out and model choice (`:189`), 250K handoff (`:218`), checkpoints and deferred work (`:1016`, `:1027`), log folders (`:926`) | 4 KB | `rules/agents.md` |

The skill table replaces lines 1036-1245 with one row per skill: name, when to read it, its Rule 0. Keep two sentences that carry a USER
decision: bottoming is always on, and the sweep's agents match the parent.

**Order of work:** docs-2 to -6, -11, -14 and -16 first (small and independent); then docs-1 with the USER; then the outline; then the archive and generated index.
The outline should wait until the branches that edit `CLAUDE.md` have landed.

## Proposed index
Sections: Start here; Dead ends (by hand); Search; Mana; Mulligan tables; Value leaf; Viewer and references; Tests, build and process; Deck ledgers; Archive.
Only live documents get a row: status, area, one line, generated from their headers.
**Start here** should hold about ten: `rollout-executor-lockstep.md`, `no-greedy-in-search-window.md`, `provider-heuristic-required.md`,
`mana-completeness-oracle.md`, `line-payer-plan-2026-12-24.md`, `exhaustive-keep-policy.md`, `keepgen-no-off-switches.md`, `learned-d0-policy.md`,
`repo-mount-failures.md`, `code-pruning-and-refactor-backlog.md`. I chose them by how often code cites them and by subject, not by reading each.

## Questions for the USER
1. Is the reading in docs-1 right: the strict completeness rule binds the engine, while providers may prune after a held-out A/B?
2. Does the USER still start each mulligan generation personally (docs-3)?
3. How long should an escape hatch for an adopted change be kept (docs-15)?

---

# Files by proposed action

Notation: `[last date mentioned, size in KB, number of other files naming it]`. Generated by name pattern and date. I read the headings of
most and the bodies of few, so each needs a one-minute look for open items before it moves.

## A. Archive now (53)
Two are here only because of their names. Read them as designs, not run records, before deciding: `handoff-then-auto-fidelity.md`, `mid-turn-rollout-resume.md`.
- `beasts-codex-handoff.md` [12-05, 15, 0]
- `boars-analysis-checkpoint.md` [11-14, 24, 1]
- `boars-codex-handoff.md` [11-15, 25, 1]
- `bruna-mullgen-secondary-handoff.md` [10-10, 5, 0]
- `clerics-analysis-checkpoint.md` [12-10, 52, 1]
- `coin-flip-codex-handoff.md` [12-11, 192, 2]
- `coin-generation-readiness-20261214-codex.md` [12-14, 2, 0]
- `coin-reference-benchmark-20261214-codex.md` [12-14, 2, 0]
- `coin-viewer-controls-codex.md` [12-14, 18, 0]
- `creature-burn-codex-handoff.md` [11-25, 35, 1]
- `cyclone-completion-checkpoint.md` [10-31, 87, 3]
- `extra-turns-leafless-adoption-2026-11-10.md` [11-10, 4, 0]
- `fallback-budget-renewal-handoff.md` [09-03, 7, 1]
- `fivecolour-speed-handoff.md` [09-03, 10, 1]
- `fungus-candb-mulligan-run-handoff.md` [10-17, 41, 0]
- `gods-merge-handoff-20261110.md` [11-10, 4, 1]
- `handoff-bloodsun-2026-11-22.md` [11-22, 17, 1]
- `handoff-bruna-mana.md` [11-04, 21, 0]
- `handoff-buyback-2026-12-12.md` [12-12, 8, 0]
- `handoff-codex-mana-2026-11-10.md` [11-10, 6, 1]
- `handoff-cwild-mana.md` [11-04, 26, 1]
- `handoff-donate-2026-12-10.md` [12-10, 12, 1]
- `handoff-fluctuator-mana.md` [11-04, 13, 0]
- `handoff-kitty-mana.md` [11-04, 6, 0]
- `handoff-lfe-mana.md` [11-04, 13, 0]
- `handoff-mana-chain-to-claude-2026-11-17.md` [12-09, 698, 2]
- `handoff-mana-chain-to-codex-2026-11-14.md` [11-17, 43, 1]
- `handoff-mana-overnight-2026-11-14.md` [11-14, 10, 4]
- `handoff-matron-combat.md` [11-04, 5, 0]
- `handoff-preventdamage-mana.md` [11-04, 13, 0]
- `handoff-snow-tierpool-2026-11-14.md` [11-14, 12, 0]
- `handoff-then-auto-fidelity.md` [10-24, 4, 0]
- `kitty-v3-mulligan-resume.md` [10-17, 15, 1]
- `leaf-metadata-handoff-20261214-codex.md` [12-14, 3, 0]
- `mana-affordability-arc-handoff.md` [09-03, 10, 3]
- `mana-clean-pass-checkpoint.md` [11-15, 188, 5]
- `melira-mulligan-handoff.md` [09-14, 13, 0]
- `mid-turn-rollout-resume.md` [07-31, 3, 0]
- `mirrorwing-valueleaf-third-machine-handoff.md` [09-03, 8, 1]
- `other-user-issues-handoff-2026-11-10.md` [11-12, 13, 0]
- `overnight-gen-2026-11-25.md` [11-26, 9, 0]
- `overnight-handoff-2026-10-06.md` [10-17, 7, 0]
- `p18-claude-handoff.md` [11-17, 23, 2]
- `plan-priced-ledger-handoff.md` [11-03, 8, 1]
- `red-elementals-analysis-checkpoint.md` [11-17, 33, 1]
- `red-elementals-value-leaf-handoff.md` [11-17, 6, 1]
- `sea-creatures-analysis-checkpoint.md` [11-18, 8, 1]
- `shadowborn-handoff-2026-11-06.md` [11-06, 5, 1]
- `storage-lands-valueleaf-handoff.md` [12-11, 28, 0]
- `stuffy-mulligan-adoption-2026-11-30.md` [11-30, 2, 0]
- `tier2-overflow-handoff.md` [11-03, 4, 0]
- `unite-split-resume.md` [08-09, 5, 0]
- `worldfire-analysis-checkpoint.md` [11-22, 28, 0]

## B. Archive when the owning work is confirmed closed (48)
- `cantrips-bolt-current-payment-review-20261222-codex.md` [12-22, 6, 3]
- `cantrips-bolt-pair-small-hand-review-20261222-codex.md` [12-22, 14, 1]
- `cantrips-bucket-review-20261222-codex.md` [12-22, 10, 2]
- `cantrips-claude-checkpoint-20261223.md` [12-25, 52, 0]
- `cantrips-heuristic-inventory-20261222-codex.md` [12-22, 35, 1]
- `cantrips-implementation-handoff-20261222.md` [12-22, 25, 2]
- `cantrips-legendary-review-20261222-codex.md` [12-22, 4, 1]
- `cantrips-lethal-response-prototype-20261222-codex.md` [12-22, 3, 0]
- `cantrips-main-phase-review-20261222-codex.md` [12-22, 17, 1]
- `cantrips-manamorphose-future-retention-20261222-codex.md` [12-22, 10, 2]
- `cantrips-narrow-bolt-response-review-20261222-codex.md` [12-22, 20, 3]
- `cantrips-next-cost-candidates-20261223-codex.md` [12-23, 9, 1]
- `cantrips-paid-ring-qualification-20261222-codex.md` [12-22, 3, 0]
- `cantrips-priority-replay-handoff-20261222.md` [12-22, 11, 2]
- `cantrips-reorder-prune-review-20261222-codex.md` [12-22, 13, 0]
- `cantrips-scry-prune-proposal-20261222-codex.md` [12-22, 18, 0]
- `cantrips-scry-prune-review-20261222-codex.md` [12-22, 16, 0]
- `cantrips-verification-plan-20261222-codex.md` [12-22, 5, 1]
- `cantrips-viewer-miss-triage-20261222-codex.md` [12-22, 26, 1]
- `cleanup-continuity-backup-handoff-20261223-codex.md` [12-23, 8, 1]
- `cmc-burn-mulligan-adoption-20261215-codex.md` [12-15, 8, 0]
- `cmc-burn-valueleaf-adoption-20261215-codex.md` [12-15, 6, 0]
- `coin-generation-readiness-20261216-codex.md` [12-16, 2, 0]
- `coin-menu-space-bound-20261215-codex.md` [12-15, 17, 0]
- `combined-reference-verdict-20261215-codex.md` [12-15, 10, 0]
- `disk-cleanup-20261222-codex.md` [12-22, 7, 1]
- `early-merge-resume-refinement.md` [?, 5, 0]
- `handoff-mana-redesign-to-claude-2026-12-23.md` [12-23, 7, 1]
- `handoff-one-applier-to-codex-2026-12-22.md` [12-22, 21, 2]
- `mana-redesign-claude-checkpoint-2026-12-23.md` [12-23, 5, 1]
- `notrade-bound-face-audit-20261222-codex.md` [12-22, 11, 2]
- `notrade-bound-handoff-20261222-claude.md` [12-23, 11, 2]
- `notrade-bound-results-20261222-codex.md` [12-22, 26, 3]
- `notrade-cantrips-codex-continuation-history-20261222.md` [12-22, 205, 1]
- `notrade-cantrips-handoff-20261223-claude.md` [12-23, 28, 2]
- `one-applier-checkpoint-2026-12-22.md` [12-22, 15, 0]
- `orchard-finish-20261216-codex.md` [12-16, 63, 1]
- `orchard-plan-mana-static-review-20261216-codex.md` [12-16, 4, 0]
- `orchard-plan-owned-continuation-20261216-codex.md` [12-16, 14, 1]
- `orchard-provider-adoption-20261216.md` [12-16, 4, 0]
- `orchard-validation-continuation-20261216-codex.md` [12-16, 20, 0]
- `triple-orchard-codex-handoff.md` [12-16, 12, 5]
- `triple-prepared-endpoint-storage-20261217-codex.md` [12-17, 22, 0]
- `triple-terminal-verifier-20261215-codex.md` [12-15, 17, 1]
- `triple-tutor-storage-20261216-codex.md` [12-16, 4, 0]
- `triple-tutor-target-fold-20261218-codex.md` [12-18, 10, 0]
- `triple-viewer-readiness-handoff-20261215-codex.md` [12-15, 10, 0]
- `triple-viewer-readiness-integration-20261215-codex.md` [12-15, 20, 1]

## C. Archive: marked superseded, historical or retired in their own header (10)
Check the header first: for some, only part of the document is superseded.
- `hinata-gate-generation.md` [09-03, 7, 1]
- `suite-entry-for-list-transitions.md` [10-17, 8, 0]
- `play-digest-and-pooling-gate.md` [10-17, 10, 2]
- `mullgen-play-settings-vs-d1b3.md` [10-17, 5, 1]
- `stack-adoption-status.md` [09-03, 3, 0]
- `shadowborn-two-lake-oracle-pin-2026-11-16.md` [11-20, 8, 2]
- `hinata-profile-generation.md` [09-03, 14, 3]
- `searched-second-main-adoptability.md` [09-03, 8, 1]
- `dragonstorm-impl-hooks.md` [09-03, 12, 0]
- `dragonstorm-mulligan-tractability.md` [09-03, 10, 2]

## D. Remove from the tree (50 loose files); no code names any of them, and git keeps the history
Look at the `.patch` files first: one holding work that is neither landed nor rejected should be noted in its ledger.
- `analysis-NivMizzetCombo.suite-rows.patch` [1 references]
- `analysis-Vampires.suite-rows.patch` [2 references]
- `cantrips-future-manamorphose-qualified-20261222.patch` [1 references]
- `cantrips-future-manamorphose-qualified-v2-20261222.patch` [0 references]
- `cantrips-lethal-response-prototype-20261222.patch` [0 references]
- `cantrips-main1-phase-prototype-20261222.patch` [1 references]
- `cantrips-next-cost-candidates-20261223-codex.json` [0 references]
- `cantrips-paid-ring-fixture-20261222.patch` [1 references]
- `cantrips-pure-prefix-prototype-20261222.json` [0 references]
- `cantrips-pure-prefix-prototype-20261222.patch` [0 references]
- `cantrips-pure-prefix-rebased-20261223.json` [0 references]
- `cantrips-pure-prefix-rebased-20261223.patch` [0 references]
- `cantrips-small-hand-qualified-20261222.patch` [1 references]
- `cantrips-spawn-mm-repair-20261222.json` [0 references]
- `cantrips-spawn-mm-repair-20261222.patch` [0 references]
- `cmc-burn-shared-parity-20261215-codex.json` [1 references]
- `cmc-burn-valueleaf-adoption-20261215-codex.json` [1 references]
- `coin-flip-blind-tavern-prune-results.json` [2 references]
- `coin-flip-blind-tavern-rootcause-results.json` [1 references]
- `coin-flip-observed-3015-proof.json` [2 references]
- `coin-generation-readiness-20261214-codex.json` [0 references]
- `coin-generation-readiness-20261216-codex.json` [0 references]
- `coin-menu-autonomous-parity-20261215-codex.py` [0 references]
- `coin-menu-bound-build-guard-20261215-codex.py` [0 references]
- `coin-menu-bound-build-r2-guard-20261215-codex.py` [0 references]
- `coin-menu-candidate-default-prefix-20261215-codex.py` [1 references]
- `coin-menu-current-source-pgo-20261215-codex.py` [1 references]
- `coin-menu-current-source-pgo-review-20261215-codex.py` [0 references]
- `coin-menu-default-eight-20261215-codex.py` [0 references]
- `coin-menu-default-eight-review-20261215-codex.py` [0 references]
- `coin-menu-default-eight-worker-20261215-codex.py` [1 references]
- `coin-menu-focused-r2-20261215-codex.py` [0 references]
- `coin-menu-focused-r3-20261215-codex.py` [1 references]
- `coin-menu-windows-r2-watch-20261215-codex.py` [0 references]
- `coin-production-recovery-20261215-codex.py` [0 references]
- `coin-production-recovery-worker-20261215-codex.py` [1 references]
- `coin-reference-benchmark-20261214-codex.json` [1 references]
- `combined-reference-checker-fixed-20261215-codex.py` [0 references]
- `combined-reference-checker-fixed-r2-20261215-codex.py` [0 references]
- `combined-reference-checker-fixed-r3-20261215-codex.py` [0 references]
- `combined-reference-focused-20261215-codex.py` [0 references]
- `combined-reference-normalcap-20261215-codex.py` [0 references]
- `notrade-bound-validation-20261222.py` [3 references]
- `notrade-other-diagnostic-20261222.patch` [2 references]
- `orchard-provider-adoption-20261216.patch` [0 references]
- `overnight-deck-runtime-2026-11-26.csv` [1 references]
- `triple-human-only-validation-20261215-codex.py` [1 references]
- `triple-viewer-native-build-20261215-codex.py` [1 references]
- `triple-viewer-release-transition-20261215-codex.py` [0 references]
- `triple-viewer-unit-validation-20261215-codex.py` [2 references]

## E. Evidence directories: keep the README where there is one, remove the rest (18)
- `cantrips-copy-native-work-review-20261223/` (4 files)
- `cantrips-current-cost-diagnostic-20261223/` (11 files)
- `cantrips-early-play-cost-20261222/` (13 files)
- `cantrips-early-play-cost-tail-20261223/` (4 files)
- `cantrips-empty-pass-copy-20261223/` (20 files)
- `cantrips-full-quality-phase-20261223/` (5 files)
- `cantrips-main-singleton-draft-20261223/` (35 files)
- `cantrips-main-singleton-runtime-20261223/` (8 files)
- `cantrips-menu-count-draft-20261223/` (6 files)
- `cantrips-native-work-replay-20261223/` (11 files)
- `cantrips-opt-response-viability-20261223/` (4 files)
- `cantrips-pure-minimal-integration-20261223/` (6 files)
- `cantrips-selected-quality-stage-20261223/` (6 files)
- `cantrips-selected-source-pgo-20261223/` (10 files)
- `cantrips-singleton-upkeep-draft-20261223/` (9 files)
- `notrade-guarded-adoption-20261223/` (19 files)
- `notrade-original-fixture-probe-20261223/` (6 files)
- `notrade-primary-functional-20261223/` (3 files)

Leave in place: `bp-open-data/`, `shrines/`, `vampires/` (named by code or scripts), `cast-order-drafts-2026-10-14/` and `cast-order-drafts-2026-11-09/` (USER orders).

## F. No other file names these (144): link from the index, or archive
These are mostly topic documents, several of them live deferrals, so do not archive them in bulk.
- `adaptive-subhand-batch-sweep-2026-12-01.md`
- `ancient-tomb-pain-ordering-2026-12-25.md`
- `antilife-fetch-heuristic-overprune.md`
- `attack-aware-payment-1v1-2026-12-25.md`
- `auto-resolved-target-picks.md`
- `batch-arm-order-cpu-bias.md`
- `beasts-keepgen-cpu-cuts-2026-12-02.md`
- `blood-sun-admission-2026-11-29.md`
- `blood-sun-conditional-bucket-bias-2026-12-01.md`
- `bucket-representative-selection.md`
- `burn-target-default-phase2.md`
- `burn-vs-slivers-gen-perf.md`
- `cantrips-performance-investigation-20261222.md`
- `cantrips-pure-prefix-independent-review-20261223.md`
- `cantrips-pure-prefix-prototype-20261222.md`
- `card-numbering-affects-play.md`
- `card-numbering-shuffle-consistency.md`
- `cast-order-draft-NivMizzetCombo-2026-10-31.md`
- `cg-doth-upkeep-orchard-response.md`
- `checkline-medallion-declared-order.md`
- `coin-final-default-adoption.md`
- `coin-flip-blind-tavern-rootcause.md`
- `coin-flip-fallback-certificate-recovery.md`
- `commit-the-line-replay-fidelity-tail.md`
- `conditional-reads-need-a-shuffle-property-tag.md`
- `confound-gate-leak-followups.md`
- `cont-unseen-pending-2026-11-17.md`
- `control-scoring-mode.md`
- `creature-giving-sacrifice-heuristic.md`
- `cyclone-branches-and-next-steps.md`
- `depletion-hold.md`
- `dig-chain-verbs.md`
- `distorting-wake-proper-model.md`
- `divergence-analysis-step.md`
- `doth-beginning-upkeep-correction.md`
- `dragonstorm-dragon-picker.md`
- `dragonstorm-mulligan-reference-gap.md`
- `dragonstorm-rollout-hold-gi31-20261110.md`
- `duel-held-mana-interface-2026-12-22.md`
- `edf-visible-colorless-generic-2026-11-16.md`
- `edge-table-pairwise-mutual-completion.md`
- `engine-wide-skipped-land-drop.md`
- `equip-route-heavy-tail-2026-10-05.md`
- `equip-route-the-budget-was-starving-the-detector.md`
- `etb-destroy-own-target-searched.md`
- `exhaustive-keep-progress-reporting.md`
- `extra-turns-ladder-cost-diagnosis-2026-11-10.md`
- `failed-cast-atomic-rollback.md`
- `fetchland-colours-from-library.md`
- `figure-of-destiny-bounce-reset.md`
- `fivecolour-fetch-ranking.md`
- `fivecolour-value-leaf-result.md`
- `fungus-generation-win-candidates.md`
- `fungus-h2h-ship-vs-candb-2026-10-13.md`
- `hinata-all-second-main.md`
- `hinata-condemnation-ledger.md`
- `hinata-d4-vs-d5-2026-11-21.md`
- `hinata-early-orchard-main2.md`
- `hinata-gate-sweep-audit.md`
- `hinata-main-setup-feasibility.md`
- `hinata-next-week-2026-11.md`
- `hinata-soulfire-without-hinata-proposal.md`
- `hinata2-artifact-refresh-attribution-2026-11-13.md`
- `in-game-progress-reporting.md`
- `incremental-breakpoint-key.md`
- `introduced-card-activity-probe.md`
- `irencrag-max-casts-execution-enforcement.md`
- `journal-r-guard-discards-valid-floor-work.md`
- `jumbo-cactuar-haste-mana-2026-11-10.md`
- `jumbo-mana-clean-order-2026-11-10.md`
- `karoo-float-line-colour-2026-11-17.md`
- `karoo-float-painland-2026-11-17.md`
- `keep-buckets-for-close-mulligan-decisions.md`
- `keep-gate-floor-test.md`
- `keepmana-search-cost.md`
- `kithkin-mana-identity-2026-11-10.md`
- `kitty-aid-mantle-screen-2026-10-28.md`
- `kitty-v2-reference-replay-tail.md`
- `kittyv2-win-turn-repair-2026-10-03.md`
- `ladder-window-edge-followups.md`
- `landfall-late-myriad-greedy-2026-11-10.md`
- `lfe-narrowing-rules.md`
- `lfe-valueleaf-costs-more.md`
- `mana-clean-angels.md`
- `mana-oracle-breakpoint-backstop-2026-11-15.md`
- `matrix-interrupt-resilience.md`
- `mazes-end-closeout-deferred.md`
- `merfolk-gate-2026-11-20.md`
- `merfolk-mixed-prepay-2026-11-10.md`
- `merfolk-seas-payment-2026-11-10.md`
- `midrange-burn-integration-review.md`
- `midrange-burn-permanents-research.md`
- `mimic-type-choice-is-unsearched.md`
- `mirrorwing-trick-suite-usage-findings.md`
- `mirrorwing-viewer-issues-2026-08-12.md`
- `mullgen-settings-fill-in.md`
- `mulligan-checker-followups.md`
- `nc-search-intractable-decks-2026-12-27.md`
- `ondemand-visible-contrib-2026-11-17.md`
- `one-depth-and-knob-reduction.md`
- `oracle-dedup-deferred.md`
- `overnight-rebaseline-2026-11-26.md`
- `overnight-regression-2026-11-10.md`
- `per-deck-bottom-eval-policy.md`
- `plan-cache-global-pool.md`
- `plan-signature-buyback-verifier-repair.md`
- `prevent-damage-continuation-sweep-oracle-2026-11-17.md`
- `prevent-damage-later-red-hold-codex-2026-11-15.md`
- `profile-counters-unavailable-in-batch-mode.md`
- `pump-enemy-swords-line.md`
- `regression-audit-deck-scope.md`
- `regression-suite-cost-2026-10.md`
- `reveal-visibility.md`
- `ritual-guard-fixed-colour-sac.md`
- `scaled-mana-land-rank.md`
- `shadowborn-integration-2026-11-10.md`
- `shadowborn-lake-oracle-victim-2026-11-15.md`
- `shadowborn-line-surplus-payment-2026-11-15.md`
- `shadowborn-lotus-before-lake-trial-2026-11-15.md`
- `shadowborn-main-phase-and-cast-order-draft.md`
- `shadowborn-mana-clean-lake-2026-11-10.md`
- `shadowborn-order-victim-policy-2026-11-15.md`
- `shadowborn-overnight-items-2026-11-13.md`
- `shared-apparatus-cost-mitigations.md`
- `spirits-oracle-line-context-2026-11-16.md`
- `storage-lands-budget-misses.md`
- `stuffy-doll-deferred-2026-11-20.md`
- `sunday-artifact-queue-2026-11-29.md`
- `treasure-hunt-mana-order-open.md`
- `treasure-hunt-oracle-residuals-2026-11-27.md`
- `triple-tail-cost-20261220-claude.md`
- `unified-mana-payment-solver.md`
- `value-leaf-budget-constrained-fallback.md`
- `vial-charge-as-search-node.md`
- `viewer-bounce-land-xspell-ordering.md`
- `viewer-cycling-plans-and-unpayable-lines.md`
- `viewer-mana-batch-2026-10-05.md`
- `viewer-options-menu-toggles.md`
- `viewer-scepter-ascension-2026-12-13.md`
- `wave-slot-waste-and-the-stale-wave0-mark.md`
- `width-knob-review-queue.md`
- `worldfire-mulligan-performance.md`
- `worldfire-stage6-report.md`
- `x-variant-invisible-to-plan-ordering.md`

## G. Fix in place
- `docs/design/README.md` (docs-7), `journal-r-guard-discards-valid-floor-work.md` (docs-2), `deck-onboarding-hardening.md` (docs-3)
- Skills: `analyze-deck.md` (3, 4, 11), `regression-testing.md` (5, 14, 16, 17), `heuristic-optimization.md` (5, 6), `mulligan-profile.md` (2, 14), `value-leaf.md` (5), `claude-play.md` (11), `mtg-ai.md` (12), `mtg-rules.md` (13), `coding-conventions.md` (15)

# Coverage
- **Read closely:** `CLAUDE.md` in full; `coding-conventions.md` in full; `docs/design/README.md` in part (to the start of its mulligan section, long rows truncated); about half of `mulligan-profile.md`, `regression-testing.md`, `value-leaf.md`, `heuristic-optimization.md`, `mtg-ai.md`; about a quarter of `analyze-deck.md`.
- **Skimmed (headings, greps, single sections):** `claude-play.md`, `mtg-rules.md`, `deck-screening.md`, `deck-update-summary.md`; the opening lines of about 200 design documents; headings of the seven largest.
- **Scripted over everything:** index coverage, who names whom, missing targets, sizes, dates.
- **Not reached:** the bodies of nearly all design documents and ledgers, so further contradictions among them are likely; `docs/INSTALL.md`; `docs/deck-update-summaries/`; whether each rejected experiment in the documents still has code (the flag reviewers' area).
- **Limits:** "named by no file" is matched on file name, so a document cited by title or partial name would be miscounted. Lists A to C come from names and dates, not from checking that the work is finished.
