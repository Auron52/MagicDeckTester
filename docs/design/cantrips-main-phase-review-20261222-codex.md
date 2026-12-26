# Execution update, 2026-12-22 21:52 UTC

The first-main prototype is implemented in an isolated clone and remains default
OFF. Fresh official fullcore build and focused qualification passed: 90 cases
with all existing prunes off, defaults, and all six experimental flags on.
The four new host cases pass 1,157 assertions and cover native execution,
observed rollouts, full-search lines, and ordinary second-main Ring loot.
Human/unpruned runs certify policy restoration only, not an external-play sweep.

An actual alternating OFF/ON/OFF/ON development replay of seed7006/gi5/d5b20
reproduces both controls exactly: turn5, digest9fcae128b500cfb5,324,355 units.
Both ON repetitions use348,375 units: **7.405% more work**, with identical
turn/action traces. There is no measured work saving on this game. Main2 census
work stays196 per arm; dead-cross work rises252,517 to270,421. No attribution,
aggregate quality, timing benefit or adoption is claimed. The user's permission
to choose either main does not itself establish a faster implementation.

Qualified source0d6cb03319bf59b61605ffb188a02c4dff69fb8c,
testcb98d633e2bed1ef48b3ae7f353aab123c46a110;
OUTR/verification-main1-phase-v2.json and
build/runs/cantrips-main1-dev-20261222-codex/comparison.json preserve evidence.
The portable tracked patch is cantrips-main1-phase-prototype-20261222.patch;
its base43a1b4472 already contains the separate default-OFF lethal prototype
and qualified paid Ring fixture. Do not copy the clone's experimental CMake.
The earlier STAGED/UNEXECUTED statements below are historical review notes.

---

# Cantrips phase pruning: candidate review and safeguards

ROOT addendum, 2026-12-22. This remains STAGED / UNEXECUTED, with no savings or
adoption claim. USER permits choosing either main; ROOT chooses first main for
equivalent native lines. Existing running builds and PGO inputs are unchanged.

The static review below is useful but its proposed initial guard is incomplete:
even Ring0 with no held FI has a constructed low-library timing hazard. A ready
Guttersnipe, opponent4, held Opt, an empty library and usable blue mana can attack
for2 then cast Opt; its captured trigger wins before the draw. Casting Opt before
combat deals only2 then loses on the empty-library draw. This has not been run
and is outside the current reachable eight-turn corpus; preserve it as a test,
not an observed production quality loss.

The prototype must retain second main for low public library counts as well as
Ring2, held Fiery Inscription, new combat resources, usable land drops and pending
obligations. A deliberately conservative candidate is to reopen at32 or fewer
cards, scoping the runner exception to the exact current60-card pool. There are
29 native cantrips; their net library consumption is at most1 each, Brainstorm
has a temporary extra2-card draw burst, and newly enabled Ring loot adds1. This
motivates the generous fallback; it is not a substitute for execution/replay and
large quality validation. Do not silently apply a fixed-count bound to another
Cantrips list with different counts. Do not inspect hidden library identities.

The proposed state-aware productivity overload is rejected for this prototype
because it leaves expensive horizon-edge work intact. Prefer the existing
restricted-main route, with the original full phase restored for human and
unpruned runs at trait construction. Keep all first-main options and full menus
when second main opens. No phase flag or runtime implementation exists yet.

The Ring regression fixture will use a fully paid prefix, rather than the
review's staged current-drop assumption: opening seven and all53 library cards
match the native60; T1 Steam enters tapped, T2 Island, T3 Sulfur+FI, T4 Bolt,
T5 Gutter, T6 secondFI, T7 draw+play fourth land. The earlier attacks are declined.
Both Ring temptations and opponent15 then arise from actual transitions. This
body is authored outside frozen trees and remains UNBUILT. Preserve all original
four-failure logs and requalify rather than relabeling those failed binaries.

---

# Cantrips main-phase policy review — 2026-12-22 Codex

Bounded Stage 5e static review. No source edits, builds, simulations, or performance measurements were performed. ROOT owns all source and runs. Reviewed primary phase machinery, a162 Cantrips provider/test source, and all 17 native card definitions in cards.json.

USER: “For first vs second main we can just choose either. I don't think it matters which.”

## Recommendation

Prefer the EXISTING restricted-second-main route for a first-main prototype, rather than adding the state-aware `SkipsUnproductiveSecondMain` overload. Keep it default OFF with a per-job heurarm slot and one shared flag reader. Scope the runner exception to the Cantrips provider AND the verified native 17-name pool, so another Ring deck or a mixed deck detected by Guttersnipe retains its full phase. Other `DeckUsesSecondMain` triggers must continue to win; do not early-return false for this provider.

When the experiment is effective, the runner may ignore this native deck’s `etb_ring_tempts` trigger for an EVERY-turn full main 2. The provider’s `RestrictedSecondMainLive(state)` then opens a FULL-menu main 2 conservatively. Leave `RestrictedSecondMainAdmits` at its default true. Set `MayOpenRestrictedSecondMain()` conservatively true when the policy can apply, avoiding kill-only no-main2 proofs that would otherwise delete live Ring continuations.

For an initial proof-oriented prototype, open main 2 whenever ANY of these holds:

- Own Ring level >=2, without trying to prove an attacker/bearer survived or actually looted.
- A Fiery Inscription is held. This preserves a native timing hazard described below; do not require current Ring>=2 alone if claiming all native states.
- A usable main-2 land drop remains, combat markers are absent, or hand/battlefield grew. Preserve the existing land identity/held-since-main1 rules rather than inventing a different land menu.
- An owned stack/mandatory priority receipt is pending, combat/tail continuation is unfinished, or the state is outside the demonstrated passive native context. A cheap false-positive opening is safer than bypassing a mandatory event.

Human play and `DecisionUnpruned(MainPhase)` restore the ORIGINAL full-main policy at the runner/shared reader, before per-game traits are computed. A provider-only bypass is insufficient after the runner has already set `uses_second_main=false`. Do not mix `ClassifiesMainPhases`, condemnation, or main1-only action filtering into this first experiment: main 1 should retain its current complete menu.

This is a candidate, not an adoption recommendation. It changes rollout/d0 policy as well as searched enumeration and therefore needs the full per-game quality A/B.

## Why the state-aware overload is narrower in effect

`SecondMainUnproductive` at TurnSolver.cpp:8548 checks obligations/land drops first and finally consults `SkipsUnproductiveSecondMain()` at :8693. It then tests only NET hand/battlefield size growth, not card identity or new usability. Ring loot draws one and discards one, so the hand can change completely without growing. A naked Cantrips opt-in would prune the reason this deck has a second main.

An overload `virtual bool SkipsUnproductiveSecondMain(const GameState& s) const { return SkipsUnproductiveSecondMain(); }` preserves old subclass dispatch, and a Cantrips Ring guard there is easy to review. However it only suppresses `SolveSecondMainInSearch` interior/rollout solves (:9317). The horizon-edge enumeration in FSLineTail (:141678) and its empty fast path (:141602) are EXPLICITLY limited to `SecondMainNeedsDeferredCast`, not this hook. The real executor’s phase availability also does not call this productivity predicate directly. Thus this API extension does not establish a uniform first-main policy or remove all phase costs.

No current source provider overrides the no-argument productivity hook; the Kitty comments describe historical behavior, not a present override. Also `MTG_M2_PRODUCTIVE=1` forces the generic gate even when a provider says false, so a Ring veto inside a provider is not protection under that diagnostic force flag.

The existing restricted-main mechanism is already read across executor, rollout, search branch, horizon edge, and tail sites. `ProviderSecondMainLive` explicitly declines when a full second main is already active, so the OFF arm retains the old behavior. Creature Burn provides the runner/shared-reader precedent, but its own comment records measured quality losses: reuse the mechanism, not its unproven equivalence argument.

## Native timing analysis

The native pool is Brainstorm, Gitaxian Probe, Portent, Ponder, Opt, Manamorphose, Sleight of Hand, Preordain, Lightning Bolt, Fiery Inscription, Talrand, Guttersnipe, Cascade Bluffs, Island, Izzet Boilerworks, Steam Vents, Sulfur Falls.

Outside Ring effects, this pool has no combat-generated mana/cards/bodies, sacrifice-for-value engine, post-damage spell restriction, combat pump, or haste source. Ordinary face burn and cast payoffs can be spent before combat. New Talrand Drakes cannot attack immediately; main1 production does not forfeit an attack. Mana floats do clear at phase boundaries, but a main1 chain can spend its own ritual float inside that phase. Portent’s future upkeep draw does not itself create a main2-only line. This supports measuring a first-main fold on the closed states; it is not an executed proof of every native line.

Ring is the real exception. Level2 draws/discards on ATTACK declaration, before combat damage; level4 also changes damage. Guarding on Ring>=2 without scanning bearer legality is deliberately conservative and covers fresh-card replanning even at unchanged hand size. It also avoids attempting to infer Ring productivity from final battlefield size after removal/legend transitions.

A less obvious timing hazard exists BEFORE the level2 threshold: a Fiery Inscription cast before combat can CREATE mandatory loot, while casting it after combat avoids that loot. The following constructed state uses only native cards and enough mana; it is not an executed or current max-turn8 witness:

- Ring1; battlefield ready Guttersnipe (only creature), one Fiery Inscription, four usable native lands.
- Hand second Fiery Inscription + Opt; library exactly one Island; opponent at8.
- Attack first: Ring1 has no loot, Guttersnipe deals2 -> opponent6. Main2 FI costs3 and makes Ring2; Opt costs1, the three native cast-payoff sources deal6 and win before its draw.
- Both cards main1: Opt’s payoffs deal6 -> opponent2 and consume the last library card. Ring2 attack then mandates a draw from the empty library before Guttersnipe can deal combat damage. Opt before FI deals only4, then FI similarly enables fatal attack loot. Omitting FI cannot deal the required8 this turn.

A Ring0 variant needs ready Guttersnipe, TWO held FIs + Opt, seven native mana, one Island in library, opponent8. Attack2 then both FIs+Opt gives the six remaining damage; putting both FIs precombat again forces lethal empty-library loot. Therefore “Ring>=1 always opens” alone also fails as a general native-state claim. “Ring>=2 OR any held FI” conservatively keeps both examples. A counterexample candidate still requires paid execution/replay before recording it as an observed loss.

IMPORTANT bounded-domain caveat: these near-empty-library examples cannot arise in the current native max-turn8 corpus. The list has29 cantrips, each net removing at most one own-library card (Brainstorm returns two). Opening7 + at most7 natural draws + even a loose upper bound of8 Ring loots +29 cantrips removes at most51, leaving at least9. Thus the examples demonstrate a general timing caveat, not a demonstrated drawback of the intended <=8 goldfish experiment. Any narrower rule relying on the horizon must say so explicitly and remain safe when longer horizons or constructed tests are used.

No other native <=8 first-main timing counterexample was found in this static review. No 1v1/control-mode claims are made.

## Required meaningful tests

1. **Real phase reduction:** native no-Ring or Ring1/no-held-FI state, spent drop and no pending priority: ON removes an actual interior AND horizon-edge second-main search, OFF retains it. Both hosts choose/execute the same first-main win line. Exercise d0 and a searched depth separately; do not infer executor behavior from provider return values.
2. **Ring hand replacement:** actual Ring2 attack loot draws a new actionable card and discards one, keeping hand size unchanged and battlefield size unchanged. ON must still admit main2, replan from the fresh hand, and produce the same paid kill and exact replay as OFF, in native and rollout hosts.
3. **Reachable Ring regression fixture:** repair the original two-mana staged fixture without relaxing the mana bucket. A useful native state has two FIs + ready Gutter, three native lands, Ring2/drop spent, held land, library Sleight/Bolt/Islands, opponent15. Attack2 ->13, Sleight triggers6 ->7, Bolt triggers6+3 ->lethal. A legal partial history can pay FI atT3, Bolt atT4 (onlyFI payoff: five damage ->15), Gutter atT5, secondFI atT6, decline earlier attacks, then testT7. This is a proposed fixture/history, not verified execution. Preserve the old fixture’s specific stale-tail/replan purpose and historical failing receipts.
4. **Newly enabled loot guard:** the Ring1 and Ring0 held-FI cases above, paid in both hosts with actual empty-library loss/terminal-before-draw semantics and exact replay. These test the conservative guard’s reason even though they are outside the present <=8 corpus.
5. **Land and obligations:** unused legal land drop; land arriving via Ring loot at fixed hand size; unstamped combat; pending owned spell/trigger/temptation; pending tail. Each keeps its original legal phase/action. Token bearers must work despite absent DB definitions.
6. **Scope and bypasses:** generic provider/another Ring deck/mixed nonnative Cantrips-detected deck unchanged; flag unset and =0 unchanged; =1 active; human/external chooser and MainPhase unpruned restore full mains. Alternate ON/OFF jobs in one batch to expose stale traits or cache contamination. Include Standard and 2HG.
7. **Full quality/cost A/B:** count actual removed main2 decisions/candidates separately at interior, horizon edge and executor/rollout sites. Compare per-game win turn, nonconvergence and forward/executor agreement at required depths; every slower searched game needs d8/b0 diagnosis. Measure balanced worker wall/thread time and units. No savings percentage is presently supported.

## State/key/replay cautions

Use a pure state predicate and existing ring/hand/land/stack/tail fields. Ring level, bearer status, pending temptations and hand identities already participate in state/key machinery; this policy does not require a new mutable “loot happened” latch or a hand snapshot allocation. If adding any new marker, key every future-determining read and reset it in both turn-start paths; the existing size markers alone cannot encode card replacement.

`DeckUsesSecondMain` is evaluated under each batch job’s arm. Put the new flag in the manifest/heurarm mechanism and use that SAME effective reader in runner and provider. Confirm trait computation after human/unpruned bypass setup. Ensure per-game cache resets isolate changed policy/uses_second_main; do not assume source-state equality allows cross-arm reuse. Preserve explicit phase order and committed-line placeholder alignment when main2 is absent versus empty. A stale precombat tail must never consume its original hand after Ring replacement.

## Cost opportunity

The restricted-main route can eliminate whole postcombat hosts on closed turns, including the expensive horizon-edge enumeration that the productivity overload leaves intact. Initial/early turns and games with at most one FI are plausible beneficiaries. Once Ring>=2 it intentionally restores the full phase, and a held FI also keeps it open, so savings may be materially smaller than deleting main2 globally. Existing development census and sampled profiles do not isolate this opportunity. Measure it before combining with the four existing bucket/prune arms.

Review continuity: goal 01a29f73-69a0-7a13-934b-63226825f613 complete; verified 25-minute timer PID215474/session64785 explicitly retired at completion; ROOT remained sole source/run owner and backup. Bounded review elapsed approximately five minutes.
