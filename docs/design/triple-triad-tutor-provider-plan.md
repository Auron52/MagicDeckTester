## Finishing-package clarification — 2026-12-12 (verbatim)

> And, to be clear here, what is in the middle doesn't really matter that much. It could even be another Emrakul if there is one available. Either way, you win the game, even in 2HG.

> So we don't need to search it at all in that situation.

In the established Emrakul finishing condition, the provider should emit one legal Emrakul–middle–Emrakul package with deterministic legal middle selection, including a third Emrakul when available. Do not search middle alternatives in that condition. Early useful-curve packages remain a separate state-aware decision; verify convergence in solo and2HG. This records explicit user authorization, not an implemented or measured prune.

## User priorities — 2026-12-12 (verbatim)

> When we get to that point we should plan to prune the tutors and the Utopia Sprawl colour choice for Triple Triad. It is a little tricky, but Enlightened Tutor is best getting Triple Triad if we don't have it or perhaps One with the Multiverse if we already have Triple Triad out, particularly if we have a threat like Emrakul in hand. Platinum Emperion is best only when we are lacking threats and have gate out already. Congregation at Dawn should not be cast early unless it provides a useful curve such that we can cheat in something like Emrakul at the end. Usually it is kept for the killing blow of Emrakul something Emrakul when gate or One with the Multiverse is already out. Worldly Tutor is sometimes worth casting early for an Arbor Elf, but better later for Emrakul that gets cheated into play. Fetchland and utopia sprawl it is a little trickier, but usually you aim for Triple Triad mana including untaps first, but try to get 1 white for the tutors as needed. Preferably you also have 2 forests so you can cast from one to another. This is usually pretty easy as a lot of the lands are forests. Triomes should be fetched only when you can afford to have them untapped.

Treat these as desired state-aware provider candidates, verified against unpruned play after casting closure. The deck has no card named Gate; retain the user's wording and interpret gate as the established Triad enabler unless corrected. Root interprets the last sentence as permitting a triome only when its entry delay is affordable. No policy implementation or measurement is claimed here.

# Initial TripleTriadProvider tutor policy — proposed experiment, not adopted

Read-only design against `00f1a2e06` and `analysis-Triple Triad.md`. No source edits, heuristic application, builds, or simulations. Read `.claude/skills/heuristic-optimization.md`: provider-owned choices are the sanctioned narrowing surface; no engine top-N/beam/group cap. Root integrates and measures.

## Recommendation

Derive `TripleTriadProvider` DIRECTLY from `DeckProvider`; give it its own Certificate and route through unique Triad/Multiverse signatures before Stompy/AntiLifegain. Inherit no Stompy tutor/Hoof/Call rules. Keep generic legality and the complete menu as the engine default.

Proposed first operational experiment: **ORDER on; Congregation RESTRICT to one state-derived canonical package when its consumer context is known; ordinary TutorCandidates restriction OFF.** This is a provider heuristic candidate, not a correctness claim or an adopted default. Full Human and `DecisionUnpruned(Tutor)` menus remain mandatory. With unknown consumer context, keep the full package set. Measure this candidate against ORDER-only before adoption; use independent seed/decoupled shuffle exposure, not coupled averages alone.

A one-package Congregation recommendation is a semantic choice, not “keep the highest N.” The provider chooses its complete top-first sequence using the rules below, with actual library multiplicities; it does not sort 400 packages then slice a width. The default one-option convention follows the repository's heuristic skill. Widen only for an explicitly identified state ambiguity (e.g. different live untapper colors), not a constant width.

Four Congregation copies still each retain cast vs no-cast. A package restriction reduces `(1 + ~400)^4` choices to the cast/no-cast product plus genuine conditional ambiguities. The existing priority hook alone cannot do this: it appends all remaining legal packages.

## Separate ORDER and optional RESTRICT contracts

Keep `OrderedTutorTopPriorityPackages` exactly order-only. Root's current helper validates priority packages against the complete legal menu, ignores invalid/duplicate preferences and appends the remainder. Never reinterpret “one preferred package” as a restriction.

Add a distinct optional provider hook, called once per legal menu:

```cpp
virtual std::optional<std::vector<std::vector<std::string>>>
OrderedTutorTopRestrictedPackages(const GameState&, int, const CardParams&,
                                  const TopTutorConsumerContext&) const
{ return std::nullopt; } // no restriction
```

- `nullopt`: keep all legal packages.
- An explicit vector: keep exactly its legal packages (validate names/counts/copy multiplicity with the generic legal menu).
- `{{}}`: the legal zero-card search. This is different from an empty admitted menu.
- Invalid proposals must not manufacture actions or quietly substitute the provider's second choice; report/assert in validation and fall back to the full legal menu so the provider cannot accidentally remove the whole card.
- Apply RESTRICT only when `!HumanPlayActive() && !DecisionUnpruned(UnprunedGate::Tutor)`. Apply ORDER afterward. Every legal package remains once in the bypass menus, including zero and duplicate-name multiplicities.

Wire the SAME restricted/ranked helper into hand, upkeep, top/exile/free cast menus and nested resolution choice. Current consumers: `TurnSolver.cpp:49270`, `GameEngine.cpp:714`; free/nested consumers remain an open integration item in the ledger. Do not let autonomous unpinned resolution silently take a different policy from the searched cast's pinned package. Physical-copy/order signatures introduced by 00f1a2e06 remain essential.

For normal tutors, implement two private provider helpers: `OrderTripleTutorNames(all, context)` and `RestrictTripleTutorNames(ordered, context)`. The public `TutorCandidates` starts from `DeckProvider::TutorCandidates`, keeps only already-legal names, orders them, and restricts only under its separate experiment arm and nonhuman/nonunpruned guard. Initial normal-tutor restriction is OFF: seven creature names and the small Enlightened set are not the source of the 400-package product. No inherited singleton Stompy choice.

## Required observed context

The new package hook cannot safely infer all of this from phase alone:

- next top consumers in actual order: still-pending own Triad exiles, draw-step consumption, main-phase Multiverse top access;
- whether this cast is before Triad resolution, after triggers/before draw, or in main;
- live Multiverse objects and unused free permissions AFTER this tutor's paid/free cast; free Congregation may spend the last permission;
- available named creatures/copy counts, already held/staged payloads and own engines in hand/on board;
- known locked top positions (`Library::KnownAt`, `KnownTopRun`) and surviving deliberate physical top id; do not rely on `top_stacked_turn` alone;
- useful land profile output/untappers and actual color access, including RRR for Triad and UU for Multiverse.

Pass a small explicit `TopTutorConsumerContext` from the shared cast/upkeep integration. Before that is available, use the current hook for ORDER only and disable consumer-sensitive RESTRICT. Neither ordering nor restriction may inspect unknown library order, opponent top cards or post-shuffle draws. Library name/count composition is legitimate tutor/deck knowledge; seeded order is not.

Multiple Triads are real extra free-card permissions, not redundant enchantments. Multiple Multiverses each supply another free cast. An Emrakul already in hand/on board does not make another copy dead: CASTING it grants another turn even if the legend rule keeps one. Do not apply “already held => exclude” generically.

## State-derived role priorities

Use a shared provider census, not a weighted simulation/search inside the provider. All score ties end with a stable card-name tie-break, independent of library shuffle order. The policy is a blind hypothesis; search evaluates the emitted legal line.

**Free-cast payload role:** Emrakul first (15 MV maximizes Triad's strict lower-MV opposing permission; its cast grants a turn), then Kozilek (four cast-trigger draws), then Ulamog (exile/attack mill), with Terastodon and Emperion as distinct utility/clock alternatives. Reorder these only from observable needs/availability; do not compare against a hidden opponent top. Emperion is not automatically “protection” value in this goldfish: it can disable needed fetch/shock life payments. Terastodon's self-land conversion is not automatically good when it destroys ramp/engines; its victim search remains required.

**Paid draw/next-main role:** prefer a card that advances a reachable engine/clock. If ramp is needed, compare Arbor and Satyr by the shared legal host profiles, cost and useful incremental colors: Arbor is cheaper when a Forest supports the desired output; Satyr is uniquely useful with only Sacred Foundry. Several untappers can use the same land, so duplicate ramp creatures are not categorically redundant. If a hard-cast payoff is reachable sooner than another ramp step, rank that payoff ahead; do not always draw a 15-drop with no free outlet.

**Enlightened engine role:**
- When Multiverse can be deployed through observed mana/color access, it is the first engine candidate to test: it may produce a free cast in that main phase. Triad normally waits for another upkeep.
- When Triad is deployable materially earlier (RRR vs UU matters), rank Triad first instead.
- If neither engine is near deployment, rank useful ramp/fixing (Sprawl, Growth, Overgrowth) ahead; Overgrowth's larger gain scales with untappers, while Growth/Sprawl are cheaper. Missing red/blue pips can outweigh raw total mana.
- A live engine does not exclude another copy. Keep all normal-tutor names in the initial candidate.
- Enlightened also finds Platinum Emperion because it is an artifact creature. Preserve that legal name.

Normal Worldly Tutor uses the next consumer's role: payload before pending Triad/free Multiverse access; reachable ramp/paid threat before an ordinary draw without a free outlet. The same card can move tiers as live mana/engine state changes.

## Cardinality and order: concrete Congregation policies

All below are top-first. Validate each proposed sequence against library copies; if a requested name is exhausted, use the next name for that ROLE, not a hard-coded nonexistent package. A shorter package is preferable to padding with an irrelevant creature.

| Context | ORDER fronts / canonical restriction hypothesis | Why |
|---|---|---|
| No live/held engine and no reachable hard-cast payoff | `[useful ramp]`; then `[ramp, ramp]` / other singletons in ORDER | One useful draw leaves later random draws free to find an enchantment engine that Congregation cannot select. Three forced creatures can delay that engine. |
| Engine held, needs one ramp draw before deployment | `[ramp, payload]`, `[ramp, payload, follow-up]`, plus `[ramp]` in ORDER | Ramp first can enable the engine; later creature slots should match the first actual engine consumption, not an assumed fixed three-card bundle. RESTRICT only if this schedule is known; otherwise admit the ambiguous short/long schedules. |
| One pending Triad, then this turn's draw | `[Emrakul, useful draw, next-upkeep payload]` | Slot 1 is exiled/free, slot 2 is drawn, slot 3 can be exiled on the Emrakul extra turn. `[E, Arbor, E]` is a concrete legal front if two E copies remain; otherwise a role-appropriate fallback such as Kozilek. |
| Two pending Triads, then draw | `[Emrakul, Kozilek, useful draw]` and `[Kozilek, Emrakul, useful draw]` in ORDER | First two slots are free exiles, third is the draw. Their order is still meaningful: each Triad compares with a DIFFERENT opposing card. Do not fold the permutations as equivalent. |
| At least three pending Triads | payloads in all three slots, e.g. `[E, K, U]` | All three selected cards can be consumed before the draw; repeat E only when copies exist and extra-turn value wins the chosen variant. |
| Main-phase Multiverse with free permission remaining AFTER Congregation | `[E]`, `[E, cheap useful top cast]`, `[E, K, follow-up]` in ORDER | A free cast is available now, but subsequent paid top casts and Kozilek draw-four change which later slot is consumed next. Use the explicit context; do not import the upkeep slot schedule blindly. |
| Good known top already staged | keep pass/no-cast competitive; rank replacement packages later | Every Congregation search shuffles, including selecting zero. `[]` does not preserve a locked Enlightened engine. A package-only hook cannot implement the no-cast decision. |

**Zero** is a real shuffle/decline line and can remove a known bad lock or avoid forcing another creature draw. It is never “preserve current top.” Keep it in the ORDER/full menu and test it as a provider candidate when the known top is unwanted; a normal pass costs no mana and preserves the top.

**One** matters before an engine is found and when later forced creature draws are undesirable. **Two** matters when two consumers are known or a useful first draw should be followed by one payload. **Three** matters for multiple Triad triggers, the exile/draw/extra-turn schedule, and Multiverse/Kozilek follow-ups. No rule “always get three” or “always order by descending MV” is justified.

Kozilek is a particularly important ordering counterexample: its cast trigger draws FOUR before the creature resolves. `[K,E,...]` and `[E,K,...]` change whether E is drawn into hand, remains a future top cast, or gets consumed by a later Triad. These sequences must remain distinct even when they name the same multiset.

## Optional second restriction: multiple Congregations in one plan

Do not silently add a generic “one Congregation per turn” cap. A provider may offer a separate semantic rule: **exclude a second top-replacement tutor when no selected, correctly ordered consumer can use the earlier stack before the second shuffle.** This is a heuristic restriction of repeated shuffle fishing, not a rules proof (per-seed shuffle results and intervening draws differ).

It must keep multi-tutor lines with Multiverse top access, Kozilek cast draws, pending upkeep trigger windows or any other selected consumer between them; compare the REAL cast/activation sequence, not an unordered subset. Enforce early in the provider-aware partial walk only if it can prove no continuation can add such a consumer; a final-plan check alone does not prevent the expensive product. Unknown continuation => keep. This requires additional walker/provider plumbing and should be a separate R2 experiment, not folded into the package policy.

## Measurable alternatives

- **A0:** dedicated provider, full generic package/name menus and no priority preferences. Cost reference; do not launch an unbounded four-Congregation product blindly.
- **A1:** ORDER only using the role/context fronts above; every package remains. Measures ordering/default quality independently of narrowing. It cannot by itself fix eager menu-product construction.
- **R1:** A1 plus one canonical Congregation package in known contexts; all normal tutor names remain. First operational cost candidate. Unknown contexts/identified role ambiguity keep the relevant complete alternatives.
- **R1-long:** same as R1, but fill all three useful roles whenever library copies exist. Tests whether extra forced draws are useful or merely delay finding engines.
- **R1-draw:** same as R1, but Kozilek precedes Emrakul when a draw chain can expose additional castable hand/top cards. Tests cast-draw sequencing versus immediate extra-turn value.
- **R2:** R1 plus the separately measured repeated-replacement rule above.

Before large games, root should compare legal menu sets and work on exact observed shapes: 1–4 Congregations in hand; no engine; one/two/three pending Triads; Multiverse with zero/one/two post-tutor permissions; Kozilek between tutors; known top engine; depleted duplicate copies. Record package counts, joint-plan visits, derivation units/priced work and wall/RSS. A1 must have exactly A0's legal set. Human/Unpruned must always equal the complete legal set under every R arm.

Then paired d0, d3/mulligan and intended play-depth train/held-out checks: loss-penalized win turns, EVERY slower searched game, cost, and flip/draw-blind or shuffle-salt decoupling for tutor effects. A coupled win from selecting a better seeded shuffle is not evidence for the policy. Root handles these runs; no simulations were performed for this draft.
