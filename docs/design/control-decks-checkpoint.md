# Control decks: analysis checkpoint (2026-12-24, pre-compaction)

USER request (2026-12-24): load new control decks, "at least do some of the heavy inference parts" while usage is
plentiful (~21 h). USER concern: integration is hard without the goldfish steps. Answer given: research scales freely;
implementation by MECHANIC package on one integration branch; validation duel-based (unit/scenario tests, duels vs the
small set both seats, duel Claude-play sweep, USER refs); duel census rows instead of goldfish GT (a standing duel
regression tier is a design decision to write up for the USER).

## Decks (all committed in the primary checkout on feature/control-mode, local commits; backup branch pushed)
- Counterspells (ledger `docs/design/analysis-Counterspells.md`; 12 missing; research DONE)
- Atemsis, Boros Control, Crucible, Swamps (added by USER 2026-12-24; research fan-out mostly DONE)
- Isochron, Madness, Blue Lifegain (added by USER 2026-12-24 just before compaction; coverage run, research NOT started)
  Missing: see `logs/control-decks/coverage-batch2.txt`.
  - Isochron: Isochron Scepter, Muddle the Mixture, Copy Artifact, Dawn Charm, Orim's Chant, Boomerang, Raugrin Triome
    (Scepter + Orim's Chant already researched under Boros Control)
  - Madness: Jaya Ballard Task Mage, Imperial Recruiter, Chandra Ablaze, Fiery Temper, Violent Eruption, Squee Goblin
    Nabob, Rings of Brighthearth, Plargg Dean of Chaos, Monument to Endurance
  - Blue Lifegain: Ivory Tower, Well of Lost Dreams, Paradox Haze, Dimir Aqueduct, Fabricate, Foil, Trinket Mage, Land
    Tax, Scroll Rack, Venser's Journal, Porphyry Nodes, Aetherflux Reservoir, Copy Artifact, The One Ring, Academy
    Ruins, Alhammarret's Archive

## Research drafts
`logs/control-decks/<Deck>/<card>.json` (gitignored scratch; brief `logs/control-decks/research-brief.md`).
Done: all 12 Counterspells; Atemsis (Atemsis, Treasure Cruise, Dig, Teferi, Narset, Lórien, Jwari); Boros (Jokulhaups,
Farewell, Wrath, DoJ, Ajani, Elspeth, Assemble, Rugged Prairie, Everybody Lives!); Crucible (Crucible, Azusa,
Icetill, Urborg, Yavimaya, Indatha, Field of the Dead, Thalia&Gitrog, Maelstrom Pulse, Abrupt Decay); Swamps (Hymn,
Mind Twist, Nightmare, Korlash, Consuming Corruption, Arena, Go for the Throat, Mutilate, Lashwrithe, Witch's Cottage,
Sorin, Ob Nixilis, Inquisition, Thoughtseize, Maze of Ith, Karakas). Still running at compaction: Commit//Memory; Slip/Silundi/Flow; Isochron Scepter+Orim's Chant; Strip
Mine+Wasteland.

## Design docs (uncommitted in primary checkout docs/design/)
- `duel-control-response-architecture.md` (R0-R10; counter wars; 4 existing bugs)
- `duel-hold-vs-deploy.md` (H0-H6 reaction fan)

## Cross-cutting findings (engine-level packages)
- Duel response menu gaps: end-step own-effect instants, flash creatures, graveyard-source casts, modal kinds,
  instant REMOVAL (Go for the Throat, Decay, Swords...), counter wars, active-side combat priority (no deck can cast an
  instant in its own combat).
- Planeswalkers in duel: no attacks on walkers, loyalty not projected (loyalty 0 on the other side); fixes live on
  wip/duel-midburn-integrated / wip/duel-int-stage3 (c112ce19c, 90e560156, 07b639a00 ...), not on feature/control-mode.
  `MTG_DUEL_PW_LEAF` off by default (USER call).
- Existing bugs: countered responses still apply effects (Remand draw, Brainstorm, flash creature); Toxic Deluge
  goldfish_inert also makes it uncastable in duels; creature-only burn (Skred) target is a heuristic pick (no-greedy
  violation); Swamp-count damage reads the wrong player's lands on the opponent's turn; fetch played+cracked misses
  landfall name count; bounce-land returns before landfall triggers (Scute Swarm too); extra-land-drop re-solve cap of 4
  passes unless Fastbond; position key omits graveyard land names; Fatal Push family resolver skips dies/LTB triggers;
  regeneration only in combat and only for the active player.
- Hidden info: discard needs opponent hand count + random discard over real hand + chance node over samples.
- Big shared mechanics: modal mode-mask; graveyard casting (flashback grant, delve, aftermath, Crucible land play);
  type-granting lands; no central LoseLife (92 raw sites); destroy-all / -N/-N sweep helpers; living weapon,
  Phyrexian equip.

## Integrator I1 (running)
Worktree `.claude/worktrees/counterspells-cards`, branch wip/counterspells-cards (base 2fb1076b4): WP-C1 caster-aware
cost, WP-C3 countered-response effects, WP-C2 Memory Lapse duel counter, Medallion, Dismiss, Spell Snare,
Miscalculation, Mystic Sanctuary, Force of Will. Handoff file if it stops: logs/cs/integrator-handoff.md.

## Open USER questions from the control-deck research (defaults taken)
See `docs/design/analysis-Counterspells.md` (Q1-Q7) plus:
- Atemsis: searched cycling decisions (default yes); Atemsis flash only at AfterAttackers/EndStep under Teferi (prune;
  needs USER); discard buckets (draft: dupes of a MV first); delve lands-first prune (default no).
- Boros: never-cast sweepers in goldfish (Wrath/DoJ/Jokulhaups/Farewell; default no prune); Jokulhaups pre-tap all/none
  only (default two options); out-of-combat regeneration now (recommend yes, Korlash needs it).
- Swamps: Consuming Corruption own-target prune/never-cast in goldfish (default no prune); Witch's Cottage fallback order
  Korlash > Nightmare > decline (review).
- Crucible: own cast order needed (USER-owned).
- Decay: active-side priority in its own combat: in scope? (default: record as a known gap in the duel stack design).
- Response design: U1-U4 (see the architecture doc); hold-vs-deploy Q1/Q2.

## Next steps
1. Collect the 7 running research drafts; launch research for Isochron / Madness / Blue Lifegain (dedupe vs existing
   drafts: Scepter, Orim's Chant, Copy Artifact shared).
2. Write `docs/design/control-decks-integration-plan.md`: mechanic packages in dependency order across all decks, the
   duel-validation route, and the duel-census-as-regression proposal for the USER.
3. Commit the design docs + ledger (primary checkout, local feature/control-mode commits ride along at landing).

Late additions: Ob Nixilis −3 own-target prune (USER call, default none); discard free-turn veto when the stripped hand
held a castable permanent (default yes, Sire precedent) and discard on the free-turn lock list (default yes); Kami of
False Hope ignores "can't be prevented" (existing bug); Ob's −8 is the first emblem given to an opponent.

## Update before compaction (all 5-deck research drafts DONE)
All research agents for Counterspells / Atemsis / Boros Control / Crucible / Swamps have finished (incl. Commit//Memory,
Slip/Silundi/Flow, Scepter/Chant, Strip Mine/Wasteland). Extra questions: Commit//Memory preferred discard (default no)
and goldfish self-targeting of Commit (default offered); Crucible LD target order under small budgets (default: only
colour source > utility lands > untapped first; ordering only); Scepter imprint package (default all 7 names + decline
searched); Silundi Vision decline-reveal in the duel (default not offered). Findings: duel forecast skips LANDS in its
per-removal counterfactual -> land destruction has zero search value in the duel today; PushFreeCast picks free burn
targets itself (greedy); Ranger-Captain cast lock is a 99-mana tax that free casts bypass; kicked faces report the
kicked MV.
Next: research for Isochron (Muddle the Mixture, Copy Artifact, Dawn Charm, Boomerang, Raugrin Triome), Madness (9),
Blue Lifegain (16; Copy Artifact shared), then the integration plan doc.

## Update 2026-12-24 10:30 UTC: batch 3 (5 more decks) research launched
USER added Artifact Destruction and Red Land Destruction (committed aec8b4b10). Coverage: logs/control-decks/coverage-batch2.txt,
coverage-batch3.txt. 55 unique missing cards (deduped: Isochron Scepter, Orim's Chant, Strip Mine already drafted;
Copy Artifact and Muddle the Mixture shared). Nine Opus research agents, by mechanic:
- AD removal spells: Ancient Grudge, Shattering Pulse, Smash, Shattering Spree, Embereth Shieldbreaker, Sylvok Replica
- AD hate permanents: Gorilla Shaman, Trygon Predator, Pithing Needle, Ratchet Bomb, Tormod's Crypt, Liquimetal Torque
- Artifact copy/type-change: Liquimetal Coating, Mycosynth Lattice, Sculpting Steel, Karn, Sword of Sinew and Steel,
  Copy Artifact (AD), Fabricate, Trinket Mage (Blue Lifegain)
- Land destruction (RLD): Molten Rain, Stone Rain, Pillage, Ruination, Roiling Terrain, Deus of Calamity, Shrine of
  Burning Rage, Jaya Fiery Negotiator
- Madness spells/outlets: Fiery Temper, Violent Eruption, Squee, Monument to Endurance, Plargg, Chandra Ablaze
- Madness engines: Jaya Ballard Task Mage, Imperial Recruiter, Rings of Brighthearth
- Lifegain payoffs (BL): Ivory Tower, Well of Lost Dreams, Aetherflux Reservoir, Alhammarret's Archive, Venser's
  Journal, The One Ring
- BL support: Paradox Haze, Scroll Rack, Land Tax, Porphyry Nodes, Academy Ruins, Dimir Aqueduct
- Isochron + misc: Muddle the Mixture, Dawn Charm, Boomerang, Raugrin Triome (Isochron), Foil (BL), Ketria Triome (AD)
Drafts land in logs/control-decks/<Deck>/. Next: collect, then docs/design/control-decks-integration-plan.md.

- USER ruling 2026-12-24 (Wizards legend rule: keep the card, not the Archmage token): see logs/control-decks/USER-RULINGS.md

## Update 2026-12-24 ~12:30 UTC: all research done (18 decks, 174 drafts)
- Batch 4 decks committed 16afec644: Arcane, Grandeur, Humility, Pinger, Reduce Cost Sorceries, Wizards.
- All 174 drafts in logs/control-decks/<Deck>/. Scryfall check (logs/control-decks/scryfall_check.py, batch endpoint):
  161 ok, 11 wording-only, 2 semantic (Smash: no regeneration clause; Murmuring Bosk: Treefolk reveal). Report
  logs/control-decks/scryfall-check.md; cache scryfall-oracle.json.
- Compact index logs/control-decks/draft-index.json; USER rulings logs/control-decks/USER-RULINGS.md.
- Planner agent writing docs/design/control-decks-integration-plan.md (waves: 0 data-only / 1 self-contained C++ /
  engine-fix track / 2 shared packages DAG / 3 duel architecture; consolidated USER questions).

## Update 2026-12-24 ~13:00 UTC: plan written, Wave 0 started
- Plan: docs/design/control-decks-integration-plan.md (e4dbd574b). 16 decks (not 18), 175 missing (Ancestral Vision
  was not in coverage). W0 17 / I1 6 / W1 60 (5 batches) / W2 90 (19 packages) / W3-only 2. Engine-fix track E1-E31.
  Pinger and Wizards are fully separable (W1 only). 20 USER questions in section 8.
- Research drafts backed up: origin backup/control-decks-research-20261224 (7d6649fb0).
- W0 integrator running: worktree .claude/worktrees/control-w0, branch wip/control-w0 off 2fb1076b4; scope W0a (12)
  + Razorfin + Azusa data + Ancestral Vision check; no build (cards.json is runtime); handoff logs/control-decks/w0-handoff.md.
- Next: W1-1 (Wizards) / W1-2 (Pinger + E1/E2) after the lane frees; E11 Toxic Deluge standalone early (check vs the
  USER-ruled DUEL_DELUGE levers on the duel tip first). Combined duel tip for W1+ must include wip/duel-midburn-integrated
  walker commits (58 commits missing from stage3-final): parent to assemble.

## Update 2026-12-24 12:20 UTC: no separate base assembly needed
The plan's claim that "58 walker commits on wip/duel-midburn-integrated are missing from stage3-final" is a
patch-id artefact: those commits were integrated into stage3 through a rebased lineage, so their hashes and
patch-ids differ. Checked by content at 2fb1076b4:
- Every feature marker is present, at the same or a larger file count: NC_REDRAW_SEEN, FETCH_DEFER,
  RevealTopLand, CYCLE_NEEDS_REPLACER, DUEL_DELUGE, b_flags, ThreatTier, walker attacks, own-life,
  Price of Progress, DamageReflection.
- The walker SBA and the responder-prowess code at stage3 are newer than the midburn tip's.
- The tree diff midburn-vs-stage3 is +566/-13968, the +566 being older versions that stage3 later rewrote.
**Base for W1+ = the combine gate's validated stage3-final tip.** An object-level replay script, kept for
reference, is at build/scratch/control-mode/replay_walkers.sh.

## Update 2026-12-24 12:30 UTC: E11 is already fixed on the base
On 2fb1076b4, WP13 added `DecisionProvider::CastsModelledInertCard`: TurnSolver's CastableOnItsOwnHere admits a
goldfish_inert card whose effect is modelled when the provider opts in. CycloneDuel opts in (the cast is offered
only while the opponent has a creature, and the X menu is restricted per the USER ruling of 2026-12-06).
Goldfish Cyclone still never casts Deluge. So **E11 is dropped as a standalone**. For Crucible, Reduce Cost
Sorceries and Swamps, their own duel providers opt in, and that goes with P2 (sweepers).
**Lesson for every integrator:** the research drafts read `feature/control-mode`, which is ~300 commits behind the
duel tip. Before touching any E-item or shared package, verify the claim against the base tip; mark already-fixed
items DONE rather than re-implementing them.

## Update 2026-12-24 12:45 UTC: K A/B: USER OK to stop ("feel free to kill it if needed")
USER, verbatim: "Okay, feel free to kill it if needed, though, to be fair, its answer is probably still relevant even
without the latest changes so there is some argument for keeping it going. A day is a long time, though."
Plan:
- **PAUSE, don't kill:** K A/B runs `--resume` on frozen bin/mtg.kab (f6687f13c), 227/600 done at 12:20.
- **When:** pause only when the combined-tip census is ready (gate passed). Until then nothing current can use the
  box, and two older big jobs wait on the lock: horizon stage 2 (PID 3534, 206/312) and Terastodon r6 A/B (PID 3521,
  480 jobs).
- **How to pause:** SIGTERM the mtg.kab batch (its loop exits on a non-134/139 rc and releases both locks).
- **Then:** the census goes ahead of the queued jobs. After the census, relaunch
  `build/scratch/duel/int/kab/kab_resume.sh` (it re-copies manifest.json -> manifest_work.json and resumes from logs/).

## Update 2026-12-24 15:57 UTC: K A/B now runs at 12 threads; lane unblocked
- **Why the lane was stalled:** the K A/B (24 threads, 18.5 GB RSS) left ~6 GB available. Every queued lane job needs
  slots*cap+2 >= 8 GB; Wave 0's chain needs 14 GB and the combined branch's unit tests need 18 GB.
- **The combined branch built cleanly:** `build/scratch/final/build.rc` = 0 at 14:17. Its mtg-test is queued in the
  lane (gate.sh PID 68507), and `gate.DONE`/`test.rc` follow.
- **K A/B paused and resumed (USER OK):** SIGTERM at 303/600 (rc=143; marker kept as batch.DONE.paused-24t). Resumed
  at once as `kab_resume12.sh` (NT=12, PID file resume12.pid), on the same frozen binary with --resume. Available
  memory went 6 -> 27 GB.
- **Cancelled lock waiters (nothing had run):**
  - Terastodon r6 A/B: its smoke had passed (rc=0); it was waiting for step 2, the A/B.
  - horizon stage 2 resume: 206/312 done.
  - Their exact commands are in terastodon/r6/ab_requeue_{cmd,env,cwd}.txt and horizon/hz_requeue_{cmd,env,cwd}.txt
    (under build/scratch/duel/).
  - Re-queue both after the K A/B and the combined-branch census.

## Update 2026-12-24 19:00 UTC: W0 done, W1-1 launched
- **W0 DONE:** 14 cards on `wip/control-w0` acdce2a69 (pushed).
  - W0a: 12 lands and spells. W0b: Razorfin Hunter and Azusa, as data with their E1/E13 notes.
  - Identity: 10 goldfish games and 2 duels byte-identical before/after. Filtered units 212/212.
  - Probes: 28 pooled games, clean. Rugged Prairie's filter colour is only partly confirmed in the logs.
  - Handoff: the agent's final report.
- **Ancestral Vision is NOT data-only:** CastOffSuspend resolves only damage, land search and tutor-to-hand, so a
  suspended draw_spell would draw nothing. Moved to **W1-3** (spell resolvers). Its oracle was verified against
  Scryfall 2026-12-24 (exact match) and added to the cache.
- **W1-1 integrator launched:** worktree `.claude/worktrees/control-w0`, branch `wip/ctl-w1` (off acdce2a69); scratch
  `build/scratch/ctl-w1/`; handoff `logs/control-decks/w1-1-handoff.md`. Its first build in that worktree is full.

## Update 2026-12-24 20:05 UTC: combine gate PASSED; srace handed off
- **Combine gate:** `wip/duel-stage3-final` 2fb1076b4 (pushed), full mtg-test 5008/5008. Tested `HEAD:src` 808d6cc20
  = the pushed tip.
  - Cleanups: MTG_DUEL_WAVE_MODEL=0 arm deleted; `duel.flags` now refused in favour of `b_flags`.
  - The push had created NO CI run. Manually dispatched as run 51656515499; background watch log at
    build/scratch/control-mode/ci_stage3final.log.
- **srace:** agent #1 handed off at 263K, fix built, not validated (WIP 2788514a2 + cd931c859 on
  `wip/duel-scratch-race`; handoff in that worktree's logs/duel/srace-handoff.md). Agent #2 launched; its handoff will
  be logs/duel/srace-handoff-2.md.
  - The fix moves duel play: Merfolk-vs-EE digest changed, units +15..21%, CPU +28% on the AI-vs-AI pair.
- **Wave option:** before arm done (EE 0/8 wins, Wave never attacked). Fail-without, full mtg-test and the after arm
  are queued in the lane.
- **Next duel step (unchanged):** once wave + srace validate, stack them on 2fb1076b4, then the 200-game census
  (ATTACK_HOLD / DEATH_RANK arms) + verify_duel_small_set_census.py. The census pauses the K A/B (USER OK), then the
  K A/B, horizon and r6 resume afterwards.

## Update 2026-12-24 20:50 UTC: W1-1 code written; 10-job build as the big job; K A/B paused
- **W1-1 agent #1 handed off (274K).** All 17 cards are in on `wip/ctl-w1` 39638cb25 (pushed): 14 full, 3 partial
  (Harbinger, AEthermage Sliver ETB, Patron duel tax). E5, E6 (confirmed real) and E7 are separate commits. Nothing
  compiled yet. Handoff: logs/control-decks/w1-1-handoff.md.
- **Lane builds at 2 jobs were the bottleneck** (W1 first build: 94/559 in 2 h, ~12 h projected). `burst_build.sh`
  killed the lane build, touched 27 possibly-stale TUs, paused the K A/B (USER OK) and builds with
  MTG_BUILD_JOBS=10 under both box locks. Then it resumes the K A/B (kab_resume12.sh).
  - Markers: build/scratch/ctl-w1/{build_burst.rc, build_base.rc, BURST.DONE}.
  - The script's K A/B pause matched the wrapper shell, not mtg.kab, so the lock was released with mtg.kab still
    running. The parent killed mtg.kab (PID 310002) at once. K A/B stands at 345/600; markers are
    batch.DONE.paused-burst2 and lock.log.
- **W1-1 agent #2 launched** (handoff-2: logs/control-decks/w1-1-handoff-2.md). Parent rulings given to it:
  - Q3 (Naban/Archmage 128 cap): make it a budget price, inert at unlimited budget (completeness rule).
  - Q4 (Channeler goldfish bounce restriction): stays in the engine as a sound fold.
  - Q2 (Treasure Hunt): unchanged.
  - Q5/Q6: become E32/E33 in the plan addendum.
  - E7: kept droppable. The default fix is to keep the 09-29 gate and search only WHICH cycler.
- **USER question:** E7 vs the 2026-09-29 dig ruling (in the parent's message).

## Update 2026-12-24 21:00 UTC: pre-compact state
- **Running:**
  - burst build: ctl-w1, 10 jobs, under the box locks; markers build_base.rc / BURST.DONE. Chain: K A/B resumes
    after it.
  - W1-1 agent #2: waits on build_base.rc; handoff-2 at logs/control-decks/w1-1-handoff-2.md.
  - srace agent #2: rebuild in the lane; srace-handoff-2.md in its worktree.
  - Wave option agent: fail-without, full mtg-test and after-arm in the lane.
  - Counterspells I1 agent: mutation run in the lane.
  - Terastodon cap-3 replay: in the lane, chain PID 24891 -> lower_comparison.md.
  - Windows CI on wip/duel-stage3-final: run 51656515499, log build/scratch/control-mode/ci_stage3final.log.
- **Old W1-1 agent #1:** stopped (279K). The burst build survived.
- **Waiters:** the duel marker waiter (claude-watch.sh) and a BURST.DONE waiter.
- **After compact:**
  1. Handle completions.
  2. When wave + srace validate, stack them on 2fb1076b4.
  3. Pause the K A/B and run the census.
  4. Resume the K A/B, then re-queue horizon and r6 (build/scratch/duel/{terastodon/r6,horizon}/*requeue*).
- **Open USER question added:** E7 vs the 09-29 dig ruling. Options (a) keep the gate and search which cycler
  [default], (b) E7 after a held-out A/B, (c) duel-only.

## Update 2026-12-24 21:45 UTC: inference fan-out (USER: use the remaining ~10 h of inference)
- Burst build rc=0 at 21:15; K A/B resumed at 12 threads (345/600).
- **Cast-order drafts, all 16 decks** (USER-owned, drafts only): 4 agents, branches `wip/castorder-{a,b,c,d}`, output
  `docs/design/cast-order-drafts-2026-12-24/<Deck>.md` + README-batch-{A..D}.md.
  A: Counterspells, Crucible, Atemsis, Boros Control. B: Swamps, Isochron, Madness, Blue Lifegain.
  C: Artifact Destruction, Red Land Destruction, Arcane, Grandeur. D: Wizards, Pinger, Humility, Reduce Cost Sorceries.
- **Write-ahead code (no builds)**, each off `wip/ctl-w1` 39638cb25 in its own worktree, to be cherry-picked onto the
  validated W1-1 tip and built incrementally in control-w0: `wip/ctl-w1-2` (Pinger + walkers, E1/E2/PG3),
  `wip/ctl-w1-3` (spell resolvers + Ancestral Vision, E8/E9/E15/E30), `wip/ctl-w1-4` (permanents/statics/copy,
  E3/E24/E12/E13/E22), `wip/ctl-p1a` (typed destroy route, spells half, E4). Common brief:
  logs/control-decks/write-ahead-brief.md; handoffs logs/control-decks/<batch>-handoff.md.
- W1-1 agent #2 at 252K: asked to hand off after validation v1 (handoff logs/control-decks/w1-1-handoff-3.md); r2
  rebuild stays queued in the lane for a fresh agent.

## Update 2026-12-24 22:30 UTC: cast-order drafts done (all 16); second write-ahead wave; routing fix
- **Cast-order drafts DONE** (USER review owed): `wip/castorder-a` da428e64d (Counterspells, Crucible, Atemsis, Boros),
  `-b` 3cf0b1626 (Swamps, Isochron, Madness, Blue Lifegain), `-c` f68a88939 (AD, RLD, Arcane, Grandeur), `-d` 4a0de6da1
  (Wizards, Pinger, Humility, RCS). Files docs/design/cast-order-drafts-2026-12-24/<Deck>.md + README-batch-*.md.
  Cross-cutting findings:
  - PROVIDER MISROUTING (static read): Humility -> EnchantedEveningProvider; RCS, Crucible, Boros -> AntiLifegainProvider;
    Pinger -> CreatureBurnProvider. Routing agent on `wip/ctl-routing` confirms with the W1 binary and gives every new
    deck its own provider (handoff logs/control-decks/routing-handoff.md).
  - A cast order cannot hold up counters/instants: that is WP-C6 hold-vs-deploy + the end-step window.
  - Wizards, Pinger, Humility, RCS have no main 2 (DeckUsesSecondMain false, duel copies it).
  - Ancestral Vision is SIDEBOARD-only (Blue Lifegain zone "side"); Worldfire in Swamps has no red source (USER Q).
- **Second write-ahead wave:** `wip/ctl-p2` (sweepers), `wip/ctl-p9` (regeneration + E16, E17), `wip/ctl-p11`
  (cast-lock + E18, E19), `wip/ctl-p20` (opponent discard). All off 39638cb25, uncompiled.
- **Integration order (proposed):** W1-1 validated tip -> routing -> W1-2 -> W1-3 -> W1-4 -> P1a -> P9 -> P2 -> P11 ->
  P20, each cherry-picked into control-w0 and built incrementally (10-job burst builds under the box locks when the box
  allows; the lane at 2 jobs is ~12 h per full build).

## Update 2026-12-24 23:00 UTC: write-ahead results so far (all uncompiled; Windows CI on each wip push = free compile check)
| Branch | State | Notes for the integrator |
|---|---|---|
| wip/ctl-routing | done | 15 new providers + duel skeletons, name signatures checked first in DetectDecisionProvider; probe queued in lane (build/scratch/ctl-routing/probe.err) |
| wip/ctl-p2 | done | 4 sweepers full; Elspeth -7 flying -> W3; Porphyry blank until P17; Farewell waits P4. P9 hook: DestroyAllTogether(cant_regenerate) -> DestroyRemoveTogether |
| wip/ctl-p1a | done | 10/11 spells; Shattering Spree -> P12; E4 partial (Slime/Shriekmaw searched, moves Prevent Damage; Fulminator + Foundation Breaker/Farm Animals open); stale Slime/Fulminator brackets |
| wip/ctl-p20 | done | 5 cards goldfish; duel never offers (W3); sizeof(GameState) assert +bool |
| wip/ctl-p11 | done | Chant + Oriss lock; E18 + E19 done. **Parent ruling: self-targeted Chant is a SOUND dominance fold (opp target never worse: the kicked no-attack is global) -> fold it ON at integration.** Gaps: adventure half under Ranger lock; Remand rider |
| wip/ctl-w1-4 | 2/3 | E3/E24/E12/E13/E22 + 10 cards; agent #3 on the last 7 + E3b (handoff-3) |
| wip/ctl-w1-2, -w1-3, -p9 | running | |
- GameState size asserts: P20 and P11 both bump `sizeof(GameState)` in Dominance.h; re-measure once after stacking.
- Wizards (W1-1 successor): Sea Gate Oracle's `etb_dig_count` should trip the provider-required red flag (WizardsProvider has no EtbDigCandidates policy).
- 22:15 UTC: **wip/ctl-w1-2 done** (11 cards, E1/E2/PG3/PG5; Creature Burn goldfish expected byte-identical, its duel moves).
  Integrator: the new Swamps/Atemsis/Boros/etc. providers (wip/ctl-routing) should opt in to
  `SearchesWalkerCastActivation` (adds the walker cast-turn activation; a capability, not a prune). Breakpoint key ids
  kActTapPingLive=240 / 241..254 may collide with another batch. Counterspells I1 DONE on wip/counterspells-cards
  d79a583d9 (5023/5023); W1-5+W0c and P4 write-ahead start off it (worktrees ctl-w1-5, ctl-p4).
- 22:40 UTC: **wip/ctl-p9 done** (shield + E16 + E17). P2 wiring: pass `!cant_regenerate` as DestroyRemoveTogether's
  last arg (no duel Destroy-message flag needed). P1 adds its own can't-regenerate guard via CantBeRegeneratedScope.
  Duel RegenOptions prunes include "never a second shield on one creature" (possibly lossy vs double removal; USER Q).
  Running write-ahead: w1-4 #3, w1-5 (+W0c, E25; base d79a583d9), p4 (base d79a583d9).
- 23:10 UTC: **wip/ctl-w1-5 done** (Muddle, Foil duel, Cottage, Jwari, Ruins main-phase only; E25 moves nothing;
  EquivalenceDiscovery fix: goldfish-inert MDFC cards no longer merged). **wip/ctl-p4 done** (6 modal cards, E21
  byte-identical for Jumbo Cactuar). Integrator notes for P4:
  - Flip `kModalRegenerateWired` to true and fill `ModalGrantRegenShield` with P9's `GrantRegenShield` when stacking
    P9 (a gated missing capability must not survive integration).
  - **No-greedy gap:** unpinned modal cast routes (free casts, graveyard casts) fall back to `ModalDefaultPlan` (first
    plan). Inside the search window that is a greedy pick: fan the modes on those routes before adopting (P5 owns the
    graveyard routes; free casts need the same fan).
  - Keep ONE copy of Farewell's exile bodies (P2 ResolveExileAllModes vs P4 ModalExileAllOfType).
  Running: w1-4 #4 (Lashwrithe + E3b), p8, p13, p15. The W1-1 #2 handoff is still pending (its v1 validation in lane).
- 23:40 UTC: **wip/ctl-w1-4 DONE** (tip 1eadb0654; E3b moves Merfolk suite + duel). **wip/ctl-p8 done** (Intuition, Gifts,
  FoF; adversarial opponent choice via one function `oppchoice::OpponentChooses`, static card values; R8 duel pick
  hook). **wip/ctl-p15 done** (Humility, Living Plane, Lattice (colourless reader owed), Coating, Torque, Urborg,
  Yavimaya; CR 613.7 timestamps). P15 touches RefreshTypeStatics: **EE duel games must be byte-identical** (EE is the
  duel small set's key deck, not a suite deck) -- check with a duel digest, not just smoke.
  Running: p13, p10 (P11 replayed onto P9 first; conflict notes coming), p5 (closes P4's ModalDefaultPlan gap), p14.
- 00:00 UTC 12-25: **wip/ctl-p13 done** (Anvil full; Scepter imprint + copy-cast for fixed-target burn only -> P12;
  30 reducer sites unified, byte-identical by construction; E10 moves nothing; the chooses-a-type reducer gaps
  (Incubator/Herald's Horn) are a separate measured change). **wip/ctl-p14 done** (Death's Hold, Misfortunes full;
  Splendor/Haze attach only, hooks for P15/P16/P17). Integrator notes:
  - kDothPinMaxOrd: >4 upkeep choices fall back to the provider pick = a cap acting as a gate (completeness): make it
    a budget price (pre-existing DotH cap, now also reached by Misfortunes).
  - Misfortunes: add the "search, find nothing" (shuffle-only) option; cheap, avoids a small lossy omission.
  Running write-ahead: p5, p10, p12, p16.
- 00:15 UTC: **wip/ctl-p10 done** (P11 replayed onto P9 as 0d321918d..1e10188ed; conflicts: SpellEffects.h 3 hunks
  (CombatDamagePreventedNow vs CantAttackThisTurn: keep both, prevented check first), OpponentResponses.cpp Windows()
  (regen line then Chant loop); Korlash full, Oriss grandeur lock (shield owed), Linessa partial). **Parent ruling:
  Oriss grandeur targeting ourselves is a sound dominance fold, same as Orim's Chant (opp target never worse) -> fold ON
  at integration.** Linessa self-target in autonomous search is a completeness gap (deferred; human play offers it).

## Update 2026-12-25 00:30 UTC: Windows CI as the compile oracle for write-ahead branches
- Every wip/ctl-* push runs the Windows build + full mtg-test on GitHub Actions. The W1-1 base (39638cb25) COMPILES on
  MSVC; its tests fail in ~25 cases (cast-order, dig searched choice (E7), equip host fold, fluct order, INT-9 ...) =
  W1-1's to fix. Other branches show real compile errors (p15 sizeof asserts; p1a SigBucket::back).
- **CI compile-fix agents** (brief logs/control-decks/ci-fix-brief.md; no local builds): A routing/w1-2/w1-3,
  B w1-4/p1a/p2, C p9/p11/p20/p10 (p9+p11 fixes cherry-picked into p10), D w1-5/p4/p5/p8/p13 (green I1 base),
  E p15/p14. p12 and p16 (still being written) get fixed after. Handoffs logs/control-decks/ci-fix-<group>-handoff.md.
- **wip/ctl-p5 done** (Snapcaster, Gearhulk, Treasure Cruise, Commit//Memory; closes P4's ModalDefaultPlan gap at every
  graveyard-cast site; residual: random-reveal free casts (cascade etc.) still default -- no deck can hit it; Dig
  Through Time waits for W1-3's take-K).
- 00:45 UTC: **Terastodon lower-cap chain DONE** (build/scratch/duel/tera_small_500/lower_comparison.md, head
  500583301): caps 2/3/4/6/8 give 0 winner changes and 0 state-digest changes vs 8 on the 20-game census; work units
  within 0.07%. Default stays 8 (no evidence for a narrower provider menu). Chain closed; the r6 A/B requeue is separate.
- 01:00 UTC: **wip/ctl-p12 done** (generic Isochron cast-a-copy for every imprint (Chant/Dawn Charm/Boomerang once their
  packages land; counters need the W3 opponent-turn window), spell replicate + Shattering Spree (destroy via P1a), fixed
  a P13 bug: Scepter target/scry pins missing from both plan signatures). Added to CI-fix group D after p13.
- 01:10 UTC: **wip/ctl-p16 done** (Pithing Needle searched name; Karn static/+1/-2 wish (sideboard toolbox default);
  one ActivationBlocked predicate at every site, gated by `deck_act_statics`). Glue commit 56d4efa4e needs P14: CI-fix
  group E keeps it on wip/ctl-p16-p14-glue and reverts it on p16 until P14+P16 are stacked.
  **All write-ahead batches now written**: routing, W1-2..W1-5, P1a, P2, P4, P5, P8..P16, P20. Not started: P1b,
  P3, P6, P7, P17, P18, P19, and W3 duel architecture.

## Update 2026-12-25 00:50 UTC
- Burst rebuild of the W1-1 tip c98c927db ("r2", 10 jobs, both locks; build/scratch/ctl-w1/burst_build2.sh, markers
  build_r2.rc + BURST2.DONE). K A/B paused at 403/600 (mtg.kab SIGTERM; batch.DONE moved to .paused-burst3); the script
  resumes kab_resume12.sh after the build. W1-1 agent #3 launched from logs/control-decks/w1-1-handoff-3.md
  (9 unit failures, StompySurprise seat-B duel memory blowup, probes, post2.sh). Sea Gate Oracle etb_dig_count
  provider policy (routing probe red flag) lands with the Wizards provider at routing integration.
- **wip/ctl-p19 done** (7c68d3877; splice onto Arcane: Glacial Ray, Evermind, Psychic Puppetry, Pyromancer Ascension;
  Wear Away data only until P1; Desperate Ritual route kept byte-identical; doc docs/design/splice-p19.md).
- **wip/ctl-p17 done** (a48f9221b; kDothPinMaxOrd cap removed via extension vector; own-upkeep trigger set + order
  axis with sound fold unless a Well is out; Paradox Haze steps; Land Tax, Ivory Tower, Journal, Ring partial, Well
  partial; Scroll Rack deferred). Glue for Porphyry Nodes on wip/ctl-p17-p2 13d50d605 (take after P2).
  **Integrator note:** the Well X menu cap (128 / 256 entries) is a cut, not a price -> convert to a ChargeDecisionUnits
  price (inert at unlimited) at integration. sizeof asserts are estimates (GameState 1920, kPlanDomAssertedSize 872).
- Duel srace fix squashed: **a64c8d8c0** on wip/duel-scratch-race (11/11 focused, 4986/4986 full; +15-28% cost on
  EE/Merfolk; h22 replay EE wins round 6). Follow-up agent: forecast inside scratch copies (items 1+2 of the forecast
  design point) on wip/duel-srace-forecast, stacked on a64c8d8c0 so the census can take it or not.
- **wip/ctl-p1b done** (28a37a861 on p1a 60a6637ba; Strip Mine, Wasteland, Gorilla Shaman, Sylvok Replica, Trygon,
  Deus, Sword of Sinew and Steel; E4 remainder (Fulminator, Farm Animals, Foundation Breaker searched); LD target order
  with fetchlands last). Moves Landfall Elementals and Martyr Lifegain. **Integrator notes (no-greedy rule):** (a) a
  second combat destroy trigger in the same combat "takes the provider's first option" -- a greedy pick in the window,
  must be searched (combine ranks) before landing; (b) plans already carrying a Harbinger dig / proliferate choice are
  not fanned for destroy -- same defect, fan the product. Ability modes ~63 of 64 with siblings: widen the mode type
  if the static_assert trips. CI-fix group F launched for p19, p17 (+p17-p2), p1b; p7/p18 added when written.
- **wip/ctl-p7 done** (5acebdd9c on w1-2 25129649d; Reanimate, Animate Dead, Dance of the Dead, Unburial Rites full;
  Buried Alive needs P8; Soul of Innistrad body only; E31 Unearth target searched (Fluctuator expected byte-identical:
  one legal target)). Integrator: P5 EmitGyCastVariants `|| UsesReanimatePin`; P8 three hooks (ParamsBinLibraryCards,
  tutor_types filter, opp_choice_count 0 -> graveyard); P3 ApplyLoseLife; GameState 1944 (+P5 24 = 1968).
  Cast-order tier 21 for reanimation casts = USER-owned (surfaced).
- **wip/ctl-p18 done** (f4f55ed18 on p12 5ccf14e74; Fiery Temper, Violent Eruption partial (no divided-damage search),
  Jaya, Plargg partial, Monument, Chandra Ablaze partial, Rings partial). **Integrator notes (no-greedy rule):** Chandra
  -2's second madness trigger in one wheel takes the default; Monument's mode at the cleanup discard is a provider
  default (drain if lethal, else draw/Treasure) -- both are in-window picks: search them at integration (or prove the
  cleanup Monument mode beyond the horizon). Jaya fan R*T^2 term (576 actions on a 3-creature duel board) -- watch cost.
  Chandra -7 "any number" -> "all" in goldfish = sound fold, ON. CI-fix group F now has p19, p17(+p2 glue), p1b, p7, p18.
  **All write-ahead batches except P3, P6 and W3 are written.**

## Update 2026-12-25 01:05 UTC: duel stack prepared
- **Wave attack DONE:** wip/duel-wave-attack 3d1bebef9 (fail-without 3 tests; full mtg-test 4987/4987; unsound
  after-blockers menu prune REMOVED; split route wired; 1/8 digests moved: EE Grove-for-Wave at Merfolk's end step,
  same loss/round -- the census A/B covers it; d8 b0 look owed).
- **Stack:** `wip/duel-stage3-stack` (worktree .claude/worktrees/duel-stage3-final, warm build dir) = 2fb1076b4 + wave
  (2 commits; DuelSplit.inc conflict resolved: ChainCopy windows + x_win_mask both kept) + srace a64c8d8c0. Pushed.
  The forecast-in-copy follow-up (wip/duel-srace-forecast, agent running) goes on top when validated.
- **Census chain ready, NOT launched:** build/scratch/duel/stage3_stack/chain.sh <head> = pause K A/B -> 10-job Release
  build + full mtg-test (gate.DONE) -> PGO -> 600-job census (base 200 + ATTACK_HOLD 200 + DEATH_RANK 200, both sides)
  -> verify on manifest_base.json -> resume K. Prior 280-job census took 3.5 h at 24 threads, so ~7.5 h.
- **wip/ctl-p3 done** (d3f1f5a13 on 39638cb25; central LoseLife/PayLife + turn_player_locks (can't lose life / can't
  lose game / can't win / player hexproof); 84 raw sites migrated (72 LoseLife, 12 PayLife), pure refactor with no lock;
  game-end lock at every loss/win setter incl. 25 empty-library sites (MarkLostOnDraw); CR 119.8 pay-life gates;
  Everybody Lives! partial (duel opponent-turn cast deferred; player-hexproof not read by face-target enumeration).
  Integrator: with P7, keep P3's ApplyLoseLife block; sibling sites to migrate listed in the agent report (W1-2
  DrawCap.h:100, W1-3, W1-4 eq_life/Aetherflux, P17 One Ring, P18, P4 ModalSpell.h:469, duel pay_active lambdas).
  Sizes: GameState 1896 (alone), Permanent 336. Smoke byte-identity is the gate (refactor).
- **wip/ctl-p6 done** (f769f9336 on 39638cb25; Crucible of Worlds + Icetill Explorer full; ~165 threaded sites; name
  fold ON; E14 graveyard-name key fold; E23 premise stale (Kaldring fires landfall; skips only land-play riders) ->
  comment only; Strip Mine loop composes with P1b with no extra code). "Replay a fetch only if a drop remains" prune NOT
  implemented (lossy -> USER + data if Crucible misses the 3x Hinata gate). Viewer check on the untouched base fails one
  Sea Gate Oracle dig prompt -> told W1-1 agent #3. CI-fix group G launched for p3 + p6.
  **ALL planned write-ahead batches are now written** (W3 duel architecture is the only unwritten part of the plan).

## Update 2026-12-25 01:35 UTC: W3 (duel architecture) write-ahead started
- Brief: logs/control-decks/w3-write-ahead-brief.md. Base I1 d79a583d9 (wip/counterspells-cards). Worktrees
  .claude/worktrees/w3-<pkg>, branches wip/w3-<pkg>:
  - **r3**: R3 + R3b, the response exchange capped at 2 (cap-2 byte identity is the gate).
  - **eot**: draw-go end-step own-instant window (§5) + flash creatures / composite casts (§6).
  - **ldf**: LD-F land destruction forecast + opponent graveyard/hand/emblem/player-aura wire verbs.
  - **off**: off-turn instant removal / activations (§3.9, S4/G6), PG4 ping responder, Maze, Karakas.
- CI-fix: P2, P9, P14 compile clean (base-only failures); P1a test fixes 499622b29; W1-4 a435bcc7e; P10 4d178dc3f.
- **wip/w3-off done** (5bb361763; handoff logs/control-decks/w3-off-handoff.md). Maze of Ith full (engine + duel);
  off-turn removal / activation menus in src/ai/duel/OffTurnResponses.inc, each family compiled out behind a
  landed-branch macro in src/ai/duel/OffTurnLanded.h (flip per branch at integration + add family tests). Q19 own-combat
  after-blockers menu built (split route = new gap active_combat_split). **Integrator/USER:** the removal window rule
  mirrors burn's accepted window restriction but is a NEW lossy narrowing for removal -> ship it as a default-OFF lever
  (all targets in every window) unless the USER agrees; Ratchet Bomb end-step-only tick claimed as a sound fold (check).
  Permanent flag byte 7/8 bits used (P15 adds the 8th).
- CI-fix: W1-5 and P4 green; P15 fix 58f90c824 (Humility twins built before card load); group A handed off -> A2
  (reverted the Sharpshooter self-target engine prune; USER Q candidate); group D handing off at 266K.
- **wip/w3-eot done** (3e310f8df; 7 commits; extends OwnActionOptions, src/ai/duel/OwnInstantWindow.inc; allowlist of
  own-state instants + flash creatures (Teferi grant); in-resolution choices via duelresp::OwnerChoose). Light-up
  commits need their branches: 1020b3153 (w1-3), 49d773fb0 (w1-1), 36fc1cfd8 (p8), 3e310f8df (p5). No small-set duel
  moves. Follow-ups (completeness, not USER questions): generic own-state instants (Spore Swarm, Harrow, Nourish ...)
  not offered; Intuition/Gifts at the end step; Snapcaster grant target unsearched (R3/R7). Latent defect noted:
  Hullbreaker Horror's cast trigger in the flash option acts on the other side.
- **wip/w3-ldf done** (ef331c3a8; LD-F land counterfactual in MakeForecast (no lever; rides develop_alt; identical when
  no land leaves); duel wire v2: Discard / DiscardOwner / RevealHand / GraveExile / Emblem + zone views; K-sample
  re-deal of hidden cards; per-consumer one-line hooks in DuelZoneWire.cpp for P20/W1-4/P4/P7/W1-2). Expected duel
  movement at integration: EE (FoV / O-Ring on lands), Stompy (Terastodon), Cyclone (Ulamog) -> play change, AB.
  Follow-up (correctness, not a USER question): existing graveyard readers (Deathrite etc.) into ZoneReadsOf (moves
  duels -> its own AB). Siblings adding MsgKinds append after Emblem (kVersion 2).
- W3 wave 2 launched: **w3-modal** (R6 duel side + R8 FoF split/steal/C9; base wip/ctl-p4 bc8d7816e) and **w3-trig**
  (trigger response windows S1/G2/G3 + E26 umbra, E27 reveal publicity, E28 Ward; base d79a583d9). Attackable walkers
  need no port (already in 2fb1076b4, checked 12-24 12:20). Left for after R3: R4 split wire, R5 uncap, R9 viewer,
  R9b, H0-H6 hold-vs-deploy.
- **wip/w3-r3 done** (75a87f5c0; new src/duel/DuelExchange.{h,cpp}; GenericWindowY + FovCounterStep on the exchange at
  cap 2; R3b: Force-rooted exchange, Chain copy-backs as follow-ups, S1 trigger points closed (every deck returns 0);
  transposition memo; `[duel-exch-census]`; 300-seed randomized unit test exchange vs SearchResponse). Expected
  movement: none (cap-2 identity argued, D gate is the check). D4 per-decider pricing wired but OFF until R5 (design
  question surfaced). Sizes hand-computed: Player 240, GameState 1944. R4 (split wire) + R5 (uncap) next, on top.
- **wip/w3-trig done** (21d533405; merge AFTER w3-r3, which already built most of the in-process trigger window).
  E28 Ward (src/core/Ward.h; settled at shared resolution sites; responder must prepay), E26 umbra in
  DestroyRemoveTogether, PrioritySite::counterable + TriggerWindowKinds/TriggerMenu hooks (empty on base), split GAP
  `trigger_window`; E27 already done on the base (test guard only). No small-set duel moves; ward/umbra decks
  (Hydras, Pirates, Sea Creatures, Colossus Hammer, Soldiers, Auras, Bruna, Alchemist) move in wider duels.
  **Integrator (soundness):** the ward "pay whenever able" fold is sound only when the cast itself is worth nothing --
  restrict it to sides with no cast-matters effect (prowess, storm, magecraft, Archmage copy) and search pay/decline
  otherwise. Viewer-audit inert classification of the ward params = USER OK (surfaced).

## Update 2026-12-25 02:30 UTC: forecast follow-up done; census chain LAUNCHED
- **wip/duel-srace-forecast done** (aa2abac30 + doc 0dd584533): active side's window copy and own-end-step sweep playout
  search with its forecast; thread-safe lazy ForecastAlt; fail-without 6 assertions; full mtg-test 4988/4988; cost
  ~flat. EE-vs-Merfolk play moved (Hexcatcher sacrifices Kumena's Speaker) **with the game digest unchanged** -> the
  duel digest misses response choices (instrument gap; owed: put window picks in the digest). Split route: X's copy in
  Y's process gets no forecast (documented gap).
- **Stack tip 01d249049** on wip/duel-stage3-stack (pushed) = 2fb1076b4 + wave (2) + srace + forecast (2).
- **Census chain launched 02:28** (build/scratch/duel/stage3_stack/chain.sh 01d2490...; log chain.log; markers gate.DONE,
  pgo_build.DONE/pgo_binary.sha256, dry.DONE, batch.DONE, verify.DONE, CHAIN.DONE). K A/B paused at 418/600; the chain
  resumes it at the end (~10 h).
- **wip/w3-modal done** (86a9a4cd4 on p4; R6 duel completions (own-permanent bounce, steal in menus, TricksOf), C8
  MsgKind::Steal (closes LDF-FOREIGN-REANIMATE), R8 FoF separator searched by the real opponent (in-process + LocalPeer;
  split = GAP opp_choice_split), C9 partial (needs R3b's S1 opening)). Wire kVersion 3; merge order P4 -> LDF -> P8 ->
  MODAL. **Integrator (completeness rule):** "opponent draws" for Charm/Sublime offered only when it decks the opponent
  is the design's 8.3 LOSSY narrowing -> engine default must offer it always; the decking-only restriction becomes a
  default-OFF lever (R10) for a USER decision.
- **wip/w3-r45 done** (a85cf0510 on w3-r3; R4: window_x_op (src/duel/DuelXOp.*), casting zone in the split patch,
  duel_priority frame (unwired until R9); R5: uncapped for engine sides (human sides stay cap 2 until R9; FovCounterStep
  stays cap 2 = R5-FOV), depth waves priced by kExchLeafFloorMs (default 1 virtual ms, MTG_DUEL_EXCH_LEAF_FLOOR_MS;
  inert at unlimited), D4 per-decider pricing ON, K-sample Combine, SearchResponse deleted (Q9 put moved). Play change
  for every deck with counters -> R5 AB + backstop + d8 b0 at integration. kVersion collision with LDF (both "3" /
  "2") -> renumber at merge. USER question: the existing U2 tax-counter prune is LOSSY in a counter war (kept as is).
- **wip/w3-r9 done** (0beacbd28 on w3-r45; R9 af1bcb35b: duel_priority at every human exchange node, human cap lifted,
  old capped path deleted, follow-up/tax prompts, nc-priced X when the human is Y, R45 split hand-order bug fixed;
  viewer 988bd0d9d: stack panel, auto-pass stops (Q2 defaults), DECISIONS/audit rows, node checks pass; R9b 0beacbd28
  separable: OwnerChoose choices as exchange choice nodes (moves Cyclone/Snow/Mill duels -> own AB)). USER Qs: Q2
  stop defaults (beginning-of-combat and draw step now auto-pass for a human); R9b default ON.
- **wip/w3-hold (H0-H3 + part H4)** (f6298c2b8 on w3-r45; handoff logs/control-decks/w3-hold-handoff.md): forecast
  records per-spell casts (H1), lookahead walks them with counter/end-step reactions as a `react_` BoundaryFan axis
  (H2/H3, src/duel/DuelHold.*), hold census (H0); levers MTG_DUEL_HOLD_PAY / MTG_DUEL_HOLD_PLAYOUT default OFF (USER
  Qs). OWED before adoption: H3 budget waves / per-branch price (cost risk: crossings multiply by reaction width),
  H5 (Remand/Lapse return the spell -- current bias over-values them), H3b non-counter reactions. HOLD agent #2 launched.
- 03:19 UTC: census chain gate FAILED rc=12 at 01d249049: 1 unit case (test_duel_midburn whole duel: split route B
  windows 0 vs in-process 3). Cause: my wave/ChainCopy merge -- the wave guard in the split's window-menu build
  required y_menu, so a responder with no duel menu never got its Chain Lightning copy on the split. Fixed as
  8788b4639 (same gate as EmuWindow: y_menu or ChainCopy), pushed; chain relaunched 03:19:45 on 8788b4639 (old
  markers renamed *.rc12-01d249049). K A/B paused again at 418.
- 03:30 UTC: stack gate PASSED (8788b4639, full mtg-test); chain now on PGO build -> census. **Claude-play duel sweep #2**
  launched on the stack Release binary (build/scratch/duel/claude_play/bin/mtg.stack + cards.stack.json; brief
  BRIEF2.md; sessions under claude_play/sweep2/; reports logs/duel/claude-play-sweep-2/<KEY>.md): 5 Opus pilots
  (EE, Stompy, Merfolk, Cyclone, MBurn), same 20 cells as sweep #1, checking sweep-#1 flags + new defects.
- **wip/w3-hold part 2** (14739d997): H3 budget = 3 waves (all-pass / one reaction + one end-step / rest) + per-plan
  price MTG_DUEL_HOLD_REACT_UNITS (default 2, unit site kReactPrice, inert at budget 0, turn-complete stop); H5
  Remand/Lapse return the spell via memoised counter-replays of the forecast (no lever: correctness, validated by the
  integration AB); H3b non-counter after-cast actions, after-attackers point (flash blockers), follow-ups; H4 window
  coherence behind MTG_DUEL_HOLD_WINDOW_EOT (default OFF until AB). GameState tripwire 1992 (measure). Calibrate the
  price from the [duel-hold] census at first compile. **W3 is now fully written** (r3, r45, r9, eot, ldf, off, modal,
  trig, hold); none compiled.
- **W1-1 agent #3 handed off** (358K; logs/control-decks/w1-1-handoff-4.md; wip/ctl-w1 tip 3174e7653, pushed): all 12
  unit failures were test defects (fixed); seat-B memory blowup root-caused = AppendRaggaInstanceVariants building every
  Channeler bounce target combination per plan (1.3 GB lists) -> copies past 4,096 priced (1 unit each, inert at b0).
  OWED: lazy instance fan (a b0 Wizards duel can still OOM). W1-1 units 65/65; GF probes 16/16; viewer audit passes;
  duel probes 2/20. Chain build/scratch/ctl-w1/launch3.sh (PID 680482, one lane admission: duel probes -> post2 ->
  markers val_v3/DU.DONE, val_v2/POST2.DONE, val_v3/PROBE3.DONE, LAUNCH3.DONE) ~6-10 h. Agent #4 launches at
  LAUNCH3.DONE. P1b/W1-3 CI: W1-3 Increasing Ambition = real fold defect (BuildGyCopyRuns folded pinned packages),
  fixed 4d5a56779.

## 2026-12-25 04:10 UTC — census STOPPED for a correctness defect; two sweep-2 fix agents
- The phase-1 investigation of the sweep-2 Remand flag (Cyclone N1/N2) found that **engine responders are affected too**:
  `CanPayLive`/`PayMana` (src/ai/duel/OpponentResponses.cpp ~224) check `AvailableManaPool().CanPay`, which credits any multi-colour land as
  wild. Blood Crypt "pays" {U}, and Merfolk's creature-only lands "pay" Sink into Stupor. `(void)PayMana` sites still counter and draw.
  Extracts are in build/scratch/duelinv/.
- I killed the census chain (my own run) at 04:02 during its PGO link. No census games had been played. The K A/B was resumed by hand (kab_resume12e.nohup).
- Fix agent 1 (exact affordability) works in .claude/worktrees/duel-stage3-final (wip/duel-stage3-stack, incremental build).
- Fix agent 2 (annihilator pool, Phantasmal Image becomes-targeted sacrifice, human attack declaration in duels, block-prompt attacker
  targets) works in .claude/worktrees/duel-sweep2-fix (wip/duel-sweep2-fix).
- Burst build helper: build/scratch/duel/stage3_stack/burst_build.sh <wt> <tag> [test]. It pauses the K A/B, runs `-j10` under both locks, then resumes the K A/B.
- Next: merge both fixes onto wip/duel-stage3-stack, then relaunch chain.sh <newhead> (rename the old gate.DONE first), then read the census arms.

## 2026-12-25 ~05:00 UTC — sweep 2 complete; pre-merge done; first-compile agent launched
- Sweep 2: all 5 pilots done. Summary in logs/duel/claude-play-sweep-2/SUMMARY.md (EE 2-2, Merfolk 3-1, Stompy 2-2, Cyclone 0-4, MBurn 4-0).
- Fix 1 (exact affordability): 6da373704 on wip/duel-stage3-stack; units 5019/5019. A Force of Vigor LiveCanPay follow-up is in progress (same agent, its last step).
- Fix 2 (wip/duel-sweep2-fix) and fix 3 (wip/duel-sweep2-fix3) are both past 250K and handing off after their current bursts: logs/duel/sweep2-fix-handoff.md and logs/duel/sweep2-fix3-handoff.md.
  The successor of fix 2 also takes EE N1 (FoV menu targets the land the same plan fetches) and EE N2 (Burn's Fireblast after combat / prowess), plus the stale-display items.
- Two burst failures (s2fix1, s2fix3a) were stale PCH from headers edited mid-build. Briefs now forbid editing during a burst.
- CI-fix G: P3 b0e5d560d and P6 f769f9336 are clean (only the 12 base failures). A2: routing compiles; w1-2 and w1-3 CI pending. D2: waiting on p8.
- Pre-merge DONE: wip/ctl-premerge tip 67cd97047 (199 commits on c98c927db, never compiled). Notes in logs/control-decks/premerge-notes.md. git rerere holds a BAD P14 record.
  A first-compile agent is running in .claude/worktrees/ctl-premerge (bursts tagged pm*). Handoff file: logs/control-decks/premerge-compile-handoff.md.

## 2026-12-25 05:54 UTC — sweep-2 fixes 1-3 merged; census chain RELAUNCHED on a7036f467
- wip/duel-stage3-stack (pushed) = 8788b4639, then fix 1 (6da373704, 88c63d21d), then fix 2 87b757c6e (from e650915fd), then fix 3 ab271382b/da8d51eea/a7036f467 (from d51f70ea3/37a620e86/601f09905).
  Fix 3: the Vial-put Image now branches on its copy target, which moves Merfolk goldfish GT. Searing Blaze without landfall = a poor choice, not a model bug. Cascade Protege left heuristic.
  At landing, run `test/viewer_protocol_check.py --strict` on references/Merfolk/.
- chain.sh a7036f467 launched 05:53:40: gate, then PGO, then the 600-job census, then the K A/B resume. Old markers renamed *.8788b4639 / *.killed. Waiter: wait_chain.sh.
- The fix-2 successor is on wip/duel-sweep2-fix-b (base 87b757c6e) doing EE N1, EE N2 and the display items. Cherry-pick its commits onto the stack for landing.
- CI-fix B done (p2/p1a/w1-4 clean). srace CI green. A2: w1-3 green; w1-2 pending. F: p17-p2 and p1b clean; p7 fix 53670e280 (picked into pre-merge as 2ae88fdb5); p17 pending.
- Pre-merge first compile: 4d5a56779 picked as cb8ce7cd2. pm1 burst queued. That agent hands off after pm1.

## 2026-12-25 06:10 UTC — USER: NEVER wait on Windows CI (notification only)
- USER: "we should NEVER wait on it. We should only leave a notification so that we can respond to problems." /
  "getting a notification is completely fine. I just don't want this EVER to be a bottleneck."
- CI is no longer the compile oracle for write-ahead branches. Compile locally (lane/burst). The briefs in logs/control-decks/ are marked superseded.
- Stopped CI-fix agents A2 (only waiting on the w1-2 run) and F (only waiting on the p7 run). Both had written their handoffs.
  Everything they produced is already in the pre-merge, which compiles locally.
- One notifier only: build/scratch/ci_notify.sh (premerge, duel-stage3-stack, duel-sweep2-fix-b; polls every 10 min). Nothing waits on it.

## 2026-12-25 ~06:50 UTC — pre-merge COMPILES; inference fan-out round 2
- wip/ctl-premerge e869c4072 (pushed): GCC Release builds all 606 targets. pm1 units 5474/5477.
  The kicker census and P11 failures are fixed (test-only, not yet rebuilt). W1-2 PG5 deathtouch equip is open.
  Sizes: Player 224, GameState 2000, Permanent 344, StackEntry 424, Plan 872. PermAbilityMode bits widened to 128.
  Successor agent works from logs/control-decks/premerge-compile-handoff.md: lane builds (the census holds the box), PG5, then cherry-pick wip/ctl-nogreedy.
- wip/ctl-nogreedy (unbuilt): 5c7955b5a P1b destroy fan, ca12c3dbc P17 Well X multi-digit, 004769440 Misfortunes find-nothing,
  544ecfce5 P18 Chandra −2 all madness triggers searched, c22379553 Pillage no-regeneration.
  Part 2 agent (nogreedy-handoff.md): a new pin field for the P1b second trigger and P18 Monument mode; DotH 128, Harbinger 27 and cleanup-pin gates to prices; Jaya and Terror regeneration.
- Docs committed: docs/design/control-decks-user-questions.md (consolidated questions, top 10); docs/design/discard-drafts-2026-12-25/ (all 16 decks).
- Sweep-2 review findings: fix-4 agent on wip/duel-sweep2-fix4 (duel-sweep2-fix3 worktree; Image trigger at targeting time, gone-target riders, Chain copy fizzle,
  Image plan-local pins, creature-type mana, forced-discard wrong-hand bug).
- W3 review agents (a: r3/r45/r9/hold; b: eot/ldf/off/modal/trig) fix by reading. Notes in logs/control-decks/w3-review-notes.md.
- CI-fix agents all stopped or finished (USER: never wait on CI).

## 2026-12-25 ~07:15 UTC — batch 5 decks (USER): research fan-out; PRE-COMPACT state
- USER added: Braid of Fire, Confusion, Esper Curse Control, Reduce Cost Instants (committed in the primary checkout, feature/control-mode local; backup pushed).
  Coverage is in logs/control-decks/coverage-batch5.txt: 46 unique cards missing vs wip/ctl-premerge cards.json plus the 174 drafts.
- 7 research agents (Opus, drafts only, per research-brief.md, no worktrees needed). Drafts go to logs/control-decks/<Deck>/<slug>.json plus a README-<X>.md:
  A Braid spells (Braid of Fire, Starstorm, Comet Storm, Expansion//Explosion, Impulse); B shared lands and blue cards (Karn's Bastion, Glacial Fortress, Raffine's Tower,
  Spara's HQ, Drown in Dreams, Sphinx's Revelation, Cyclonic Rift) -> Braid of Fire dir; C Confusion main; D Confusion sideboard (reachability first);
  E Esper curses and Supreme Verdict, Cruel Reality; F RCI counters (Rewind, Unwind, Perplex, Arcane Denial, Exclude, Snap, Evacuation); G RCI spells (Cunning Wish,
  Mystical Teachings, Whir, Waterlogged Teachings, Sprout Swarm, Curtains' Call, Frantic Search, Veil of Summer).
  Next after research: Scryfall check (logs/control-decks/scryfall_check.py), update draft-index.json, then cast-order and discard drafts for the 4 decks,
  then add to the integration plan (packages), then write-ahead.
- OTHER AGENTS IN FLIGHT:
  - premerge successor (wip/ctl-premerge e869c4072+; lane builds; PG5; picks wip/ctl-nogreedy). Handoff: premerge-compile-handoff-2.md.
  - nogreedy part 2 (wip/ctl-nogreedy; new pin field; gates to prices; Jaya/Terror). Handoff: nogreedy-handoff-2.md.
  - W3 pre-merge (wip/w3-premerge off e869c4072; .claude/worktrees/w3-premerge; text-level picks of the 9 reviewed W3 branches). Notes: w3-premerge-notes.md.
  - W1-1 agent #4 (wip/ctl-w1; FIRST: Windows-only CI red at 3174e7653, run 51710426048: Zagoth cycle + Fluctuator found; then handoff-4 items).
    Its fix must be cherry-picked into wip/ctl-premerge.
  - fix-4 (wip/duel-sweep2-fix4 in the duel-sweep2-fix3 worktree; WIP committed, lane build running; handoff logs/duel/sweep2-fix4-handoff.md). A successor runs the tests.
  - sweep-2 fix-b successor (wip/duel-sweep2-fix-b in the duel-sweep2-fix worktree; EE N1/N2 plus displays; burst s2fixb2).
- Census chain a7036f467 queued on the box locks behind burst s2fixb2 (chain.log; waiter wait_chain.sh). After the census: the K A/B resumes automatically.
- Landing set for duel (after the census): stack a7036f467 + fix-b commits + fix-4 commits, then smoke, push queue, viewer restart, review links.
- CI: notification only (build/scratch/ci_notify.sh). Never wait.

## 2026-12-25 07:45 UTC — PRE-COMPACT #2
- Batch 5 research DONE: 46 drafts. The Scryfall check is clean (2 wording-only); draft-index.json is now 220 entries; backup branch backup/control-decks-research-20261224 at 9b90edf52.
  Plan addendum: docs/design/control-decks-integration-plan-batch5.md (6e9f38f3b). New packages P21-P27, W3-X/W3-CC/W3-ZN, E34-E57, Q-B5-1..16.
  Cast-order and discard drafts for the 4 decks are committed (dca2e2ebb).
- Write-ahead running (no builds), both off e869c4072:
  - P26 curse triggers: wip/ctl-p26, .claude/worktrees/ctl-p26, handoff logs/control-decks/p26-handoff.md;
  - W1-6 Braid resolvers: wip/ctl-w1-6, .claude/worktrees/ctl-w1-6, handoff logs/control-decks/w1-6-handoff.md.
- W3 pre-merge DONE: wip/w3-premerge a665f3ca2 (57 commits on e869c4072, unbuilt). Notes in logs/control-decks/w3-premerge-notes.md.
  Its 92e16ff09 (audit_viewer_decisions.py parse fix) was sent to the premerge successor to pick.
- nogreedy part 2 DONE: aa61295a2, b72ba4e2e, a3daa12e5 on wip/ctl-nogreedy. Goldfish moves: Beasts Harbinger >27, DotH >128, 2+ destroy triggers, Monument.
  Open: the wider cleanup-discard no-greedy gap (every shed is the ranked default except TH; may be covered by the USER discard-bucket rulings), and Gargaroth's attack_choose_mode cap 27.
- W1-1 agent #4: the Windows CI red is a TEST dangling-Plan* bug (5 sites, uncommitted in control-w0, being proven in the lane). The fix is also owed to wip/ctl-premerge.
- Sweep-2 fix-b successor: handing off (logs/duel/sweep2-fixb-handoff.md); burst s2fixb2 build=0 test=0; s2fixb3 queued.
- fix-4: WIP committed on wip/duel-sweep2-fix4; lane build; handoff logs/duel/sweep2-fix4-handoff.md. A successor is needed to run the tests.
- Census chain a7036f467: the gate (Release build) is running under the locks since ~07:22. Then PGO, then the census (~7.5 h), then the K resume. Waiter wait_chain.sh re-armed.
- Running agents: premerge successor (lane builds), W1-1 #4, fix-b successor (finishing), fix-4 (finishing), P26, W1-6.

## 2026-12-25 08:40 UTC — ONE COMBINED BRANCH + batch-5 write-ahead fan-out
USER (after the compact): "It would be nice to get them all in one branch at some point."
- **Integration branch:** `wip/ctl-integrated` (worktree `.claude/worktrees/ctl-integrated`, base `wip/w3-premerge` a665f3ca2 = premerge + W3). Brief: `logs/control-decks/integration-brief.md`.
  - Phase A picks: nogreedy (8 commits), duel stage-3 stack (12), fix-b 84a8a6ab7, fix-4 (6), P26 (5).
  - Phase B: lane build + units.
  - Phase C: replays as the work below lands.
  - Integrator agent running; its handoff will be `logs/control-decks/integration-handoff.md`.
- **Batch-5 write-ahead** (all off e869c4072, uncompiled, brief `logs/control-decks/b5-write-ahead-brief.md`), one worktree `.claude/worktrees/ctl-<pkg>` and branch `wip/ctl-<pkg>` each:
  - W0-5 (8 data cards);
  - W1-7 (Confusion creatures);
  - W1-8 (Confusion sideboard artifacts);
  - W1-9 (RCI tutors/reducers/loop + W1-10 Perplex);
  - P21 (Braid own-upkeep plan);
  - P22 (untap on resolve + W1-10 C2);
  - P23 (overload / mass bounce);
  - P24 (uncounterable predicate + Veil, + P25 Arcane Denial);
  - P27 (exchange core).

  W1-6 is still running from before; P26 is DONE (wip/ctl-p26 d55f87de9).
  Second wave, later: W3-CC (needs P27), W3-X (needs W1-6/W1-9), W3-ZN (needs W1-8), all off the integrated tip.
- **Duel fix successors:**
  - fix-4 successor: waiting on lane build 830849. Windows CI shows 1 unit failure, Duel Q9 (c) (Vial lord + Image pin); the fix is drafted.
  - fix-b successor: waiting on burst s2fixb3; then the display commit, then Hexcatcher. Hypothesis 2 is a possible real-play bug: the search's Hexcatcher model applied on the real state.
- **Premerge successor:** scope narrowed to its build + units + PG5 (the integrator owns nogreedy).
  **W1-1 #4:** commits the dangling-Plan* test fix standalone on wip/ctl-w1.
  W1-1 duel probes were killed at the 12 GB RSS cap (ProbeUW seat A vs EE / Stompy): a second memory blowup, owed (logs/control-decks/w1-1-handoff-4.md).
- **Census chain:** gate build still running at 08:00 (the 10-job build competes with a full lane); PGO and census follow.

## 2026-12-25 ~09:30 UTC — PRE-COMPACT #3
**Combined branch** `wip/ctl-integrated` 0330ec589, pushed (handoff `logs/control-decks/integration-handoff.md`, notes `integration-notes.md`).
- Contents: premerge + W3 + nogreedy 8 + duel stack 11/12 + fix-b 84a8a6ab7 + fix-4 5/6 + P26 5 + 3 integration commits.
- ab271382b and ec1410249 were skipped, because W1-4 E3/E3b already pins the Image the same way.
- Build 1: lane PID 926726, log `build/scratch/ctl-integrated/build1.log` (ends `EXIT <n>`).
- Integrator #2 is running (compile fixes, units, Phase C batch W1-1 fix / premerge fixes / W0-5 / W1-6 / P23 / P24). Its next handoff: `integration-handoff-2.md`.
- Owed: merge the in-process vs split after-blockers window (W3-OFF `active_combat_split` gap counter).

**Batch-5 write-ahead status** (all off e869c4072, uncompiled, handoffs `logs/control-decks/<pkg>-handoff.md`):

| Package | Status | Branch / commits |
|---|---|---|
| W0-5 | DONE | `wip/ctl-w0-5` (3; incl. the Karn sideboard-deal fix 3c8c5ec26) |
| W1-6 | DONE | `wip/ctl-w1-6` 6d0a38d00 (13) |
| P23 | DONE | `wip/ctl-p23` (6) |
| P24 | DONE | `wip/ctl-p24` (25f99a44a, c6f30ad4b, b00033126) |
| P22 + C2 | DONE | `wip/ctl-p22` (0a8630867, c0b14a186) |
| P25 | agent running | on `wip/ctl-p24` |
| P21 | successor running | commit 5 = searched window, commit 6 = priced wave 2 OFF, age-counter fold |
| W1-7 | successor running | Henge rest, E36, Powerstone, Leveler |
| W1-8 | running | — |
| W1-9 + Perplex | running | — |
| P27 | running | — |

- Not yet sent to integrator #2: P22. Send it with the next batch.
- Second wave, still to launch: W3-CC (needs P27), W3-X (needs W1-6 + W1-9), W3-ZN (needs W1-8), off the integrated tip.

**Duel fixes**
- fix-4 successor: narrowed to findings 1/2/3/7 compile + tests; its Q9(c) failure is moot (the commit was skipped on integrated).
- fix-b successor: waits on burst s2fixb3, then the display commit, then Hexcatcher hypothesis 2 (possible real-play bug).

**Other**
- Premerge successor: build + units + PG5 only.
- W1-1 #4: standalone dangling-Plan* commit on wip/ctl-w1. W1-1 probes OOM at 12 GB (ProbeUW seat A): owed.
- Census chain: gate rc=0 08:11; PGO build running since ~08:12; then the 600-job census (~7.5 h); then the K resume. Waiter wait_chain.sh.
- Waiters: ci_notify (wip/ctl-premerge, wip/duel-stage3-stack); wait_any_pid (lane jobs); claude-watch.sh 6600; wait_marker LAUNCH3.DONE.

**New USER questions this window (defaults taken)**
- Karn sideboard = toolbox (W0-5).
- W1-6: Drown X choices, the opponent-Drown X restriction via MTG_UNPRUNED(XSpell), Comet Storm face-only, Impulse bottom order, Expansion rider limits.
- P21: Q-B5-3 option (c), the Braid playout order, the viewer Braid prompt.
- P23: delve counts as a reader for the no-target overload fold.
- P22: searched untap set; viewer chooser deferred; the Watery Grave cut not built.

## 2026-12-25 ~10:15 UTC — PRE-COMPACT #4 (updates #3)

### Batch-5 packages
- **DONE and sent to integrator #2:** W0-5, W1-6, P23, P24+P25, P22, W1-8, P27, P21.
  - P24+P25: P25 tip 2b27a3910 on `wip/ctl-p24`.
  - P27: 121a46159.
  - P21: 1816351e6. Wave 2 `MTG_UPKEEP_WINDOW_WAVE2` OFF; the age-counter fold ON (proved).
- **Still writing:**
  - W1-7: the same agent, last item = the Leveler attack trigger. Tip 8d33a9ebc. E36 is P27's 5b17c7528.
  - W1-9 successor: the Sprout loop, Perplex, E38.
- **OWED before landing:** P27's land-drop exchange target is a default pick, i.e. an in-window greedy (integrator told; fix after compile or assign).

### Combined branch
- Windows CI on 0330ec589: compile error at `OffTurnResponses.inc:818` (a lambda taking `vector<Card>` is passed a Library). Hint sent to integrator #2.
- Second wave, now unblocked:
  - W3-CC (P27 done);
  - W3-ZN (W1-8 done);
  - W3-X needs W1-9.
  - Launch them off the integrated tip once it compiles.

### New USER questions (defaults taken)
- P27: the passive goldfish opponent's exchange pick (adversarial); Confusion duel-only; the two-Confusion "another player" reading.
- W1-7: adopt the Confusion draft cast order (Henge after creatures), recommended.
- W1-9: Whir ranked with the reducers in the RCI cast order; Q-B5-13 Curtains' Call own target only vs 1 opposing creature.
- W1-8: the Relic self-target and Stone Brain goldfish prunes, OFF / not built.
- P25: `MTG_UPKEEP_MAY_DRAW_MAX_ONLY`, OFF.
- P21: the Braid playout order (full list needed); the viewer Braid prompt.

### CI
- Premerge red = the known dangling-Plan* bug + PG5 + gi1106.
- Duel stack a7036f467 green.

## 2026-12-25 09:20 UTC — census chain unblocked (lock race)
- At the 08:11 gate release, a K A/B resume queued by burst s2fixb2 (07:22) won both box locks ahead of the chain's PGO
  build; the census sat behind it for ~1 h. Fix: `build/scratch/duel/int/kab/kab_resume12.sh` now holds at the top while
  the census chain (pid 795794) runs and CHAIN.DONE is absent (backup .bak-prehold); mtg.kab paused (rc=143, marker
  renamed batch.DONE.paused-census). Burst s2fixb3 (fix-b) took the locks next, then the PGO build, then the census.
  Any burst's resume_k now queues a K A/B that waits for the chain.

## 2026-12-25 ~11:40 UTC — PRE-COMPACT #5
- **Census** (chain.sh pid 795794, head a7036f467): gate OK 08:11, PGO OK 10:23, census batch running since ~10:24 at
  24/24 workers (~7.5 h). K A/B resume HELD until CHAIN.DONE (kab_resume12.sh hold; backup .bak-prehold). Waiter
  wait_chain.sh re-armed. On completion: report base vs MTG_DUEL_ATTACK_HOLD vs MTG_DUEL_DEATH_RANK to the USER.
- **Combined branch wip/ctl-integrated f529b3eb5** (pushed) = Phase A + all batch-5 packages (W0-5, W1-6, P21, P22,
  P23, P24+P25, P27, W1-8, W1-7 13/15 [bd91f995c+35d40103a cancel], W1-9 11/11 incl. Perplex port a68e9a7a2, E38),
  fix-b display 89e6f12da, P25 completeness fix b3c6c5f2f, land-exchange axis 83fa5ace2 + fixes 9b90a6aad, W1-1 CI
  test fix d411de45d (3b5bd25ba), compile fixes 6b1a2b769 + f529b3eb5 (syntax-only pass over 75 TUs). Plan measured 912.
  Build 2 = lane PID 1052362, log build/scratch/ctl-integrated/build2.log. ctl-int-c has 58d3edd38 (P24 E42 routing).
- **Agents running:** integrator #5 (build 2 -> units/attribution incl. PG5 -> duel probes; handoff file
  integration-handoff-5.md); P27-X write-ahead (wip/ctl-p27x off f529b3eb5: searched exchange for every non-cast,
  non-land-drop entry route; handoff p27x-handoff.md); W1-1 #5 (E7 mode-2 smoke scenario failures
  fluctuator_drawn_land_{after,casts}_stinger, then lazy instance fan; handoff w1-1-handoff-6.md); fix-b successor
  (Hexcatcher real-state fix building; 4d Wave-counter display VERIFIED; then EE N3, Merfolk G1-F3; handoff
  logs/duel/sweep2-fixb-handoff.md).
- **Done this window:** W1-7 (210c43a14) and W1-9 (ad12280a6) write-ahead finished; fix-4 done (cc4bedb92 compiles,
  5038/5039, only Q9(c) from superseded finding 4; smoke owed); W1-1 Windows CI cause = test use-after-free (reproduced
  with jemalloc junk:free; fixed 3b5bd25ba). CI green: wip/duel-sweep2-fix-b 04802be74.
- **Second wave** (W3-CC, W3-ZN, W3-X write-ahead) launches once the integrated tip compiles + units are attributed.
- **New USER questions (W1-9 defaults, proceeding meanwhile):** Whir ranked with reducers in RCI's cast order
  (recommended); Sprout loop always last vs a cast-order entry; Perplex playable in goldfish; Curtains' Call may hit
  own creature vs a lone opposing creature; loop option at max count capped 250; E38 transmute-only.
- Timer: cron e6489345 (2-hourly, session-only; replaced obsolete 1b2d44cc). Waiters: wait_chain, claude-watch,
  ci_notify (wip/ctl-w1, fix4, ctl-integrated).

## 2026-12-25 17:40 UTC: final stage-3 census DONE
- Census (a7036f467, 600 jobs: base + MTG_DUEL_ATTACK_HOLD + MTG_DUEL_DEATH_RANK, both sides flagged): first launch
  hit the 20 GB RSS cap at 314/600 (24 threads, EE games 8-11 GB each; the chain mis-read it as done, ran verify,
  resumed K). Resumed by stage3_stack/census_resume.sh at 16 threads / 26 GB cap: rc=0 17:34. Base-only verify
  (verify_base/, filtered batch.err + rc=0 batch.DONE): PASS (`verify_base.out`). The chain's own verify FAILs only
  because it read the old rc=137 batch.DONE and counts the AH/DR jobs as unexpected (verify is base-only by design).
- Arms (arms.py): AH 9/200 flips, per-deck +-1, CPU 1.17x; DR 2/200 flips, CPU 1.00x. Both neutral -> USER Qs D-6/D-7
  in control-decks-user-questions.md.
- Base matrix (row wins of 20): EE 1 Stompy / 6 Merfolk / 11 Cyclone / 1 MBurn (EE 19/80 total). Root-cause agent
  launched (Opus, wip/ee-census-losses, output logs/duel/ee-census-losses.md).
- K A/B resumed 17:34 (424/600, 12 threads). Horizon stage 2 resume #3 queued behind it (run_hz_resume3.sh, 16 t,
  26 GB, marker hz/hz3.DONE). Terastodon r6 A/B and MTG_NCK_VALUE_TIE A/B still need a requeue.

## PRE-COMPACT #6 (2026-12-25 20:15 UTC)
**Combined branch:** wip/ctl-integrated = wip/ctl-int-c = 3c238f13e (pushed): f529b3eb5 + E42 58d3edd38 + all 6 P27-X
commits (gap 1 1953f6303, gap 2 17a6b82d5) + 15 attribution fixes for the 31 Windows CI failures (code fixes 9285a698d
land-Aura prepay, eac315cda Hydra ward audit, 333174a7c improvise). Full-core burst build (burst_ctlint3, 18:14-19:06)
build=0; units 5842/5837, 5 failing: test_ctl_p27:292/294, test_ctl_p27x:175, test_ctl_w1_2:352 (PG5),
test_ctl_w1_9:934 (Saprolings rollout 23 vs executor 22), test_duel_sweep2_fix4:236/241.
- **Integrator #6** (Opus, launched 19:10): attribute/fix those 5 on ctl-int-c, confirm Plan 936 / GameState 2256,
  probe.sh 40 duel games, audit_viewer_decisions.py, then write the smoke command (PARENT runs smoke under the locks).
  It has a lane job b4_chain.sh ctlint4. Handoff will be logs/control-decks/integration-handoff-6.md.
- Out-of-scope findings: W1-10 x P24 RemandXResolves vs Perplex discard twin; W1-4 E3b duplicate rank-0 branch.
- CI notifier armed on wip/ctl-integrated (3c238f13e). wip/ctl-w1 3b5bd25ba GREEN. fix-4 branch: only the known Q9(c).

**Second wave (write-ahead off 3c238f13e, uncompiled, syntax passes queued in the lane):**
- W3-CC (Opus, ~100K): 323e575f5 on wip/w3-cc; handoff logs/control-decks/w3-cc-handoff.md; waits on
  build/scratch/w3-cc/pass1/DONE itself. USER Q: chooser scores swaps with DefenderLeaf (default keep).
- W3-ZN: HANDED OFF at 316K: 280f758c6 on wip/w3-zn; handoff logs/control-decks/w3-zn-handoff.md; syntax pass PID
  1215749 -> build/scratch/w3-zn/out1/DONE (parent waiter ba1hgado3) -> launch a W3-ZN successor to fix its errors.
  Finding: the plan's graveyard.clear() diagnosis was wrong; the gap was ZoneReadsOf=0. USER Q-B5-6: Stone Brain names
  from the opponent's decklist (default) vs only seen cards.
- W3-X (Opus, ~177K): wip/w3-x; waiting on its syntax pass; handoff will be logs/control-decks/w3-x-handoff.md.
- P27-X DONE (316K, not resumed); remaining small gaps in logs/control-decks/p27x-handoff.md -> fresh agent later.

**Duel:**
- Census DONE (see 17:40 entry): D-6 ATTACK_HOLD / D-7 DEATH_RANK neutral -> USER Qs in control-decks-user-questions.md.
- EE root-cause agent (Opus, ~163K): report cd91172c4 on wip/ee-census-losses (logs/duel/ee-census-losses.md):
  Stompy 16 structural / 3 defect; MBurn 19/0; Merfolk 8/3/3 grey. Defects D1 Wave response to its own bounce, D2
  WaveLoopNeed ignores Opalescence in hand, D3 Grove over Opalescence, D4 Wave not cast facing lethal (Hoof public mark
  dropped on draw, HandEntry NotePublicEntry), D5 Heath->Forest fetch, D7 Hexcatcher tax via fetch. Fixes F1-F8 written.
  Its replays (lane, build/scratch/eecl/r1) pending; it wakes on them. NEXT: launch an EE fix agent for F1-F4.
- fix-b successor (~229K): Hexcatcher real-state fix build+focused tests queued in the lane; will hand off after
  (logs/duel/sweep2-fixb-handoff.md); then a successor for EE N3 / Merfolk G1-F3.
- W1-1 #5 (~115K): E7 validation (e7fix/val.sh) running; lazy-fan verifier fix rebuild queued; mode-2 fluct scenario
  cause = one seed per plan section + chain width.

**Big jobs (both locks):** K A/B running 12 t (429/600; waiter bp2tf5oq8; hold in kab_resume12.sh now keys on
stage3_stack/CENSUS2.DONE, which exists). Horizon stage 2 resume #3 (run_hz_resume3.sh, 16 t, 26 GB, hz/hz3.DONE)
queued behind it by burst3_chain.sh. Still to requeue: Terastodon r6 A/B, MTG_NCK_VALUE_TIE A/B.
**Waiters:** claude-watch bgt0scg1l; K bp2tf5oq8; W3-ZN syntax ba1hgado3; CI bysg304l3. Cron e6489345 (2-hourly).
**Next:** integrator #6 result -> smoke under locks -> push queue to feature/control-mode (batched) -> viewer restart
from primary + curated review links; W3-ZN successor; EE F1-F4 fix agent; P27-X gap agent; integrate W3 wave + W1-1.

## 2026-12-25 23:00 UTC: burst4, W3 syntax passes, EE fix agent

- **burst4** (`build/scratch/ctl-integrated/burst4.sh`, marker `burst4.DONE`): the lane was saturated, so the
  integration critical path runs as one full-core burst with the K A/B paused (447/600) and the horizon resume #3
  relaunched after K. Queued lane copies were killed (agents told).
  - W3 syntax passes in 36 s: W3-ZN 0 failed, W3-CC 0 failed, W3-X 1 failed (test helper name clash, fixed 30088b93c,
    re-check passed in syn2).
  - Integrator #6's b4 chain at af0d607cb: build rc=0; units 5841/5842 (only test_ctl_w1_9.cpp:942 Saprolings).
  - Probe (40 games, 6 threads) running. FLAG: CEN__Stompy__Cyclone__00 gi=7050 ran >1.5 h vs 444 s in the census
    (>=12x, Cyclone side); sent to integrator #6 to root-cause.
- **Second wave all syntax-clean:** wip/w3-cc 323e575f5, wip/w3-zn 280f758c6, wip/w3-x 30088b93c. W3-ZN agent handed
  off (321K); its remaining items (Stone Brain decklist-names test, first compile, LDF tests, E43 duel A/B) fold into
  the next integrator, which merges W3-CC / W3-ZN / W3-X / W1-1 onto the combined branch after #6 lands. W3-X's two new
  restrictions (combat convoke bodies, Frantic-after-cast) must ship OFF behind EnvOn (questions doc R-8).
- **EE root-cause final** (wip/ee-census-losses 95b6c1718): 43 structural, 5 defect-decisive, 4 grey of 52 losses;
  ceiling about Stompy 3/20, Merfolk 9/20. **EE fix agent** launched for F1/F3/F2/F9/F4/F4b on `wip/ee-fix` off
  af0d607cb (worktree `.claude/worktrees/ee-fix`; first build via burst_build_v2 tag eefix1); it writes the held-out
  A/B manifest under `build/scratch/ee-fix/ab/` for the parent to run.
- **Fix-b successor** at 247K: hands off to `logs/duel/sweep2-fixb-handoff.md` after its N3 build + Hexcatcher repro.
- Waiters: burst4 bovrwebze, K bxm1ajuar, CI bstrplwws, watch bi2b0yg8v. Cron b48c240f (session-only).

## 2026-12-25 23:20 UTC: integrator #6 handed off; Cyclone slowdown blocks landing

- Integrator #6 handed off (305K): `logs/control-decks/integration-handoff-6.md`. 4 of 5 unit failures fixed (PG5 code
  fix at the second equip-host fold site; three stale tests). Open: w1_9:942 Sprout loop rollout 24 vs executor 23.
- **Probe of af0d607cb (25/40 games, then stopped by the parent):** every Cyclone game 2-14x the census time (worst
  Stompy__Cyclone__00 444 s -> 6098 s, one turn-3 decision Brainstorm+Ponder at 20 ms budget); non-Cyclone 0.4-1.3x.
  Stopped because the probe must re-run on the fixed tip anyway.
- **Integrator #7** launched on both blockers in `.claude/worktrees/ctl-integrated` (handoff will be
  integration-handoff-7.md). After it: parent re-runs probe + smoke under the locks, then the push-queue landing.
- burst4 DONE (K resumed 23:14). **burst5b** (`build/scratch/ee-fix/burst5b.sh`) builds wip/ee-fix as burst tag eefix1
  after burst4; the horizon resume #3 is PARKED until integration settles (requeue with Terastodon r6 / NCK A/Bs).
- EE fix agent handed off at 349K (`.claude/worktrees/ee-fix/logs/duel/ee-fix-handoff.md`, wip/ee-fix 5fd26a882);
  successor launches when burst_eefix1.DONE lands (its build PID in the handoff is stale: burst5b replaced it).
- New USER question D-8 (Apex Altisaur viewer classification).

## PRE-COMPACT #7 (2026-12-26 01:27 UTC)

**Landing blockers (combined branch wip/ctl-integrated af0d607cb; units 5841/5842):**
- **Cyclone duel slowdown:** every Cyclone game 2-14x the census time (probe_ctlint4, 25/40 then stopped); worst
  Stompy__Cyclone__00 gi 7050 444 s -> 6098 s, one turn-3 Brainstorm+Ponder decision at 20 ms budget.
- **test_ctl_w1_9.cpp:942:** Sprout loop rollout 24 vs executor 23 with Whir.
- **Integrator #7** (agent, Opus) owns both in `.claude/worktrees/ctl-integrated`; builds as burst tags i7*
  (i7diag, i7w19 built). Handoff will be `logs/control-decks/integration-handoff-7.md`.
- After it: parent re-runs the 40-game probe (`build/scratch/ctl-integrated/probe_burst.sh <tag>`) + smoke
  (command in integration-handoff-6.md) under both locks, then the push-queue landing, CI notification, viewer E2E,
  check_references_safe.py, viewer restart from the primary checkout, curated review links, play-vs-deck x5.

**Agents in flight:**
- **EE fix successor** (wip/ee-fix 5ef3d84aa+): eefix2 built, test rc=1 (being compared); added print-only
  `MTG_DUEL_LA_TRACE`; burst eefix3 queued; base/tip replays in the lane (`build/scratch/ee-fix/rep/`); F4 verdict pending;
  A/B manifest in `build/scratch/ee-fix/ab/` for the parent to run. F2 OFF (`MTG_DUEL_WAVE_RESERVE_AHEAD`), F4b ON
  (`MTG_EE_LETHAL_WAVE_FIRST`, USER may rule it cast-order).
- **Fix-b #3** (wip/duel-sweep2-fix-b 9b0496a4e+): full test 9b0496a4e done; G1-F3 built (s2fixb4 build=0 test=0); digest
  before/after runs, then push. The Hexcatcher real-window fix a480cab10 changes duel play -> needs a duel A/B.
- **W1-1** (wip/ctl-w1): lazy instance fan 09b62314a (verifier 0 MISMATCH / 86M) + E7 seed re-solve 8a980f128 pushed.
  Now root-causing E7 mode-2's Fluctuator cost (d3 3.46 -> 4.26; 28 worse / 0 better / 22 same): hypothesis = E7
  collapses dig-world siblings + nested breakpoint continuations take canon fronts (one non-canon per apply), so
  multi-cycle turns are invisible; paired replays queued. Also found: that nested-canon-front limit makes a b0 line
  unfindable (completeness defect). X-9 recommendation ON HOLD until this lands.
- Done/handed off: integrator #6 (handoff-6), W3-ZN (321K), W3-CC (syntax clean), W3-X (syntax clean, 30088b93c),
  EE root-cause (95b6c1718), EE fix #1 (349K), fix-b #2 (265K).

**Next integrator after #7:** merge W3-CC 323e575f5, W3-ZN 280f758c6 (+ Stone Brain decklist-names test), W3-X
30088b93c (its two restrictions must ship OFF via EnvOn: combat convoke bodies, Frantic-after-cast), W1-1 (09b62314a,
8a980f128), fix-b, ee-fix onto the combined branch; each play change gets its duel A/B (E43, E44, Hexcatcher, EE).

**Box:** bursts serialize on both box locks via `build/scratch/duel/stage3_stack/burst_build_v2.sh`; K launcher
`build/scratch/duel/int/kab/kab_resume12.sh` now holds while any burst is queued and is a singleton (backup
.bak-2340). K A/B 447/600, held behind bursts. Horizon resume #3 PARKED (requeue later with Terastodon r6 + NCK A/Bs).
Lane 4 slots, busy. Waiters: K b45dbeev8, CI br44i4jtp, watch blz4mfntk (`logs/duel/claude-watch2.sh`, parent-only
markers). Cron 853277d7 (session-only).

**Open USER questions:** D-6, D-7, D-8 (Apex Altisaur viewer class), Q-B5-6, W3-CC Q1, X-9 (on hold), X-1, X-2, X-3;
EE F2/F4b defaults; full list in control-decks-user-questions.md.

## USER rulings 2026-12-26 ~01:40 UTC
- D-8 Apex Altisaur: "Yes, it is like a target decision." -> classify both fight params as target (next integrator).
- EE F4b (Wave-first plan order when lethal threatened): "That seems okay to me, since plans that defend against attack
  are highly likely to be the best in that situation. This does seem like a plan ordering problem so it is fine to
  reorder heuristically." -> stays ON.
- EE F2 (Wave reserve counts Opalescence in hand; OFF): "I think it should be fine to just measure." -> arm C of the EE A/B.
- USER asked for more detail on D-6, D-7, Q-B5-6, W3-CC Q1, X-1/X-2/X-3 (given in chat).
- D-6 ATTACK_HOLD: "I think we want a search for this pretty much regardless. Then the question is just how much we prune
  this. Obviously attacking in all situations with all creatures is a terrible idea in 1v1, but there likely are a number
  of cases where we can determine "just attack" or "just hold" is the right move and we should prune those."
  -> default ON + prune-design agent on wip/duel-ahprune (worktree .claude/worktrees/duel-ahprune).
- D-7 DEATH_RANK: "Yes, staying on seems to make sense here. We should try to survive as long as possible. Though I would
  look at why this made things worse in a game." -> ON + root-cause the two DR flips (MBurnvMerfolk#09 MBurn lost;
  CyclonevMerfolk#05 Merfolk lost) on wip/duel-deathrank.
- Q-B5-6 Stone Brain: "Yes, it is allowed to use both the decklist and cards it has seen due to reveals, cards returned to
  hand or library etc." -> decklist menu, known-location cards may order it (next integrator, with W3-ZN).
- W3-CC Q1 / valuation: "We should at some point get an idea of how much each thing is valued by your deck. This is also
  important for ordering targets so it is worth the effort from that perspective. The harder part is evaluating its worth
  to our current deck. We may need to allow for searching cases that are truly borderline in this way. i.e. Say creature
  A is bigger, but creature B has an ability that could help us we need to be a bit cautious to just pick A."
  -> design agent: per-deck permanent valuation (owner's value + value to us), borderline candidates searched.
- USER: "Because swap value = Benefit from the opponent losing it + Benefit from us having it."
- USER: "The first is easier to quantify for each deck and we should do so at some point. The latter is trickier and where we might want to rely on search more heavily."
- X-1 main 2: "For searched main 2 actually in 1v1 you kind of want to cast only stuff in the first main when it actually
  impacts combat. That is what makes this a little tricky and unfortunately needs significant tweaks. The reason is that
  you want to force the opponent to decide how to handle your combat before giving them any other information. If we can
  do this in a way that doesn't mess up the goldfish play that would be ideal, but it may be better to have them both
  play this way at the end. This is basically an extension of my cast as late as possible rule."
  -> agent on wip/duel-m2-alap (duel searched main 2 for every side + the ALAP main-1 prune lever).

## 2026-12-26 ~02:30 UTC: census b_flags defect
- The stage3_stack census manifest (build/scratch/duel/stage3_stack/manifest.json) put "b_flags" at the job TOP level for
  all 400 __AH/__DR jobs; BatchRunner reads it only inside "duel" (src/runner/BatchRunner.cpp ~1396), so side B played
  defaults. The D-6/D-7 census numbers = "seat A flagged vs base opponent". Scan of build/scratch manifests: no other
  manifest affected. OWED (next integrator): BatchRunner rejects a top-level a_flags/b_flags (throw).
- New agents: ahprune successor (wip/duel-ahprune; A/B 1,000 jobs ~186 CPU-h when ready), deathrank (wip/duel-deathrank;
  real candidate = CEN__MBurn__Merfolk__09 only), valuation design (wip/duel-valuation), main-2 + ALAP (wip/duel-m2-alap).
- Fix-b #3 DONE: wip/duel-sweep2-fix-b tip f3bff3ba6 (G1-F3 Wave-left display line; 9b0496a4e full test 5032/5032;
  s2fixb4 5034/5034; EE v Merfolk d00 digests identical both routes). For the next integrator. OWED: duel A/B for
  a480cab10 (Hexcatcher real-window fix, moves duel play). Optional follow-ups: ENTER/cast response windows when a plan
  is applied straight to the real state; stale opponent P/T in the human's real state after a lord leaves.
- W1-1: Fluctuator mode-2 loss = E7 models one cycle per chain (no multi-cycle kill visible): games 7/4/21 T3->T6,
  T3->T5, T4->T6. Mode 3 (keep the in-turn dig loop for Fluctuator/Auras/Dragons) building. CI green 8a980f128.
- W1-1 #5 handed off (logs/control-decks/w1-1-handoff-6.md; wip/ctl-w1 09b62314a lazy fan, 8a980f128 E7 seed re-solve,
  8f74b1deb mode 3 + X-9 write-up in generic-dig-gate.md). X-9 options to the USER: (a) mode 2 (Fluct ~0.7-0.8 t slower),
  (b) mode 3 (GT recovered on Fluct/Auras/Dragons via the provider dig loop per the USER's 10-14 ruling), (c) mode 2 +
  searched seed-chain node (also fixes the b0 completeness defect, item A). W1-1 #6 launched on item A / option (c).
- X-2: USER: control decks stay duel-only (not goldfished); no goldfish reference probe for now; PRIORITY = get 1v1 review
  ready (land the combined branch, viewer, play-vs-deck) so the USER can play 1v1 references. Corrections: AD can lock by
  turning the opponent's permanents into artifacts; Humility can win attacking with lands.
- X-3: USER: build the duel census tier: detect a change in how the deck played (digest on fixed seeds), then judge it by
  playing new vs old on consistent seeds, triaging win->loss regressions by root cause; asking the USER must be "very
  very rare". -> agent on wip/duel-census-tier.

## PRE-COMPACT #8 (2026-12-26 ~04:15 UTC)
**USER rulings this window (verbatim in sections above / questions doc):** D-8 target; EE F4b ON; EE F2 measure (arm C);
D-6 attack-hold search ON + prune design; D-7 death-rank ON + root-cause the regression; Q-B5-6 decklist + seen cards;
valuation (owner loss quantified per deck, our gain via search, borderline searched; swap value = opp loss + our gain);
X-1 duel main 2 = main 1 only for combat-impacting casts (ALAP extension), goldfish unchanged for now; X-2 control decks
duel-only, PRIORITY = 1v1 review readiness; X-3 build the duel census tier (detect change, old-vs-new paired triage of
win->loss, USER input very rare). Still open: X-9 (options a/b/c, awaiting W1-1 item A number), valuation Qs 1-3
(defaults: hand tiers stay; EE pilot only; borderline = 1 race turn / different in kind), the rest of the questions doc.
**Census defect:** stage3_stack manifest b_flags top-level -> side B unflagged in AH/DR arms (only that manifest).
BatchRunner refusal is on wip/duel-m2-alap de2a601a6.
**Burst queue (build/scratch/duel/stage3_stack/burst_<tag>.DONE):** done ahprune1 (0/0), m2alap1 (build 0, test 1 ->
m2alap agent fixing); queued eefix4, i7cyc2 (integrator #7 Cyclone candidate 2), deathrank1, w1itemA; then
build/scratch/duel/ownvalue-s1/burst7.sh (owner-value goldfish tables, waits for the burst queue; marker burst7.DONE;
results -> logs/duel/ownvalue-s1). K A/B 451/600 (launcher holds while bursts queued).
**Agents:** integrator #7 (ctl-integrated, e01ddc579 W3-HOLD fix; i7cyc2); EE successor (wip/ee-fix; 2/5 tip replays,
eefix4 for the D3 trace); ahprune successor (probe in lane; A/B build/scratch/ahprune/ab ~1,000 jobs ~186 CPU-h when
ready); deathrank (wip/duel-deathrank; MBurnvMerfolk#09; deathrank1); m2alap (wip/duel-m2-alap; test fail fixing);
W1-1 #7 (wip/ctl-w1 27237512a item A; w1itemA); census-tier agent TO LAUNCH once worktree
.claude/worktrees/duel-census-tier (wip/duel-census-tier off e01ddc579) exists. Done: fix-b #3 (f3bff3ba6), valuation
design (wip/duel-valuation c0ddc9e38, handoff logs/duel/valuation-handoff.md).
**Next integrator list:** W3-CC, W3-ZN (+Stone Brain test, Q-B5-6 ordering), W3-X, W1-1 (09b62314a, 8a980f128, item A),
fix-b f3bff3ba6 (+Hexcatcher A/B owed), ee-fix, D-8 viewer classification, BatchRunner refusal, ahprune/deathrank/m2alap
when validated.
**Waiters:** K bjv4pz1eq, CI bfl5c5e8u, watch bmcis2ki7, ownvalue bbesp7mj0. Cron 853277d7.

**USER ruling X-3b (2026-12-26 ~04:15 UTC):** the census triage uses inference on EVERY behaviour-changed game, even
with no win-status change (the sample cannot prove an improvement statistically); USER 1v1 references are a later
second comparison. Relayed to the census-tier agent (a51e5b2c0d87cc56a, wip/duel-census-tier); recorded in the questions doc.

**2026-12-26 ~05:30 UTC.** Census-tier successor (wip/duel-census-tier a0d74ea4d: wire-version hello/refusal, shared
baseline dir, route-check). Burst censustier1 queued; tier run chained: build/scratch/duel/census-tier/tier_chain.sh ->
tier.DONE (runs only on build=0 test=0). Decision: real-change judge check uses the ee-fix build + lever mode (no extra
e01ddc579 burst). m2alap done building (searched duel main 2 ON, ALAP OFF; post_build checks in lane).
**NEW: preemptible big-job queue** build/scratch/bigq/bigq.sh (singleton; jobs/*.job in name order; each job one
`mtg --batch --resume` with the binary frozen as `mtg.kab`, so a burst's pause_k preempts it and it resumes; <job>.DONE
"rc=N"; log bigq.log; relaunches K when empty). Queued: 20-m2alap_ab1 (800 jobs). Add EE A/B and AH A/B as jobs when
their agents ask. Relaunch: `nohup setsid bash build/scratch/bigq/bigq.sh`.

**2026-12-26 ~08:50 UTC.**
- **Census tier:** first run KILLED by parent at 08:33 (35/200 games in 1.7 h, non-resumable, blocked bursts). Real cost
  ~120-160 CPU-h/10 deals (Release); same pairings cost 1.3-9.3x stage-3 (Stompy-Cyclone 9.3x, Merfolk 2.9x, MBurn 2.2x).
  wip/duel-census-tier 261de1c4b: `run --resume` (preemptible, mtg.kab, exit 143). Tier DEFERRED until ctl-integrated
  lands (GT would be on the old base). USER Q: tier sizing A-E (rec C two-level + E fix cost growth). Agent handed off:
  logs/duel/census-tier-handoff.md (lane markers refuse.DONE, rsm/RSM.DONE). Launch a successor after the landing.
- **Death rank:** k5 root-caused (rollout-depth mismatch across candidates, not a bug). Agent retired at 362K; handoff
  logs/duel/deathrank-handoff-2.md (parent decision: build MTG_NCK_COMMON_FIDELITY, OFF). Chain
  build/scratch/duel/deathrank2/chain_burst.sh queues burst deathrank2 after syn.DONE rc=0; then launch a successor.
  Uncommitted doc edits in the duel-deathrank worktree (successor commits them).
- **EE:** F4 root-caused + fixed (wip/ee-fix be476ce97, MTG_EE_ANSWER_LOOP ON); burst eefix5 building; successor
  abc3d27586780cc30 verifies, replays, queues the A/B as bigq jobs 22/23.
- **bigq queue:** 20-m2alap_ab1, 205-dr_ab1 (both-sides DR0 vs DR1, 400), 21-m2alap_ab2. m2alap agent stopped; handoff
  .claude/worktrees/duel-m2-alap/logs/duel/m2alap-handoff.md -> launch successor when 20-m2alap_ab1.DONE lands.
- **Owner value S1 DONE** (logs/duel/ownvalue-s1/summary.txt), reported to the USER.

**PRE-COMPACT #9 (2026-12-26 ~09:30 UTC).**
- **bigq order** (build/scratch/bigq/jobs): 20-m2alap_ab1, 205-dr_ab1, 22-ee_ab_base, 23-ee_ab_tip, 25-m2alap_ab2. bigq.sh
  pid 1514679 waits for the burst queue. Each <job>.DONE "rc=N".
- **Burst queue:** eefix5 DONE (build=0 test=1 known w1_9:942 only), then i7cen (integrator #7: stage-3 census commit
  a7036f46 built in worktree i7-census for the cost-growth comparison), then deathrank2 (pid 1625230).
- **Agents:**
  - integrator #7 acc399423c36e5b3d (~216K): Cyclone + cost growth; candidate list W3-OFF/W3-TRIG/W3-R45/W3-MODAL/srace;
    waits i7cen.
  - EE #4 abc3d27586780cc30 (~107K): replays tipF4/s09F4 in the lane; the A/B report via bigq/ee_ab_tip/report.py.
  - death-rank aceef35bda49b0d57 (~106K after context drop; CONTINUING, no successor): waits deathrank2, then builds
    MTG_NCK_COMMON_FIDELITY (OFF), reports the dr_ab1 A/B with X-3b verdicts.
  - ahprune a117e8dd145b71088 (~188K): probe done rc=0; relink2 in the lane; its A/B (~1,000 jobs) goes into bigq when it
    asks.
  - W1-1 #7 ae9c7a9f5de84d02f (~111K): item A measurement in the lane (post_meas, 2 slots).
  - m2alap: STOPPED; launch a successor from .claude/worktrees/duel-m2-alap/logs/duel/m2alap-handoff.md when
    20-m2alap_ab1.DONE lands.
  - census tier: STOPPED (resume test passed); launch a successor from logs/duel/census-tier-handoff.md after the
    combined branch lands.
- **Waiters:** K bx7gdbx8q, watch b3f00zicr, m2alap bxjg65b34, deathrank2 brqppvvq7. Cron 853277d7.
- **Open USER questions:**
  - tier sizing A-E (rec C + E);
  - X-9 (pending the item A number; mode 2 abandons 3 Fluctuator backstop games);
  - valuation Qs;
  - the rest of the questions doc.

### 10:45 UTC 12-26 — burst v3, set-2 census swap
- NEW `build/scratch/duel/stage3_stack/burst_build_v3.sh <wt> <tag> [test]`: v2 build-only (tag `<tag>.b`) under both locks, then
  mtg-test UNLOCKED on 1 core (direct, not the lane), then `burst_<tag>.DONE` in v2's format. Use it for every new burst: v2 held
  both locks through the ~10 min single-threaded test (~50 min of idle box on the 12-26 morning).
- m2alap agent (a0617f059) stopped at 223K; census fix eac8510b1 (diagnostic only). `bigq/m2alap_ab2/swap_chain.sh` builds it
  (burst m2alapcen, v3) and swaps set 2's mtg.kab (new file + mv; it is hard-linked to set 1's) only if set 2 has not started.
  Successor: fresh agent from `.claude/worktrees/duel-m2-alap/logs/duel/m2alap-handoff.md` when 20-m2alap_ab1.DONE lands.
- Watcher now `logs/duel/claude-watch3.sh` (adds bigq job DONE markers + swap_chain.DONE). K waiter not re-armed (K held by bigq).

### 12:45 UTC 12-26 — USER: "Please continue autonomously overnight."
- bigq running 20-m2alap_ab1 since 11:36 (9/800 at 12:37). Queue: 20 m2alap1 -> 205 DR A/B -> 22/23 EE A/B -> 25 m2alap2 -> 30 ahprune A/B
  (1000 jobs, NEW; agent a117e8dd finished, 195K, branch wip/duel-ahprune 13ccc5741; report = ahprune/ab_report.py on bigq/ahprune_ab).
- Every bigq job now writes "=== bigq attempt <ts>" into batch.err/out first: trace lines ([ah], [alap-cast]) print LIVE, so a
  preempted game's partial lines survive in the appended stderr; reports must keep only jobs completed within the same segment.
- The box is shared: at 12:37 top showed 98.8% busy but this container's processes summed ~12 of 24 cores (load 41) -> another
  container on the host takes ~half. Throughput projections must use the observed rate, not 20 workers.
- Burst cost: bursts are ~full rebuilds (557-639 TUs, 40-57 min) because the test PCH holds GameState.h/TurnSolver.h/
  DecisionProviders.h and most duel changes touch those. No ccache on the box. PROPOSAL for later (build-system change, shared
  branch): ccache via CMAKE_CXX_COMPILER_LAUNCHER in build.sh, and/or trimming the test PCH. Not done overnight.
- deathrank2 burst build=0 test=0 (5844/5844). m2alapcen build=0 (v3; its unlocked test was still running at 12:37).

### 14:45 UTC 12-26
- K launcher race FIXED: a kab_resume12.sh started by a burst's resume_k at 11:36 queued on the locks behind bigq and won them when
  burst deathrank3 preempted bigq at 13:02 (K ran 13:02-13:43, 451->455; deathrank3's build delayed 41 min). kab_resume12.sh now
  exits ("held: bigq has pending jobs" in kab/lock.log) while any bigq job lacks .DONE; bigq relaunches K when empty.
- Integrator #7 handed off at 301K (logs/control-decks/integration-handoff-7.md): Sprout W1-9 fixed b762b959b (harness), Cyclone
  root cause = g_blind_draw_chooser live inside search (W3-HOLD reaction walk resolves trial Brainstorm via real resolver; one nested
  search per put-back option) -> WIP fix 6cc108a42, burst i7cyc3 (v2, PID 1732057). Integrator #8 launched from the handoff:
  verify Cyclone (round-1 units ~1.16M expected), apply D-8 (both Apex fight params = target), then root-cause Merfolk/MBurn growth.
- m2alap set-2 swap CANCELLED (both sets keep the 03:16 binary; census comparable). burst m2alapcen build=0 test=0.
- deathrank3 (COMMON_FIDELITY fbc48a79c) build=0, unlocked test running. bigq 20-m2alap_ab1 preempted (rc=143) at 13:02, 15/800.
- W1-1 #7 (229K): g7/g4/g21 mode 2 = 6/5/6 at b100 (fix == off), GT 3/3/4; b0 off 5/4/6, fix-without-TT abandons all; TT build next.

### 15:50 UTC 12-26 — Cyclone fix validated; landing probe + smoke running
- Integrator #8 (af5d50652adb3ebdf): wip/ctl-integrated tip 3a65981e3 = f2e19ae78 (Cyclone fix: RevealLogPause nulls
  g_blind_draw_chooser; GameLogger.h) + 3a65981e3 (D-8 scripts-only). Units 5843/5843. Replays: Stompy-Cyclone full 4.58M units
  (census 4.71M, old probe 153.7M); Cyclone-Stompy 3.55M (census 1.76M; rest = an NC-K agreement-round path). Merfolk/MBurn
  "2.9x/2.2x" was mostly measurement (wall box-hours, PGO vs Release, different seeds): same seeds 1.10x units / 1.30x CPU;
  #8 root-causing that now. It must not rebuild the ctl-integrated worktree until 11-smoke_ctlint.DONE.
- NEW build/scratch/duel/stage3_stack/burst4.sh = DEFAULT burst: SIGSTOPs (not kills) bigq's mtg.kab and builds beside it
  (jobs capped by MemAvailable), SIGCONT after; under the locks if they are free. Trial b4trial OK (pause 11 s, resumed).
- NEW build/scratch/bigq/prio_run.sh <job>...: runs jobs AHEAD of the running bigq job by freezing it (no lost games).
  Running now: 10-probe_ctlint5 (40 games, probe_ctlint5/) then 11-smoke_ctlint (worktree test/regression.sh smoke, no
  --accept). m2alap_ab1 frozen meanwhile (pid 1777966). Log bigq/prio_run.log. Then: read probe vs census, smoke digests ->
  push-queue landing of wip/ctl-integrated onto feature/control-mode -> viewer restart from primary -> review links.
- Death-rank: done, wip/duel-deathrank a11da8abc (deathrank4 5845/5845). COMMON_FIDELITY flips CEN__MBurn__Merfolk__09 back
  (K-stage 2.9x units); its A/B = bigq job 26-dr_fid (agent dry-checking; .tmp until it passes). 205 report pending.
- X-9 numbers in control-decks-user-questions.md (mode 3 recommended); W1-1 #7 finished (handoff logs/control-decks/w1-1-handoff-8.md).

### 19:55 UTC 12-26 — landing smoke RED on goldfish; attribution agent running
- Landing probe (40 duel games) X-3b triage DONE: logs/duel/x3b-triage-ctlint5.md on wip/x3b-triage 01bc15472. No blocker.
  Branch-caused regression: Cyclone__EE__00 win->loss (W3-HOLD hold search ties pass vs cycle-now; forecast never removes our
  permanents) -> agent "holdtie" (wip/duel-holdtie, sound fix = opponent's notional turn applies its known answers). Burn bugs
  (game 17 kill claim >=3 short, game 14 plan kept after countered Bolt, game 16 double-block split) -> agent "burnbugs"
  (wip/duel-burnbugs). Both based on wip/ctl-int9.
- Smoke on ctl-integrated 60b6551bb (E7 default 0, mode-2 tests pinned): units 5843/5843; regression.sh --smoke 226 pass /
  29 FAIL, 126 searched games play-changed at same score, a few worse (hinata2hg +0.04, extraturns2hg +0.04, onedropburn2hg
  +0.04, creatureburn d3 +0.02 ...), several better (hinata d3 -0.10, niv d3/d5/2hg -0.08..-0.16). The integration (422 src
  commits since GT 60bb703b9) is NOT goldfish-identical as integrators claimed. Landing HELD. Agent "smoke-attrib"
  (wip/smoke-attrib, worktree .claude/worktrees/smoke-attrib; baseline worktree .claude/worktrees/fcm-base, burst fcmbase)
  attributes each move to commits with verdicts -> doc logs/control-decks/smoke-attribution-ctlint.md.
- Integrator #9 DONE: wip/ctl-int9 5ee326efe (rebased on 60b6551bb). land1226b/chain.sh: burst int9c (+test) then its smoke
  via prio_run (job land1226b/12-smoke_int9.job). DONE land1226b/chain.DONE.

### 20:40 UTC 12-26 — USER: review program games first (no play-vs yet); set6 served
- USER: "I would like to start by looking at games played by the program before I spend any on playing against the
  program" (rough at the start, immediate feedback; cannot see the opponent's hand when playing). The duel REPLAY
  viewer (/duel-replay) needs the play server (it saves per-step feedback under references/duel/review/replay_feedback).
- set6 = the 40 landing-probe duels (every ordered pair of EE/Stompy/Merfolk/Cyclone/MBurn x2; binary i7cyc3 =
  ctl-integrated f2e19ae78, E7 mode 2): build/scratch/duel/replays/set6_small_ctlint/ (copied traces, index --order -1,
  duel_replay_check 40/40). Viewer started from the PRIMARY checkout 20:3x UTC (node pid 1915313, port 8080,
  MDT_REFERENCE_BACKUP_DIR set, log build/scratch/viewer_20261226.log). Restart after the landing (check refs first).
- USER (verbatim): "we should be taking mulligans into account. i.e. Your opponent wouldn't keep a terrible hand and
  hence you shouldn't expect to see one if they don't mulligan way down in cards. That actually limits what hand they
  could have started with, though the library and cards drawn are generally variance. In addition we should definitely
  be keeping track of revealed cards if we aren't already." -> agent "nckeep" (wip/duel-nckeep from ctl-int9): reveal
  audit + Silvergill gap, keep-conditioned opponent-hand sampler (duel-nc.md 7.9, MTG_DUEL_NC_KEEPCOND, default OFF
  until A/B 4x-nckeep_ab), optional 7.6 missed-land factor. Revealed cards ARE tracked already (nc_known, 7.5).

### 22:00 UTC 12-26 — PRE-COMPACT: set6 agent review loop; win% objective; basics vs Burn
- USER (verbatim): "for now I'll let you use their review to guide development. I'll do my own review after we start to
  run out of problems." / "We have a fair amount of budget, so you can feel free to have agents looking through games
  for a while." -> loop: replay set -> Opus full-game reviewers (brief logs/duel/set6-review/BRIEF.md) -> merged
  shortlist -> fix agents -> new set on the fixed engine -> review again. USER review only when problems run out.
- USER (verbatim): "Yes, what we are optimizing for here is not the same as goldfishing. We should be optimizing for win%
  not win turn." -> recorded duel-horizon-and-win-probability.md 0b; agent "winprob" (wip/duel-winprob from ctl-int9):
  forecast-gap diagnosis, MTG_DUEL_WINPROB objective (mean win prob over K, win turn tie-break), develop_turns symmetric,
  A/B bigq 4x-winprob_ab.
- USER (verbatim): "Yes, against burn we should be using basics whenever possible. (as long as it doesn't mess up our
  mana)" -> a PROVIDER land-choice rule (fetch target / land drop / Myriad: basic over nonbasic vs a deck with Price of
  Progress-type punishers, unless the basic loses a needed colour). USER-agreed; OWED: implement in a fix agent (with the
  Myriad colour-need bug and the EE fetch-colour bug), A/B as a play change.
- set6 reviews: 8/10 in (EE-Merfolk, EE-Stompy, Merfolk-MBurn, Stompy-Cyclone, Cyclone-MBurn, EE-MBurn,
  Merfolk-Cyclone + pending Stompy-Merfolk, Stompy-MBurn). Themes for fix agents after merge:
  (1) win%/no-win plateau + forecast under-states development [winprob agent];
  (2) duel keep policy = goldfish keep tables (interaction = blank; Burn mulls 4-land Swiftspear/Blaze/Chain hand to 3;
      Cyclone bins Deluge; EE curve_check two_drop bins Opal+Wave+Tutor 4-landers) -> USER-owned: propose on win% basis;
  (3) plan continues after a counter (Burn AND Stompy) [burnbugs agent told: make general];
  (4) land choices: Myriad fetches Islands when red needed (LandSearchPickOrder name-order fallback), Myriad activation
      missing with Cascade Bluffs payer, EE fetch takes Forest not 2nd white, basics vs Burn (USER rule above);
  (5) Burn defers T1 land then never offered it again (defect);
  (6) haste Swiftspear cast main 2 (X-1 rule covers haste attack -> defect);
  (7) EE attacks with animated non-Wave Opalescence (Wave rule misapplied?);
  (8) fetch cracks not offered in response (Terastodon target);
  (9) viewer/log gaps: Sterling Grove activation missing, Rift Bolt suspend invisible (no step, no exile zone; does the
      opponent model see it?), double draw step for Silvergill/Seas, damage twice in life lines, response draws unlogged.
  Revealed Craterhoof not used by EE/Cyclone forecasts -> sent to nckeep agent (tracking bug vs forecast design).
- Agents live: smoke-attrib (landing blocker), burnbugs, holdtie, nckeep, winprob, 2 set6 reviewers. Idle-waiting: EE #4
  (22/23), death-rank (205/26). Chain land1226b (int9c build + smoke). Viewer pid 1915313 (primary, :8080, set6).
- Open USER Qs: EE curve_check / duel keep policy (now: win% basis proposal owed); census tier size A/B/C; X-9 mode;
  valuation borderline; ccache/test-PCH; D-1 LIFE_TIE etc. (control-decks-user-questions.md).
- set6 review 9/10: Stompy-MBurn in: Stompy keep table mulls 1-land/5-dork/Call 7, 3-land/2xWorldly/Hoof 6 to 4-5
  (decided 2 games); Burn's keep table (d1, 1 ms, 30 games/hand) mulls stock 3-landers; Searing Blaze self-target variant
  executed with opposing creatures available (drop that variant when an opposing creature target exists); block search
  ignores burn reach (chump-less at 6 life vs open red); Chandra ToD never activated in 40 traces (loyalty abilities
  missing?). Pending: Stompy-Merfolk.
- Correction: EE-Cyclone was still pending above; now IN (9/10 truly; pending Stompy-Merfolk only). EE won 3/4. NEW:
  Parallax Wave exiles EE's OWN untapped Enchantress's Presence pre-combat in all 3 EE wins (Cyclone__EE__00 seq 77 threw
  a guaranteed r6 kill; record says "a forced or single line") -> DEFECT, replay the re-solve after seq 76; Cyclone skips
  free Street Wraith cycle after LTP put Emrakul 3rd (EE__Cyclone__01 r4, same forecast gap as holdtie); O-Ring with no
  opposing target exiles own Utopia Sprawl; EE passes with Wild Growths castable (r2). USER Q (default: acceptable): the
  main-1 Wave-Opalescence loop (permanent exile vs the Wave's 4-damage attack).
- set6 review 10/10 DONE (Stompy-Merfolk: Merfolk 4/4). NEW: RULES BUG -- a defending creature pumped by a lord that dies
  in the same combat survives with lethal damage (Kumena's Speaker / Hexcatcher, Stompy__Merfolk__01 seq 48-51; also the
  "lord bug" Silvergill in Merfolk__EE g3) -> sent to burnbugs agent with game 16. Stompy attacks mana dorks into
  blockers / flash Hexcatcher; Worldly Tutor fetched Archdruid over a lethal Craterhoof (g2 seq 30); missed double block
  on Lord of Atlantis (g1 seq 52); no-win => casts nothing (no T1 elf; no Priest blocker facing lethal); Merfolk never
  prices Waterlogged Grove life; no main-2 casts at all in 4 games (X-1); log: effect draws doubled, upkeep Worldly
  Tutor unlogged, Grove sac labelled DISCARD, why panel "chose no cast" when a spell was cast.
- NEXT after compaction: merge the 10 reviews into logs/duel/set6-review/SHORTLIST.md (by mechanism, severity, owner
  agent) and launch fix agents for the unowned themes: (A) land choice (basics vs Burn USER rule + Myriad colour need +
  Myriad/Cascade Bluffs activation gap + EE fetch colour + fetch in response); (B) replay/viewer log gaps (suspend,
  Grove, doubled draws, response draws, upkeep tutor, labels); (C) EE-specific (Wave exiles own Presence, O-Ring own
  Sprawl, non-Wave enchantment attacks, curve_check note); (D) attack/block (dorks into blockers, burn-reach blocks,
  double-block search, haste main-1, Searing Blaze self-target, Chandra loyalty never used, T1 land deferral); keep policy
  = USER proposal (win% basis) -- maybe a measurement agent: duel keep table vs goldfish table A/B.

## 21:10 UTC — set6 shortlist merged; fix agents A-D launched
- `logs/duel/set6-review/SHORTLIST.md` (themes 1-6 owned by winprob / USER keep policy / burnbugs / nckeep / holdtie;
  A-D new). Common fix brief `logs/duel/set6-review/FIX-COMMON.md` (base origin/wip/ctl-int9 5ee326efe, burst4 builds).
- New agents: A land choice (wip/duel-landchoice; basics vs Burn USER rule, Myriad colour + Cascade Bluffs gap, EE fetch
  colour, fetch in response); B replay log gaps (wip/duel-replaylog; incl. whether suspend is visible to the NC model);
  C EE misplays (wip/duel-eeplay; Wave exiles own Presence first); D attack/block/casting (wip/duel-combat).
- Landing still HELD on smoke-attrib; int9 chain waits on burst int9c.

## 23:40 UTC — int9 built + smoked; mulligan direction (USER)
- int9 (wip/ctl-int9 5ee326efe): burst int9c build=0 test=0; smoke 223 passed / 32 failed = the landing smoke's 29
  + exactly 3 same-score Cyclone digest moves (cyclone2hg d3, cyclone d3, cyclone d5) = expected 249ebfb81 effect.
  Landing (land/fcm or int9 as tip) still waits on smoke-attrib's per-difference verdicts.
- USER mulligan direction (memory duel-no-handwritten-keep-rules): no mulligan-only rules; the BUCKET discard heuristic
  is the hand evaluator: bottom = shed; keep = bucket fill (per-bucket diminishing-returns curves; lands gradual, combo
  pieces steep with small 1v1 redundancy; off-bucket cards lower) vs expected fill after a mulligan. STOPGAP until a
  general duel profile; then an opponent-adjustment layer for marginal hands = effectiveness vs opponent minus field
  average. Removal = strong opponent scaling; counters/discard = near-generic value. EE first
  (agent on wip/duel-keeppolicy, doc docs/design/duel-keep-policy-proposal.md; build burst keeppolicy queued).
- Fix agents A-D running; D successor holds A/B jobs 40-43 (rc=HOLD); ccache TU-level proof agent running.
- Burst queue ~9 builds (~7 h); bigq frozen meanwhile.

## 23:55 UTC — PRE-COMPACT
- USER interaction-value model (all in memory duel-no-handwritten-keep-rules + sent to the EE keep agent for
  docs/design/duel-keep-policy-proposal.md, doc-only beyond EE): removal = strong opponent scaling (targets in list/board);
  counters/discard = near-generic, better vs DEPENDENT decks (small/one-item buckets, from the opponent's own discard
  buckets); counters also scale with lateness of key cards (Hinata/Cyclone great, Fluctuator OK); discard down with
  cantrip density, up for cheap key pieces; few nonlands (Treasure Hunt) => both strong; resilience lowers both
  (burn/creature redundancy, Cavern/Vial vs counters, low curve vs discard); early targeted discard has a high floor,
  scaled by legal-choice share for restricted discard (Inquisition whiffs vs CMC Burn); life-cost term vs burn
  (Thoughtseize vs burn is the poor case). Eventual-profile layer = deviation from field average.
- Agents live: smoke-attrib (landing blocker; told int9 = +3 Cyclone same-score digests), fulm root-cause, burnbugs,
  holdtie, nckeep, winprob (sent Burn T1-land plateau case), fix A landchoice, B replaylog (~228K, handoff soon),
  C eeplay, D successor combat (A/B jobs 40-43 HELD; release after verdicts), EE keep successor (bucket-fill stopgap,
  must commit before burst keeppolicy starts), ccache TU-level proof.
- Waiters: claude-watch3 (bzw0cujcd). int9 chain DONE. Status cron 853277d7.
- NEXT: relay agent results; release combat A/B jobs after D verdicts; queue EE keep A/B (44/45) when ready;
  land after smoke-attrib verdicts (int9 as tip); ccache decision after proof; then fresh ~60-game set + review round.
- 00:05 burnbugs DONE (wip/duel-burnbugs tip 0310834d7 on int9): 6f6a22689 SurviveReassign block rule (false T3 kill),
  1fe27dad7 duel response re-solve (plan stops after a state-changing response; Remand/counter cases), 8479aea7f live lord
  copies in duel projection (CR 611.3c lord bonus ends; Silvergill/Kumena bug), 0310834d7 two test updates UNBUILT.
  Replays: MBurn__Merfolk__00 now Burn wins r4; Cyclone__Stompy__01 now Cyclone wins r5. Not fixed: Fireblast sac on a
  non-lethal turn (no-win plateau -> winprob). Side finding (life-sync damage listed twice, possible double triggers)
  forwarded to agent B. NEXT: verify in an integration build (stack fix branches on int9, one build).

## 01:10 UTC 12-27 — winprob report; bigq reorder; baseline smoke
- winprob (wip/duel-winprob 4ed7ea3cb): MTG_DUEL_WINPROB (default OFF) = no-win plateau scored by mean over K of a
  survival grade (win 1; turn-cap 0.05; death scaled by how soon); doc docs/design/duel-winprob.md. Findings: review
  "1-5 dmg/turn" was [duel-dev] atk= (attacker COUNT); 38/40 losses forecast dead within 3 turns; most losses all-lose
  plateaus (deal-decided). Burn T1 land is NOT plateau: per-sample noise (idle wins 7/8 samples) -> options
  MTG_NCK_COMMON_FIDELITY (~2.9x sampling cost; A/B 26-dr_fid) or a provider land-drop prune (USER) -> USER question.
- bigq reorder (byte-order names): 40-winprob_ab -> 201-winprob_ab, 30-ahprune_ab -> 21-ahprune_ab. Order after the
  running 205-dr_ab1: 20-m2alap_ab1, 201-winprob, 21-ahprune, 22/23 ee_ab, 26 dr_fid, 27 m2alap_ab2. Duel cost ~0.18
  cpu-h per finished game (biased low); queue ~4-5k games = days. Combat 40-43 HOLD, EE keep 44/45 pending.
- 12-smoke_fcmbase via prio_run 01:04 (smoke-attrib wants whole-tier cost: integrated binary 2.3x wall / 1.66x units on
  the 283 changed games; all 283 reproduce GT on baseline).

## 01:50 UTC 12-27 — smoke attribution DONE: recommend accept after Fulminator fix
- Doc wip/smoke-attrib 922b41205 logs/control-decks/smoke-attribution-ctlint.md. Baseline c40293560 smoke 255/255.
  M1 E6 Preordain scry searched (130 games), M2 plan-sig target keys/Expropriate (70), M3 Rift Bolt suspend target (14),
  M4 Cosi's Trickster on goldfish fetch shuffle (20), M5 Phantasmal Image copy searched (30), M7 int9 executor re-solve
  (3 cyclone digests) = sound; M6 Fulminator sac at d0/playout = REGRESSION, fixed 67692d68b. Net -21 turns with fix.
  Tier cost ~+10% CPU, +6% units (E6+M2). 11 slower searched games: 4-5 clairvoyant, 5 unclear, onedropburn2hg d5 gi13
  (M3, non-clairvoyant) needs root cause unless d8 b0 recovers (lane job, build/scratch/smoke-attrib/d8b0new/).
- Cherry-picked 67692d68b onto int9 -> wip/ctl-int9 18efb911a (pushed). Chain build/scratch/land1227/chain.sh: burst
  int9d -> smoke (prio_run 13-smoke_int9d) -> follow.sh: regression (prio_run 14-regr_int9d). Then accept smoke +
  regression with verdicts, land int9 + docs via push queue, restart viewer from primary.
- Owed small: cards.json Cosi's Trickster note (goldfish opponent now shuffles).
- 02:30 holdtie DONE (wip/duel-holdtie b272d4f5d, handoff 4de9bba1c): forecast now applies the opponent's notional-turn
  removals of our permanents (recorded via channel Diff, applied via ApplyOwnerLeave; countered events skipped).
  Cyclone__EE__00 loss->win r7; 15-game sample digests identical; goldfish identical; units +0.26%; 5883/5883 unit.
  Parent ruling: a modelling fix (not a prune/heuristic) -> default ON, lands with the next integration batch (int10)
  together with burnbugs, combat, replaylog, eeplay, landchoice as each verifies. Interim tie-break NOT built.
- 02:45 ccache proof DONE (logs/build/ccache-burst.md): cross-worktree hits with byte-identical objects via
  build/tools/ccache-launch2.sh (path-arg rewrite; ccache 4.14.4 at build/tools/ccache-dl/; cache build/ccache 20 GB).
  Without a repo change only ~20% of a fresh build is shareable (~9 of ~50 min): mtg-test TUs (~80%) bake the worktree
  path (doctest __FILE__, build_source_dir.h in the test PCH). Parent decision: burst5.sh for NEW bursts (fresh
  worktrees only); container-wide c++ masquerade NOT applied (blast radius vs ~9 min). USER question: repo change
  (move baked path out of build_source_dir.h into one generated .cpp + -fmacro-prefix-map for mtg-test; prototype
  wip/build-ccache warm build 1.0 min) -> most of the ~50 min per fresh-worktree build.
- 04:15 nckeep DONE (wip/duel-nckeep c1f26f891, handoff logs/duel/nckeep-handoff.md): reveal audit G1-G5 + Courser
  (MTG_DUEL_NC_REVEALFIX default ON, tracking correctness; Stompy__EE__00 Craterhoof mark lost on draw = G1);
  keep-conditioned sampler MTG_DUEL_NC_KEEPCOND (default OFF; 256 trials weighted by the opponent's own keep policy +
  public-play consistency; modelled-mulligan-hand 43.5%->3.6%); MTG_DUEL_NC_LANDMISS OFF unmeasured; 9ce8ff5bb copies
  the public mark at 51 card-rebuild sites. Chain build/scratch/duel-nckeep/chain.sh (PID 2239625): burst nckeep2 ->
  smoke m>0 -> enables bigq 4x-nckeep_ab (2 arms x 200). Owed design item: would the forecast cast a KNOWN expensive
  hidden-hand card (Craterhoof) -> forecast owner (winprob) later. Atsushi dies trigger unimplemented (card gap).
- 04:30 replaylog DONE (wip/duel-replaylog 61231274d; code e79c66438): build/test 0/0 (5886); 3 set6 games digest-
  identical; checker clean on new traces (old: doubled damage/draws, "chose no cast"); set
  build/scratch/duel/replays/set6_logfix_check (3 replays, order 90). Ready for int10. Cosmetic: responder life +1 until
  sync; response-draw board lags one step.
- int10 candidates (on int9 18efb911a): burnbugs 0310834d7 (2 test edits unbuilt), holdtie b272d4f5d, replaylog
  61231274d, nckeep (after nckeep2 build), winprob (flag OFF; after wp2), combat (after combat2), eeplay, landchoice,
  keeppolicy (after their builds).

## 05:30 UTC 12-27 — PRE-COMPACT #2
- Burst queue (serial, ~50 min each, non-FIFO): keeppolicy, landchoice1, int9d (landing chain land1227), wp2, combat2,
  nckeep2 (eeplay1 done: units pass incl. 5 new set6 cases; its 16-game re-run in lane; A/B jobs 46/47 written).
- Agents live: EE keep successor (wait burst_keeppolicy; parent wakes it via SendMessage when DONE appears — waiter
  bxd6px13i), fix A landchoice, fix C eeplay, fix D #3 (combat2 -> refresh A/B 40-43, parent releases HOLD), winprob
  (wp2 -> swaps binary into 201-winprob_ab), death-rank/EE#4 idle on bigq. Done: burnbugs, holdtie, replaylog, nckeep
  (chain alive PID 2239625), smoke-attrib, ccache.
- Landing: land1227 chain (int9d build -> smoke prio -> follow.sh regression prio) -> accept smoke+regression with the
  smoke-attrib verdicts (wait d8b0new for onedropburn2hg gi13) -> push queue -> primary reset --keep -> viewer restart.
- Then int10 = int9d + burnbugs + holdtie + replaylog + (nckeep, winprob flag-off, combat, eeplay, landchoice,
  keeppolicy as verified) -> fresh ~60-game set -> Opus review round.
- Open USER Qs: EE ladder/curves (keeppolicy doc s.11); Burn T1 land (fidelity vs provider prune); ccache repo change;
  keep-policy field weighting/exploration; earlier list (census tier, X-9, valuation, D-1, W3-CC DefenderLeaf).
- Waiters: claude-watch3 bawet09k8, land1227 br4ar7n2z, keeppolicy bxd6px13i. Cron 853277d7.

## 09:15 UTC 12-27 — int9d tiers done; regression attribution; soft-pause daemon
- int9d (18efb911a) burst green (build=0 test=0). Smoke 224/31 fail — identical digests to int9 smoke except elementals d0 back to GT (Fulminator fix) => smoke-attrib verdicts stand. Regression 367/42 fail; searched slower=33 faster=82 play-changed=354; d0 slower=10 faster=8.
- onedropburn2hg gi13 (4->5) recovers to 4 at d8b0 (build/scratch/smoke-attrib/d8b0new) — no root cause owed.
- Regression attribution agent launched (wip/regr-attrib, report logs/control-decks/regression-attribution-int9d.md): classify 33 slower, d8b0 recovery in lane, per-deck net. Accept smoke+regr GT and land after its verdicts.
- bigq starvation fix: build/scratch/duel/stage3_stack/softpause2.sh (detached; log softpause.log). During a burst build it kills burst4's late-stop watcher, renices BIG mtg.kab (NLWP>6) to 19 and SIGCONTs; small lane games keep nice 0; memguard re-stops <5 GB; skips while prio_run runs. (SCHED_IDLE / nice restore not permitted in container: big job keeps nice 19 until it exits.) Duel budgets are virtual units => contention does not change results.
- Agents: keeppolicy (WP22 test fix 20539049c unbuilt; set6 re-run in lane; 44/45 pending verdicts), winprob (wp2 green 5884/5884, swapped into 201; rp2 replay queued), combat (combat2 green 5887; 41/42 hold combat2 bin; EE re-runs), eeplay (242K, handing off after eeplay2; O-Ring self-exile: Cyclone forecast shows burn=0 atk=0 every turn => likely forecast bug, successor root-causes; MTG_EE_ORING_HOLD default OFF lossy prune), landchoice (running), nckeep2 built.
- 09:55 USER FYI: another session (goldfish shared branch phase-1-2-deck-analyzer) is building discard-heuristic mulligans, bottoming first: origin/wip/bucket-bottom-20261227 (MTG_BOTTOM_VIA_DISCARD, MTG_BOTTOM_BLIND_ROLLOUTS). USER will say when it ships (likely 12-28). Our EE duel keep/bottom (wip/duel-keeppolicy) stays provider-side; reconcile with theirs when feature/control-mode next rebases onto the goldfish branch. Tell the keeppolicy agent at its next report.
- USER 12-27: reconciling phase-1-2-deck-analyzer with feature/control-mode is DEFERRED until the goldfish branch's work nears completion (likely within ~a month, i.e. by late Jan 2027). Until then: keep control/duel work provider-side and isolated where possible, avoid gratuitous edits to shared engine files, and log known overlaps here (e.g. bucket bottoming MTG_BOTTOM_VIA_DISCARD vs EE duel keep/bottom).
- USER 12-27 (future discussion, not now): when phase-1-2 gets refactors/review fixes, decide between untangling everything at the end vs landing some control-mode changes (default OFF) on phase-1-2 BEFORE the refactor. Prep for that talk: keep an up-to-date list of control-mode changes that touch shared engine files, each tagged default-OFF-able or not.
- USER 12-27 context: the goal is to move phase-1-2-deck-analyzer toward merging into main, preceded by a serious review process (refactors/review fixes expected there). Control-mode changes landed default-OFF before that review would go through it too; anything left out must be rebased over the refactor afterwards.
- USER 12-27 AGREED plan ("That sounds good as a plan."): BEFORE the phase-1-2 -> main review, land on phase-1-2 (a) shared rules/engine correctness fixes that also help goldfish (e.g. lord-copy CR 611.3c, SurviveReassign block rule, replay-log fixes) and (b) thin default-OFF hooks the duel code hangs off. KEEP OUT until later: duel runner, duel providers, control scoring. Maintain the tagged list of control-mode changes touching shared engine files; the actual timing is discussed when phase-1-2 nears completion.

## 11:20 UTC 12-27 — PRE-COMPACT #3
- LANDING: int9d (wip/ctl-int9 18efb911a) smoke 224/31 (= int9 verdicts, elementals d0 restored), regression 367/42 (searched slower 33 / faster 82). Regression attribution agent running (wip/regr-attrib; report logs/control-decks/regression-attribution-int9d.md). NEXT on its verdict: in ctl-int9 `bash test/regression.sh --smoke --accept` + `--regression --accept` (accept-with-regressions note citing smoke-attrib + regr-attrib docs), check_gt_logs.py, check_references_safe.py, rebase land/fcm docs on top, push_queue join/wait/land (MDT_SHARED_BRANCH=feature/control-mode), CI watch --interval 60 bg, primary `git reset --keep origin/feature/control-mode`, restart viewer from primary (check refs first; MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups).
- bigq order (C-locale): 205-dr_ab1 running (~66/400) -> 20-m2alap_ab1 (rerun after rc=137) -> 201-winprob_ab (wp2 bin) -> 202/203/204/2049 combat (released; HOLD markers moved to bigq/held/) -> 206/207/208 eeplay (base/tip/ORING_HOLD) -> 21 ahprune -> 22/23 ee-fix -> 26 dr_fid -> 27 m2alap_ab2. Pending: 44/45 EE keep (after keeppolicy verdicts), 4x-nckeep (its chain), 5x-forecast (forecast agent).
- softpause3.sh daemon running (big = NLWP>40 renice 19 during bursts).
- Agents: regr-attrib (running), forecast (running, wip/duel-forecast; Cyclone forecast burn=0 atk=0 + Craterhoof item), landchoice (running), keeppolicy (198K; set6 re-run in lane; WP22 test fix 20539049c unbuilt), winprob (rp2 replay in lane), nckeep (chain). Done: combat (b22cb8b86; Archdruid block owed), eeplay (16/16 verdicts, ready for int10; handoff logs/duel/duel-eeplay-handoff.md), burnbugs, holdtie, replaylog.
- int10 candidates: int9d + burnbugs + holdtie + replaylog + eeplay + combat (+ winprob flag-off, nckeep, landchoice, keeppolicy, forecast as they verify).
- USER 12-27: other session builds discard-bottoming on goldfish branch (wip/bucket-bottom-20261227); heavy bottoming unaffordable; phase-1-2 <-> control-mode reconciliation deferred ~1 month; AGREED pre-review landing plan (shared fixes + thin default-OFF hooks before the phase-1-2->main review).
- Open USER Qs: MTG_EE_ORING_HOLD (default no); EE bucket curves vs Nov-26 order (keeppolicy doc §11); Burn T1 land (COMMON_FIDELITY vs provider prune); ccache repo change (rec yes); next keep-policy deck (Merfolk); MTG_DUEL_LEAF_BURN after job 204; older list unchanged.
- Waiters: claude-watch3 bkioixg0a. Status cron 853277d7.

## 12:10 UTC 12-27 — keeppolicy done, 44/45 enabled, regr-attrib on prio
- keeppolicy agent FINISHED (wip/duel-keeppolicy e62f4728e). Set6 re-run (5 games x NEW/OLD): engine keep/bottom = offline model in every game;
  NEW won Merfolk__EE__00 (OLD lost), lost none OLD won. Its earlier "1-land keep on the draw vs Stompy" was a seat-reading bug in its
  offline script (fixed). A/B binary bigq/ee_keep_ab/mtg.kab = d09f5a605 build. **44-ee_keep_screen / 45-ee_keep_ab ENABLED** (45 ~150-175 core-h).
  WP22 unit test fix 20539049c rides the next burst. Its 9 open USER Qs: docs/design/duel-keep-policy-proposal.md §11 (defaults taken).
  Not yet told: other session's bucket bottoming (wip/bucket-bottom-20261227, MTG_BOTTOM_VIA_DISCARD) -- keeppolicy stays provider-side; tell its successor.
- regr-attrib: its lane job sat 2h20m queued (lane congested: 6 of my jobs). Moved to prio_run (bigq/jobs/1a-regrattrib.job, all20.sh, 20 threads,
  pauses 205-dr_ab1). old + noscry arms done; new arm running. Agent waiting on it.
- winprob rp2 replay done (wp2: T2 suspends Rift Bolt, Burn lasts a round longer, still lost); trace JSON does not record suspend (owed, minor).
- New agent: shared-engine tagged list (wip/shared-engine-list -> docs/design/control-mode-shared-engine-changes.md), doc-only.

## 13:00 UTC 12-27 — shared-engine tagged list DONE (wip/shared-engine-list 5de35febb)
- Doc: docs/design/control-mode-shared-engine-changes.md on wip/shared-engine-list (scanned wip/ctl-int9 18efb911a from mb 1c5ab04be; 564 commits / 84 shared files).
- CORRECTION to the agreed-plan wording: lord copies / SurviveReassign / replay-log fixes are duel/control-path only, NOT goldfish help.
  Goldfish-reachable candidates: searched Preordain scry 39d6c680d, Image copy source 33c07b51c+fe84671bd, Shriekmaw/Slime ETB targets 4d4e229c2,
  Fulminator 0bc745b7f(+18efb911a), E7 hand cycling (X-9 mode open); rules fixes 8cbc7f8d7 6e7432a02 e1ffe7cd6 4f0d34795 15e34bff5(+9285a698d).
- Risks: Blocking.cpp (2.75K new) + ~2K lines S1 capture in SpellEffects.h; cc8028ea2 is a 101-commit squash (pick originals); 3ac4da4a9 and
  73c16b347 change shared paths without a duel gate; Plan/GameState field growth = goldfish wall cost to measure.
- Deferred USER Qs (for when the pre-review landing is discussed): land the named examples anyway vs goldfish-reachable fixes; Blocking.cpp/S1 whole-off vs out.

## 15:45 UTC 12-27 — int9d LANDED (cc19633d4), viewer restarted, int10 integrator started
- Accepted smoke + regression GT in ctl-int9 (0bbb9fb85; notes cite smoke-attrib + regr-attrib bbcfc1952; hinata backstop s30001 gi1
  abandoned at 2M = search cost from searched scry, finishes T5 GT digest at 4.19M -> **backstop re-screen owed**). check_gt_logs 1483/0/0.
- land/fcm-20261226's 213 commits (206 docs + 19 control decks + box_lane FIFO + mtg-rules) carried as ONE commit cc19633d4 via
  `git merge-tree` (rebase on 9p took ~6 min/commit). Landed via push queue 15:34Z. CI run 52131119003 watching (bg).
- Primary reset --keep to cc19633d4 (USER dirty files untouched). Primary build/Release/mtg = ctl-int9 binary (same src tree f518b521e;
  old one kept as mtg.20261216). Viewer restarted from primary: node pid 2584840, :8080, log build/scratch/viewer_20261227.log.
- Docs branch is now land/fcm-20261227 (worktree .claude/worktrees/land1227, based on cc19633d4). land-fcm worktree is stale.
- bigq reordered (priority = USER decisions / int10): 205 running -> 201 winprob -> 2021-2023 eeplay -> 2031-2034 combat ->
  2041/2042 forecast (.pending) -> 44/45 EE keep -> 60/61 m2alap -> 62 ahprune -> 63/64 ee_ab -> 65 dr_fid. Backlog ~6,700 games
  ~2,900 core-h; bigq gets ~8 cores (nice 19 from softpause + other container) => ~2 weeks. USER Q: early stopping for A/Bs.
- forecast successor running (wip/duel-forecast; parity test direction: in-process must not read real hidden zones unless nc-off is
  documented full-info). int10 integrator running (wip/ctl-int10 = fcm + burnbugs holdtie replaylog ee-fix eeplay combat winprob(off)
  nckeep(off) keeppolicy landchoice; writes build/scratch/land1227b/15-smoke_int10.job + 16-regr_int10.job for the parent).

## 17:00 UTC 12-27 — forecast DONE, landchoice DONE, both into int10
- forecast (wip/duel-forecast 8bae914db): parity test fixed by making the SPLIT send real zones when nc is off (duel-nc.md §1: nc off =
  clairvoyant A/B arm); nc-on untouched. 16/16 re-runs: 12 identical, 4 changed, no winner changed; Cyclone__EE__00 EE no longer
  O-Rings its own Sprawl. 2041/2042 forecast A/B ENABLED. Added to int10 scope (integrator told; build int10c).
  Follow-ups owed: (a) fetch kept for life cracked late by executor (search idle keeps life, executor pays at end step);
  (b) K=8 samples-won-before-win-turn coarseness (one sample overruled development); (c) combat: price animated O-Ring's exile link
  before attacking; (d) lookahead notional attack ignores annihilator.
- landchoice (wip/duel-landchoice 23f1094d0): BASICS_VS_PUNISHER / LAND_NEED / FETCH_RESPONSE all ON; 16 re-runs 8 better 1 neutral,
  goldfish identical. A/B jobs renamed 2045-landchoice_off / 2046-landchoice_on. LAND_NEED default = USER Q after A/B.
  Found: duel no-win rule commits an empty line (drops Myriad activation + a land drop) -> sent to winprob agent (building wplc merge).
- bigq heartbeat "slowest" shows a FINISHED game (DR0__Stompy__Cyclone__03 done at 72.4M ms) -> minor runner bug, owed.

## 20:00 UTC 12-27 — PRE-COMPACT #4
- feature/control-mode = 3d246d288 (int9d cc19633d4 + urgent routing fix: batch-5 Braid of Fire / Esper Curse Control / Reduce Cost
  Instants rode BlueLifegain / Humility / ReduceCostSorceries -> red Windows CI 52131119003; signatures narrowed; unit 5881/5881).
  CI 52160200056 watching (bg b5128cy63). Primary ff'd to 3d246d288; primary build/Release/mtg = int9d binary (routing diff only).
  Viewer node pid 2584840 :8080 from primary (log build/scratch/viewer_20261227.log).
- Docs branch land/fcm-20261227 (worktree .claude/worktrees/land1227). routefix worktree .claude/worktrees/routefix (landed; removable).
- int10 integrator RUNNING (wip/ctl-int10; worktree .claude/worktrees/ctl-int10): fcm + burnbugs holdtie replaylog ee-fix eeplay combat
  winprob(off) nckeep(off) keeppolicy landchoice(23f1094d0) forecast(8bae914db) + routefix 3d246d288. int10d built; sanity duel games in
  lane. It writes build/scratch/land1227b/{bin/mtg,15-smoke_int10.job,16-regr_int10.job} + logs/control-decks/int10-integration.md.
  NEXT (parent): run smoke then regression via prio_run (chain like build/scratch/land1227/chain.sh, no --accept), attribution agent on
  slower games (as smoke-attrib / regr-attrib), accept with notes, push queue land, primary reset --keep + copy int10 binary to
  primary build/Release (keep old) + viewer restart (check refs), then a fresh ~60-game review set on int10 + Opus review loop
  (logs/duel/set6-review/BRIEF.md).
- fetchhold agent (wip/duel-fetchhold, base landchoice): "play fetch, hold the crack" completeness gap + executor end-step crack
  consistency; past 250K, told to hand off after fetchhold2 build/replay -> launch successor from logs/duel/duel-fetchhold-handoff.md.
- winprob agent (221K, idle) waits on bigq 201-winprob_ab.DONE; doc §6: Tarn case = life priced by survival grade (fix = fetchhold);
  Myriad case = single-proposal path bypasses scoring -> extend win% scoring to mixed path (needs own A/B after 201).
- bigq: 205-dr_ab1 running (~100/400 per winprob agent); then 201, 2021-2023 eeplay, 2031-2034 combat, 2041/2042 forecast (ENABLED),
  2045/2046 landchoice, 44/45 EE keep, 60/61 m2alap, 62 ahprune, 63/64 ee_ab, 65 dr_fid. 4x-nckeep .pending. ~2 weeks at ~8 cores.
- Owed: hinata backstop re-screen; bigq heartbeat "slowest" shows finished games; winprob trace JSON lacks suspend; Archdruid block
  valuation; Cosi's Trickster note; Atsushi dies trigger; Fireblast plateau; forecast follow-ups (a)-(d) above; tell next keep agent
  about wip/bucket-bottom-20261227 (MTG_BOTTOM_VIA_DISCARD).
- Open USER Qs: A/B early stopping (default: fixed sizes); keep-policy §11 nine Qs (defaults taken); pre-review landing Qs (named
  examples are duel-only; Blocking.cpp/S1 whole-off vs out); MTG_EE_ORING_HOLD (lossy; 2023 job + forecast fix); kHorizonTurn/discounts;
  Burn T1 land; ccache repo change; LEAF_BURN after 2033; field weighting; census tier size; X-9 hand-cycle mode; LIFE_TIE; W3-CC.
- Waiters: claude-watch3 (bmybnknvr), CI b5128cy63; status cron 853277d7.

## 2026-12-28 00:35Z -- int10 handed over; smoke+regression running

- int10 integrator DONE: wip/ctl-int10 tip d49baa564 (src 8203fe0ff), 85 picks, int10d build=0 unit 5954/5954.
  Log `.claude/worktrees/ctl-int10/logs/control-decks/int10-integration.md`. Binary sha1 cba0930ed568 =
  worktree build/Release/mtg = build/scratch/land1227b/bin/mtg.
- Sanity: Stompy-Merfolk 00 unchanged; EE-Cyclone 00 same result/win turn but 7051 s vs 1243-3024 s before (~6000 s
  on the Cyclone side) -- likely the forecast fix's cost; check wall ratio in forecast A/B 2041/2042.
- RUNNING: prio_run 15-smoke_int10 then 16-regr_int10 (no --accept), started 00:32Z; dr_ab1 SIGSTOPped meanwhile.
  Markers build/scratch/land1227b/1{5,6}-*.DONE; runlogs beside them.
- fetchhold successor (wip/duel-fetchhold): goldfish identical on fh2; census T1 change = K=8 tie noise (K=16 picks
  crack+Ponder); round-2 loss = no-win plateau tie-break (plan.value, life-blind) that winprob targets; now replaying
  6 diverging games on a fetchhold+winprob build. A/B jobs 2047/2048 written as .pending.
- routefix CI 52160200056 GREEN.
- NEXT: inspect smoke+regression; attribution agent on slower games; accept with notes; check_gt_logs;
  check_references_safe; push_queue join/land; CI watch; primary reset --keep + int10 binary to primary build/Release
  (keep old) + viewer restart (check refs); then a fresh ~60-game review set on int10 + Opus review loop.

## 2026-12-28 02:35Z -- int10 LANDED 964e04b20; new inference agents

- int10 smoke 255/255 + regression 409/409 BYTE-IDENTICAL (no GT accept needed). Replayed 82 commits onto 3d246d288
  with `git replay` (no checkout; tree == tested int10 tree 61ee03638), landed via push queue 02:30Z from the routefix
  worktree. CI 52209998516 watching. Primary reset --keep to 964e04b20; build/Release/mtg = int10 (cba0930ed568),
  old kept as mtg.20261227int9; viewer restarted (log build/scratch/viewer_20261228.log), / and /duel-replay 200.
- USER added decks/Delver Counterspell and decks/8 Rack (untracked in primary; committed on wip/ctl-delver and
  wip/ctl-8rack-cards).
- Agents RUNNING: cards4 (wip/ctl-cards4: Dig Through Time, Embereth Shieldbreaker, Jaya Fiery Negotiator); delver
  (wip/ctl-delver); rootkey (wip/duel-rootkey: nck::RootKey ignores Plan::dig_choice?); hiddenhand (wip/duel-hiddenhand:
  targeted discard does nothing in the duel, 8 Rack gap G1).
- DONE: 8 Rack cards research (wip/ctl-8rack-cards e2edd01a6) + plan (wip/ctl-8rack-plan 3c0dc6e75; questions
  8R-0..8R-6 in control-decks-user-questions.md on that branch). fetchhold #2 (wip/duel-fetchhold df35f7638): 2 better,
  2 neutral, 2 worse (both from no-win plateau scoring / win-turn tie-break, not fetch code); A/B 2047/2048 QUEUED.
- Cleanup: keeptable cache 25->15 GB; 145 STALE worktrees being pruned (worktree_audit --prune-stale --yes); /tmp
  worktree wip/duel-event-stack-diag backed up to backup/2026-12-28/duel-event-stack-diag.
- NEXT: orphan build/wt dirs after prune; fresh ~60-game review set on int10 + Opus review loop (CPU: queue it as a
  bigq job); integrate cards4/delver/rootkey/hiddenhand/fetchhold as int11.

## 2026-12-28 ~03:10Z -- USER: 3 more decks; "get all of those changes in", then land in control-mode
- USER added Discard Land Destruction, Gorgons, Indestructible Control (untracked in primary). All 5 new lists pushed as
  wip/new-decks-20261228 7ff29770c (plumbing commit on 964e04b20). USER: phase-1-2 has many new goldfish decks (other
  sessions, nearly complete there); reconciliation stays deferred. This + those = "pretty much the full set".
- Agents RUNNING (shared rules build/scratch/newdecks/COMMON-RULES.md): 8rack impl (wip/ctl-8rack), discardld
  (wip/ctl-discardld), gorgons (wip/ctl-gorgons), indestructible (wip/ctl-indestructible), plus cards4, delver, rootkey,
  hiddenhand#2. Overlaps for the integrator: Spell Pierce (delver/indestructible); opponent-chooses discard + planeswalker
  (8rack/discardld); RootKey (rootkey/hiddenhand H4); routing table test_ctl_routing (every deck agent).
- NEXT: int11 = all of the above + fetchhold -> unit + smoke + regression -> land; then review set on int11.

## 2026-12-28 ~06:30Z -- PRE-COMPACT #5
USER rules this night (also in memory deck-agents-inference-not-cpu-2026-12-28.md): deck agents = INFERENCE; "Ideally if we
do some CPU work it would be on a combined branch. (at the end)"; "we only have one CPU". => NO per-agent builds/games; ONE
combined branch (int11) builds; validation pooled once. Shared agent rules: build/scratch/newdecks/COMMON-RULES.md.
- int10 LANDED 964e04b20 (CI 52209998516 GREEN). Primary at 964e04b20, build/Release = int10, viewer restarted.
- New decks (USER): Delver Counterspell, 8 Rack, Discard Land Destruction, Gorgons, Indestructible Control; lists on
  wip/new-decks-20261228 7ff29770c (untracked copies stay in primary; do not delete).
- DONE branches (unbuilt unless noted): wip/duel-fetchhold 722c8b7c4 (built, A/B 2047/2048 QUEUED in bigq);
  wip/duel-rootkey ed0e622d9 (+docs 51e1f875e; built 5961/5961; A/B 2049a/b .pending); wip/duel-hiddenhand 22cb14ad1 +
  b9683ab3a (A/B 2050 .pending); wip/ctl-8rack f2eb6caa0; wip/ctl-cards4 6d0122c28 (last fix unbuilt); wip/ctl-delver
  ea590c2aa (based on int10 d49baa564); wip/ctl-indestructible 235cd1535 (Spell Pierce = delver's copy; keep one).
  Research-only: wip/ctl-8rack-cards e2edd01a6, wip/ctl-8rack-plan 3c0dc6e75.
- RUNNING agents: discardld (wip/ctl-discardld), gorgons (wip/ctl-gorgons), int11 integrator (wip/ctl-int11, worktree
  .claude/worktrees/ctl-int11; phase 1 = fetchhold, rootkey, hiddenhand, 8rack; build tag int11a). PHASE 2 message owed to
  the integrator (ONE message) when discardld + gorgons finish: cards4 6d0122c28, delver ea590c2aa, indestructible
  235cd1535, discardld, gorgons (+ each deck file with its routing). Integrator writes build/scratch/land1228/17-smoke /
  18-regr job files + bin/mtg + a pooled deferred-validation list in logs/control-decks/int11-integration.md.
- Parent corrections for int11: Liliana otV −2/−6 self-target prune defaults OFF (offered) until USER agrees.
- THEN (parent): prio_run smoke+regr (expect Treasure Hunt GT move from searched retrace land; Delver: Lord of Lineage
  back-face reset), attribution of any slower games, accept, one pooled duel batch of all deferred sanity games (lane or
  prio job), Opus review agents on the logs, land via push queue, CI, primary + binary + viewer. Then queue A/Bs 2049/2050.
- Cleanup: worktree prune (worktree_audit --prune-stale --yes, task b81x83b6b) was still running at 04:37Z; afterwards remove
  orphan build/wt/<name> dirs whose worktree is gone (check each is not used by a queued bigq job:
  build/scratch/wt_needed_by_jobs.txt). keeptable cache trimmed 25->15 GB. /tmp worktree branch backed up.
- bigq: dr_ab1 running (~254 logs at 04:37Z); queue 201, 2021-2023, 2031-2034, 2041/2042, 2045-2048, 44/45, 60-65.
- OPEN USER QUESTIONS (new tonight; defaults in force): 8 Rack (duel-only yes; Liliana self-target offered; Wrench Mind goldfish
  artifact yes; −6 pile = opponent keeps better; 8R-0..8R-6; retrace fix moves Throes GT); Delver DC-0..DC-9 (notably DC-7
  automatic reveal); Indestructible IC-0..IC-9 (notably IC-6 basics-vs-burn conflicts with Armageddon-proof nonbasics;
  IC-8 Tezzeret static); rootkey exact-tie dig vs no-dig (default sample-0; recommend prefer no-dig vs Burn) and A/B with
  winprob on; fetchhold EOT hold-on-tie vs Price of Progress; hiddenhand NC_KEEPCOND default after 4x A/B; cards4 Jaya/Dig
  minor defaults; phase-1-2 has its own Dig Through Time (pick one route at reconciliation). Earlier list unchanged (see #4).
- RCS goldfish game >2 h on the old binary (hiddenhand agent note) -- possible perf issue, not a suite deck.

## 2026-12-28 ~07:20Z -- discardld + gorgons DONE; phase 2 sent to int11
- wip/ctl-discardld 51c22194d (9 cards, 50 tests, own provider; overlaps 8rack shared pieces -> keep one body, ledger s9;
  questions DLD-0..6). wip/ctl-gorgons 5e85563ad (10 cards, 74 tests, own provider; wire v9; questions GOR-0..10).
- PHASE 2 message sent to the int11 integrator (a8b64bccbe8fed169): cards4 6d0122c28 (Jaya fix in), delver ea590c2aa,
  indestructible 235cd1535, discardld 51c22194d, gorgons 5e85563ad. Stage in a second worktree while int11a builds.
- Parent decisions sent: every self-target prune (LotV -2/-6, Liliana Vess +1 DLD-2, Consuming Vapors DLD-5) defaults
  OFFERED until USER agrees; MTG_DUEL_NC_KEEPCOND default ON per USER ruling "Mulligans must be taken into account when
  modelling the opponent's hand" (4x-nckeep = defect check only).
- Questions explained to the USER in chat 07:00Z; not-questions dropped (duel-only, A/B method, -6 pile, retrace fix,
  phase-1-2 Dig, 8R-4, IC-5; fetchhold EOT tie waits on A/B 2047/2048).

## 2026-12-28 ~08:55Z -- USER rulings (self-target prune, CPU priority, basics clarification)
- USER verbatim: "I don't think we need to target outselves in any of those decks, so we probably should prune them."
  -> LotV -2/-6 (MTG_EDICT_SELF_PRUNE), Liliana Vess +1 (MTG_VESS_SELF_PRUNE), Consuming Vapors self target: prune
  DEFAULT ON. (8R-4 self-target DISCARD was not in that list: stays offered.) TODO int11 successor: flip the defaults.
- USER verbatim: "my top priority for the CPU is to do the decks that are included in our 5 deck test set. I think we'll
  have to gradually work through each." -> int11 landing validation = smoke + regression + a SMALL-SET duel drift check
  only; new-deck duel sanity/reviews deferred, one deck at a time, after small-set CPU work.
- USER basics clarification (verbatim in memory basics-vs-burn-2026-12-26.md): basics vs burn = FETCH targets, an order not
  a hard prune; regular nonbasics played whenever convenient; search decides life. IC-6 / 8R-5 moot. Agent
  a80d5d99 writing wip/duel-basics-order off wip/ctl-int11 (inference only): remove the land-drop prune, fetch target
  restriction -> order. int11 successor cherry-picks it.
- int11d (first full build) running; waiter b6nl0ahpg on burst_int11d.DONE; successor to launch from
  logs/control-decks/int11-handoff.md (wip/ctl-int11b defc0cb84).

## 2026-12-28 ~10:40Z -- small-set focus: review set7 + slow-case root-causing
- USER: "We should be focusing most of our CPU effort on the 5 deck set to get those ready for review and we can hold back
  on landing these if needed". New-deck cast-order/bucket answers: USER late 12-29. int11 landing HELD (no smoke/regr now).
- USER: "I would also like to root-cause any very slow cases for 1v1 and look for heuristic prunes as needed. [...] Your
  goal would be to detemine the cause and ideally suggest prunes we could make. Some of the time I will suggest the prune."
  -> agent duel-slow-cases (Opus): logs/duel/slow-cases.md, sound fixes on wip/duel-slowfix off wip/ctl-int11.
- Finding: bigq backlog ~7,200 small-set duel games; dr_ab1 at ~4 games/h; dr_ab1 median CPU/game 1816 s vs set6 448 s
  (same budgets). Backlog trim proposed to the USER (default: run as is).
- set7 review batch prepared: build/scratch/duel/set7/manifest.json (60 games = 20 ordered pairings x 3 fresh deals,
  seeds +700000, gi 97xx; set6 settings). Runs via prio_run on build/scratch/land1228/bin/mtg once int11e is green,
  with --game-trace-dir; then Opus reviewers (set6-review/BRIEF.md shape).
- int11 successor agent: burst int11e running (tree 8ec5b278d: Delver fix + self-prune ruling ON + basics-order 0fabdfc48).

## 2026-12-28 ~11:20Z -- PRE-COMPACT #6
- RUNNING agents: int11 successor a1948e54f4f00c748 (burst int11e, tree 8ec5b278d = int11b + Delver compile fix +
  self-prune ruling ON + basics-order 0fabdfc48; marker build/scratch/duel/stage3_stack/burst_int11e.DONE; on green ->
  build/scratch/land1228/bin/mtg; NO smoke/regr/games). duel-slow-cases ab5df1710a9088f03 (wip/duel-slowfix: 26d31849c
  MTG_NCK_BOUND sound vote bound, doc 45f74827d logs/duel/slow-cases.md; now implementing P1 counter-replay true-unit
  charge (re-price, EnvOn default ON) + P2 strike-turn snapshot (identity-checked)).
- Slow-case findings: Cyclone-vs-EE forecasts (counter replays = 2/3, charged 2 units vs 35-50k real, 29-31% repeat)
  = 24% of set6 CPU; K-vote cross-eval +0.55-0.67x; dr_ab1 4x = its binary predates Cyclone fix f2e19ae78 (Cyclone
  pairings 4.4-8.3x, others 0.8-1.5x). 22-h game not proven a loop. Quality: int10 7020 r6 Cyclone fetched tapped
  Xander's Lounge holding Toxic Deluge vs animated Opalescence.
- NEXT: int11e green -> write build/scratch/duel/set7/run.job (template: bigq/jobs/10-probe_ctlint5.job; freeze
  cards.json + HEAD into set7/, --game-trace-dir set7/trace, --threads nproc-4) -> prio_run -> Opus reviewers per
  pairing (logs/duel/set6-review/BRIEF.md shape, set7 data, int11 cards.json) + slow-case agent re-ranks on set7
  (tools build/scratch/duel/slowcases/tools/ranktable.py, devsum.py). Next combined build: + wip/duel-slowfix.
- int11 landing HELD (USER). bigq backlog trim = USER Q (default run as is). Cleanup prune still running (b81x83b6b).
- Waiters: watcher b9qzqt57z (claude-watch3.sh 6600; re-arm on exit 75). Cron 853277d7 (2-hourly status).
- OPEN USER QUESTIONS (defaults in force): P3 Cyclone counter-replay threat list (lossy; default OFF; rec threat list);
  bigq backlog trim (rec keep fetchhold/landchoice/winprob/forecast, shrink the rest); new-deck orders/buckets/mulligans
  8R/DC/IC/DLD/GOR (USER answers late 12-29); rootkey exact-tie no-dig order vs Burn; cards4 Jaya minor defaults;
  older list (checkpoint #4 / control-decks-user-questions.md).

## 2026-12-28 ~12:30Z -- int11e red (11), int11f in flight with slowfix + fetchfix folded in

- int11e (8ec5b278d) build=0; tests were useless: Dig Through Time carried an unparsed "Delve" keyword (cards4) ->
  fixed fba917540 (keyword dropped; delve is param-modelled like Treasure Cruise). Rerun: 6169 cases, 11 failed (all
  phase-2 tests never built before): 9 test-side fixes + Wave linked-exile test change (Gorgons b23579387 engine rule)
  + Reaper of the Wilds "(opp)" cross-side defect (also on wip/ctl-gorgons). Handoff logs/control-decks/int11-handoff2.md
  (b4130dcbe).
- Third integrator running: Reaper fix + cherry-pick wip/duel-slowfix (NCK_BOUND on, P1 CTR_REPLAY_CHARGE on, P2
  CTR_RESUME off + verify) + wip/duel-fetchfix (24c65653b, WP21 (c)/(b) keep non-dominated untapped-capable targets;
  fixes the int10 gi7020 Xander's Lounge misplay; small set: only Cyclone affected) -> burst int11f -> binary to
  build/scratch/land1228/bin/mtg -> P2 identity verify on the Cyclone-vs-EE repro.
- Slow-case doc complete on wip/duel-slowfix (ba185404d): game 7020 Cyclone forecasts of EE 2727 s wall, 87% counter
  replays + removal alts; P2 saves ~24%; P3 strike tally Grove 27, Presence 20, Wild Growth 13, Wave 12, Opal 9,
  Sprawl 8, EE 5, Idyllic 4, Exploration 2, O-Ring 1.
- NEXT: int11f green -> freeze binary/cards.json/HEAD into build/scratch/duel/set7/ (mtg.kab), rename
  bigq/jobs/17-set7.job.pending -> .job, run via prio_run -> Opus reviewers per pairing (set6-review/BRIEF.md shape)
  + slow-case re-rank on set7.
- Open USER Qs added: Q1 NCK bound may stop scoring <pass> once it provably cannot win the vote (8.1% -> 16.4% of
  stage 2; default: pass always fully scored); WP21 (c) full dominance fold incl. life/basic-ness when unpressured
  (default no: only the untapped axis restored).

## 2026-12-28 ~16:40Z -- set7 reviewed (8/10), int12a green, winprob A/B on int12a running, 4 fix agents

- int11g (8717f760e) green 6173/6173 = int11 + Reaper fix + slowfix (NCK_BOUND on, P1 on, P2 off; P2 identity verify
  10/10 same=1) + fetchfix. Binary build/scratch/land1228/bin/mtg; wip/ctl-int11 40db5ef21.
- set7 (60 games, prio_run 17-set7) ran on int11g; 57/60 at 16:25 (EE-Cyclone / EE-MBurn tail). Reviews in
  logs/duel/set7-review/<Pairing>.md: Cyclone-Stompy, Merfolk-Stompy, MBurn-Stompy, Cyclone-Merfolk, MBurn-Merfolk,
  Cyclone-MBurn, EE-Merfolk, EE-Stompy done; EE-Cyclone, EE-MBurn pending (next_pairing.sh dispatcher,
  set7/dispatched.txt).
- Vote/unpayable root causes fixed on wip/duel-fetchfix 4ed09bb76 (cc9f83cb2): RootKey encodes every pinned root
  decision; vote never drops an own-view line or <pass> (hard rule); DuelLandTimingFold verifies the twin pays;
  MTG_DROPPED_LOSES_TIE on. int12a (ctl-int11 tree fast-forwarded to 4ed09bb76) green 6175/6175. 6 repro games in
  build/scratch/duel/int12a_rep (winners unchanged); verifier agent writing set7-review/VERIFY-int12a.md.
- winprob A/B re-run on int12a: bigq/jobs/18-winprob_int12.job via prio_run (16:25Z), 600 jobs, dir
  bigq/winprob_int12; old 201 moved to bigq/held/. Report: duel-winprob/ab/report.py <dir>.
- Fix agents (inference only, shared brief logs/duel/set7-review/FIX-BRIEF.md, branches wip/s7fix-<group> off
  wip/duel-fetchfix): tera (Terastodon prune/targets, Image copy + FoV pitch model gaps), burn (opponent-turn combat
  windows, Blaze self-target, target ties, Vial ambush attacks, trace gaps), exec (2c executor idles on unexecutable
  plan; Utopia Sprawl enchant-Forest SBA; Wave fading log), cyc (Brainstorm v300 vs Ponder played, put-back vs walk,
  EOT cantrips, Wraith timing, last-Cyclone cycle data for USER).
- Pending groups: vote noise (one non-monotone nw world flips Stompy to pass, EE-Stompy 01), all-in 0% attack
  (Merfolk-Stompy 01 seq 43), EE items after EE-Cyclone/EE-MBurn reviews (Wave counter reserve = existing lever
  MTG_DUEL_WAVE_RESERVE_AHEAD, Opal-over-Wave), slow-case re-rank (Stompy forecasting EE = 85-97% of its CPU).
- NEXT: fold s7fix-* into int12b -> build -> unit tests -> repro games -> next review set.
- New USER Q: Cyclone cycler rule -- also forbid cycling the LAST Cyclone? allow one Wraith dig when a held Cyclone is
  one land short? (default: rule unchanged).

## 2026-12-28 ~18:50Z -- PRE-COMPACT #7 (authoritative resume point)

RUNNING
- int12c build: tree .claude/worktrees/ctl-int11 on branch wip/ctl-int12 (code e16d3273f, docs tip e9626f952, pushed);
  burst4 marker build/scratch/duel/stage3_stack/burst_int12c.DONE (was 226/664 at 18:37, jobs=4). Waiter bggfxz7yz.
  Handoff logs/control-decks/int12-handoff.md (in that tree). int12 = int12a (wip/duel-fetchfix 4ed09bb76) +
  s7fix-exec/burn/tera/cyc/vote + duel-deathrank (D-7 DEATH_RANK ON) + duel-ahprune (D-6 ATTACK_HOLD ON) -- both USER
  rulings were MISSING from the combined tree until now (set7 + int12a ran without them). Vote tie order (nck::Pick):
  DR death turn > land key > dropped cast > wasted life > candidate order.
  New default-ON flags: DEF_HAND_FOV, WAVE_MEASURED_TIE, DUEL_CHOOSER_K, FS_DROPPED_LOSES_TIE, NCK_DROPPED_LOSES_TIE,
  NCK_WASTED_LIFE_TIE, NCK_RESCORE_NW (x4, 2 cells). OFF levers: DUEL_VIAL_AMBUSH (lossy; needs Merfolk A/B),
  NCK_RESCORE_OWN, NCK_COMMON_FIDELITY, AH prune levers.
- winprob A/B on int12a binary: bigq/jobs/18-winprob_int12.job via prio_run (started 16:25Z), dir
  bigq/winprob_int12 (68/600 at 18:37); waiter bhmmkzvsb on 18-winprob_int12.DONE. Report:
  python3 build/scratch/duel-winprob/ab/report.py build/scratch/bigq/winprob_int12 . (BASE arm sets DEATH_RANK via
  manifest flags; int12a has no ATTACK_HOLD default -- equal across arms.)
- set7: 58/60; last 2 = EE-Cyclone (SIGSTOPped by the int12c burst; resumes after). Dispatcher waiter b57vd154l
  (next_pairing.sh) -> launch EE-Cyclone reviewer (BRIEF.md + the "already fixed" list as in the EE-MBurn prompt).
- dr_ab1 (bigq 205) paused behind prio_run. Watcher b9n4o0nzt (claude-watch3.sh 6600; re-arm on exit 75).

DONE THIS STRETCH
- set7 reviews 9/10 in logs/duel/set7-review/ (all but EE-Cyclone). VERIFY-int12a.md: vote fix 3 PASS / 1 FAIL (fixed
  by s7fix-vote) / 1 N/A.
- s7fix docs on each branch: logs/duel/s7fix-<group>.md. Deferred designs: docs/design/duel-own-turn-search-gaps-eot-
  and-added-permanents.md (cyc: EOT own-instant digit; forecast cannot see permanents we add this turn) and
  docs/design/duel-forecast-deploy-counterfactual.md (tera: same gap, Image copy) -> ONE implementer later.
- Disk: worktree prune done (100 left); 50 orphan build/wt dirs deleted (123 GB; volume 36%). Tool:
  build/scratch/wt_orphans.py [--delete].

NEXT (in order)
1. int12c green -> cp build/Release/mtg to build/scratch/land1228/bin/mtg.int12; fill int12-integration.md build row,
   commit -f, push wip/ctl-int12. Red -> fix, int12d.
2. Repro games on int12 (pooled batch, like build/scratch/duel/int12a_rep): the repros named in each s7fix-<group>.md
   + rootkey-unpayable.md + VERIFY-int12a.md; verifier agent compares with set7.
3. EE-Cyclone review; then ONE fix agent for the EE/main-2 group from EE-MBurn.md (+EE-Cyclone): Burn main-2 one-pass
   re-check ties (Fireblast T2, Chandra -3 vs +1), @burn slot after combat (prowess / Lavamancer fuel), Magma Jet scry
   ties, EE Wave hitting own EE on lethal turn, off-turn RuledFetchPrune branch offering only Temple Garden, EE
   skipped T1 Wild Growth, Wave targets not logged; plus Wave counter reserve (lever MTG_DUEL_WAVE_RESERVE_AHEAD, OFF,
   needs A/B) and Opal-over-Wave (EE-Stompy).
4. Slow-case re-rank on set7 (Stompy forecasting EE 85-97% of its CPU; S7__EE__MBurn__01 10,286 s; EE-Cyclone tail).
5. Forecast deploy-counterfactual implementer (one agent, both designs).
6. Next review set (set8) on the int12 binary after 1-3; A/B list: winprob (running), P2 CTR_RESUME default flip
   (+P1, Cyclone-EE deals), VIAL_AMBUSH (Merfolk pairings), WAVE_RESERVE_AHEAD (EE).

OPEN USER QUESTIONS (defaults in force)
- Q1 NCK bound may stop scoring <pass> once it provably cannot win (8.1% -> 16.4%); default: pass always scored.
- WP21 fetch rule (c) full dominance fold incl. life/basic-ness when unpressured; default: only untapped axis restored.
- P3 Cyclone counter-replay threat list (lossy); default: none.
- bigq backlog trim; default: run as queued (winprob moved ahead to int12a binary).
- Cyclone cycler rule: forbid cycling the LAST Cyclone? allow one Wraith dig when a held Cyclone is one land short?;
  default: unchanged.
- New decks' orders/buckets/mulligans (USER answers late 12-29). rootkey exact-tie no-dig order vs Burn. Jaya minor
  defaults. Older list in control-decks-user-questions.md.
- Info (not questions): NCK_WASTED_LIFE_TIE ON (narrow; MTG_DUEL_LIFE_TIE stays OFF); NCK_RESCORE_NW ON (budget
  re-price); DEF_HAND_FOV ON (12-13 ruling: model EE's defence); DUEL_CHOOSER_K ON (win% on an existing choice).

## 2026-12-29 ~02:00Z -- int12d green, repro batch running (supersedes PRE-COMPACT #7's NEXT 1-2)
- USER 12-28 evening: "continue autonomously for the next 9 hours or so ... no longer a need to use a lot of usage";
  "the priority being getting the 5 decks to a stage where it passes you review and I can review 1v1 play."
- s7fix-ee (9d0e29a54 -> d69294b60 on wip/ctl-int12): Chandra +1 key + real-card cast, K-sample outcome chooser
  (MTG_DUEL_OUTCOME_K ON), Wave own-target -1, punisher basic beside the ruled fetch, deciding no-win cells, Wave target
  log, MTG_NCK_MAIN2 lever OFF (USER Q). Doc logs/duel/s7fix-ee.md.
- int12c: unit 6198/6199 -> real defect (bound read Agg::surv; exact ties cut). Fixed 637915d5e. int12d GREEN 6202/6202.
  wip/ctl-int12 tip 46c9f370f (pushed). Binary build/scratch/land1228/bin/mtg.int12d.
- RUNNING: int12 repro batch build/scratch/duel/int12_rep (28 jobs = 22 s7fix/rootkey/verify repros + 5 EE repros +
  S7__MBurn__EE__02__M2 with MTG_NCK_MAIN2), prio_run job 19-int12rep (marker jobs/19-int12rep.DONE). winprob A/B
  (pid 3462446) SIGSTOPped by bigq/hold_winprob_for_rep.sh, CONT when 19 is done. set7 last EE-Cyclone game running.
- READY: set8 (build/scratch/duel/set8: manifest 60 jobs S8__, seeds set7+100000, int12d frozen, next_pairing.sh);
  job bigq/jobs/20-set8.job.pending -> rename + prio_run when the repro batch is in its tail.
- NEXT: repro verifier agent (old = set7/trace, new = int12_rep/trace; per s7fix-*.md expectations); EE-Cyclone review
  (set7) -> EE-side items to a new fix agent; set8 per-pairing reviews -> fix loop.

## 2026-12-29 ~05:10Z -- AFTER THE OOM (container restarted ~04:47Z; everything in memory lost)
- Cause: paused big jobs keep their RSS (winprob 13.7 GB + dr_ab1 6.8 GB + set8 + int12 repro tail + a 20-job rebuild;
  swap 12/12). Rule now: sum stopped mtg.kab RSS too; never park big jobs for hours.
- Folded since 02:00Z on wip/ctl-int12 (tip 59a49fd40, pushed): s7fix-ce (14b4a10b9 land-only twin candidates
  MTG_NCK_LAND_TWIN ON; 990075a27 exchange redundant same-counter fold ON + docs/design/duel-counter-hold-value.md) and
  fcost (9686eb736 report; 57b5a4863 S1/S2/S3 sound forecast folds MTG_FCAST_SOUND_FOLDS ON, cpu_ms fields, R1
  MTG_FCAST_CF_CHARGE OFF, R2 MTG_FCAST_TURN_POOL OFF; 59a49fd40 logs/duel/fcost-impl.md).
- RUNNING: int12e build alone (burst4, marker stage3_stack/burst_int12e.DONE). bigq/chain_set8e.sh: green -> freeze into
  duel/set8 + prio_run bigq/jobs/21-set8e.job (60 S8__ + 4 F0__ identity arms with MTG_FCAST_SOUND_FOLDS=0, digests must
  equal their S8__ twins + 2 R12__ leftover int12 repros). Red -> bigq/chain_set8e.HELD.
- Old partial set8 on int12d moved to duel/set8_int12d_partial (5 games). int12_rep: 26/28 (verifier finalizing
  logs/duel/set7-review/VERIFY-int12d.md).
- NOT resumed (memory): winprob A/B (bigq/winprob_int12, 234/600, --resume ok; int12a binary), dr_ab1 (bigq not
  restarted). Resume winprob only after set8, alone.

## 2026-12-29 ~05:45Z -- PRE-COMPACT #8 (authoritative resume point)
- wip/ctl-int12 tip f8d8f09d1 (pushed) = int12e (int12d + s7fix-ce + fcost) + s7fix-v12 (955017c23 Spreading Seas
  aura orphan rules bug; f8fcbfd1a defender-hand FoV model reads every dealt hand; 99f56ac89 Cyclone go-off floating mana
  MTG_CYC_GOOFF_POOL + walk-safe put-back MTG_CYC_PB_WALK_PLAN + count=1 trace; f7577ca60 MTG_IDLE_BEFORE_NEG_WIN order
  only; 0ee62493f MTG_DUEL_LEAF_EOT_BASE; doc logs/duel/s7fix-v12.md). All new flags default ON.
- RUNNING: int12e unit tests (burst_int12e.DONE; ce+fcost check only); int12f build (burst4, burst_int12f.DONE).
  bigq/chain_set8f.sh: int12f green -> freeze into duel/set8 (+ land1228/bin/mtg.int12f) and prio_run
  bigq/jobs/21-set8e.job (60 S8__ + 4 F0__ MTG_FCAST_SOUND_FOLDS=0 identity arms, digests must equal S8__ twins + 2 R12__
  leftover repros). Red -> bigq/chain_set8f.HELD (fix, rebuild int12g, relaunch chain).
- Then: set8/next_pairing.sh waiter -> per-pairing Opus reviewers (logs/duel/set8-review/, brief = set7-review/BRIEF.md
  with set8 paths; "already fixed" = s7fix-*.md + fcost + v12). Check F0__ identity. Verify v12 repros (s7fix-v12.md) and
  CE repros (s7fix-ce.md) inside set8 where deals overlap, else a small repro batch after set8.
- Reviews done: logs/duel/set7-review/{Cyclone-EE.md, VERIFY-int12d.md} (uncommitted, host drive). forecast-cost.md is on
  wip/ctl-int12 (logs/duel/).
- NOT resumed (memory, one big job): winprob A/B (bigq/winprob_int12 234/600, --resume), dr_ab1/bigq. Resume after set8.
- Housekeeping: watcher logs/duel/claude-watch3.sh 6600 (re-arm on 75); status cron 853277d7 (session-only).
- OPEN USER QUESTIONS (defaults in force): EE cast order Calming Verse vs same-turn enchantments (default unchanged);
  MTG_NCK_MAIN2 (OFF, A/B); MTG_DUEL_LEAF_BURN (OFF, A/B vs Burn; needed for the Swiftspear block); EE T1 Wild Growth:
  RESCORE_CELLS=5 vs COMMON_FIDELITY (no change, 3-arm A/B); L1 fewer forecasts (no); P4 stage-2 half budget
  (unchanged); MTG_EE_LANDDROP_P2 (OFF; removes idle pass); + the PRE-COMPACT #7 list.

## 2026-12-29 ~10:15Z -- set8 reviewed, s8fix round folded into wip/ctl-int13 (int13b building)
- Set8 (int12f f8d8f09d1, 66 jobs) done except R12__EE__MBurn__01; all 4 F0__ identity arms == S8__ twins (S1-S3 sound).
  Reviews: logs/duel/set8-review/<Pairing>.md (10 files, host drive, uncommitted) + SLOW.md (CPU: own search 58%,
  forecasts 18%, CF games 17%; EE-vs-Cyclone = 32% of CPU). Briefs: set8-review/BRIEF.md, FIX-BRIEF.md.
- Fix branches (all pushed, syntax-checked only): wip/s8fix-{wwh,block,leaf,life,vote,wave,pin,burn,cyc,stompy,floor,hulk2}
  folded into wip/ctl-int13 in the ctl-int11 worktree (local, not pushed yet). int13a = int12 + block/wwh/leaf/life
  (build ok, tests running); int13b = + vote/wave/pin/burn/cyc/stompy/floor/hulk2 (burst queued 10:12Z).
  Conflict resolutions: CMakeLists test lists (union); TurnSolver FSLineWin (leaf progress tie + life twin, both kept);
  TurnSolver flag block (progress tie + dedup clean rep); DuelChannel DefenderLeaf (exposure/horizon + life floor).
- Still running (inference): wip/s8fix-burn2 (off s8fix-burn), -lazyfc (lazy forecasts), -cycee, -eefov.
- New defaults ON: MTG_DUEL_BLOCK_STAGE, MTG_NCKEEP_RETURN_STAMP, MTG_DUEL_LA_OPP_HOLDBACK, MTG_DUEL_PROGRESS_TIE (USER Q),
  MTG_LIFE_TWIN_TIE, MTG_NCK_RESCORE_FIDELITY, MTG_DUEL_FC_MANA_CF, MTG_NCK_RESCORE_DEEPEN, MTG_DUEL_WAVE_STAGE,
  MTG_RESP_REDECIDE, MTG_DEDUP_CLEAN_REP, MTG_DUEL_LIFE_FLOOR_PROJ, MTG_SAGA_CH1_SCOPE; Hulk freed creature = real cast;
  Trickster opp-shuffle; idle pass value 0; PoP net value; dig loop removed in-window; order-free tutor names.
  New OFF levers (USER): MTG_DUEL_LEAF_EXPOSURE, MTG_DUEL_LEAF_CLOCK_HORIZON (pair with MTG_DUEL_LEAF_BURN),
  MTG_NCK_LIFE_TWIN_POOL.
- Next: int13b green -> repro batch of the fix repros + set9 (fresh deals) with A/B arms for USER levers (MAIN2, LEAF_BURN+
  CLOCK_HORIZON, LEAF_EXPOSURE, FCAST_CF_CHARGE R1, FCAST_TURN_POOL R2) -> reviews -> next fix round. winprob A/B (int12a,
  234/600) parked (stale binary). ONE big job at a time (OOM lesson).

## 2026-12-29 ~12:30Z -- int13c green-built, SET9 RUNNING (authoritative resume point)
- int13a build=0 test=0. int13b build=0, tests running. int13c (= int13b + s8fix-burn2 6 commits + s8fix-lazyfc 95a74775a)
  built rc=0 at wip/ctl-int13 cc9aa4b3f (pushed); its tests are running (burst_int13c.*). Conflicts: AIEngine.cpp neg-tie
  condition (kept both terms), DuelRunner.cpp MakeForecast -> lazyfc FillForecast (took lazyfc, ported int13's mana-creature
  counterfactual block into FillForecast; read via Body()). All 19 ruled/fix defaults verified ON in the frozen tree.
- set8 complete 66/66 (R12__EE__MBurn__01: EE won T6, 16,116 s wall / 11,278 CPU-s -- new slowest game).
- SET9 = build/scratch/duel/set9 (binary int13c, HEAD.txt, cards.json frozen), bigq/jobs/22-set9.job via prio_run,
  launched 12:15:42Z, 20 workers. 100 jobs: 35 R13__ repros (set8 games cited by the s8fix records, same seeds),
  4 R13__*__lzoff identity twins (MTG_FCAST_LAZY=0 both sides; digests must equal the R13__ twins; also fc_made(on) ==
  fc_read(off) per half-turn), R13__EE__MBurn__01__s7seed, 60 fresh S9__ (seeds 104xxxxx, gi 98xx). LPT weights = set8 CPU.
  Generator: set9/mk_manifest.py [extra R13 names] (cycee/eefov EE-Cyclone repros get appended in a later run).
- Uncommitted in ctl-int11 (int13d prep): HeuristicArm slots MTG_DUEL_LEAF_EXPOSURE + MTG_DUEL_LEAF_CLOCK_H6 (per-job arms for
  the A/B). Still running: fix agents s8fix-cycee, s8fix-eefov (inference + single replays).
- NEXT: set9 done -> per-pairing reviews (set8-review BRIEF adapted) + lazyfc identity check + slow-case re-rank; fold
  cycee/eefov + the arm slots -> int13d -> A/B batch (MAIN2, LEAF_BURN+CLOCK_H6 pair and each alone, LEAF_EXPOSURE,
  FCAST_CF_CHARGE, FCAST_TURN_POOL; each arm paired with an int13d control on the same seeds).
- ~13:00Z update: int13b test=1 and int13c test=1 -- the SAME single case (test_duel_s8fix_hulk2.cpp:355, synthetic empty
  plans key as <pass>); fixed test-only in 292e848bb. burn2 + lazyfc's 7 new cases pass. wip/ctl-int13 tip now 292e848bb
  (5eb4a2cc0 arm slots + test fix on top of int13c cc9aa4b3f). set9 running 20/20. eefov pushed f2986539d (item 1a + test),
  replay r2 for item 2 running; cycee (231K tokens, near handoff) replay r2 running. Fold both -> int13d when final.

## 2026-12-29 ~17:50Z -- cycee folded, int13d1 built, abd1 A/B RUNNING beside set9's tail

- **s8fix-cycee DONE** (274K, not resumed): wip/s8fix-cycee 9f9acdd5c..52b47e3e8 cherry-picked onto wip/ctl-int13 ->
  tip **7712f5886** (pushed; tree = merge-tree simulation). Items 1 (MTG_CYCLONE_LTP_LAND, DEFAULT ON, widening of the
  USER's LTP rule -> USER Q) and 3 (walk log) fixed; 2 (Gap C, off-turn walk never casts Ulamog) and 4 (Gap D, end-step
  extra turn ties a cycle-now kill) root-caused in docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md.
- **s8fix-eefov still running** (238K; profiled replay r3 for item 2). Its pushed 240da69ed + f2986539d fold onto
  7712f5886 with conflicts resolved in build/scratch/int13d_sim/ (DuelRunner.cpp: union of lazyfc FcastLazyOn + eefov
  ForecastAltSkipsAsCreature; FillForecast's creature-skip line ported to ForecastAltSkipsAsCreature; CMakeLists union).
  Simulated result 83c98860e. Apply (temp-index recipe) when eefov sends its FINAL report -> int13d2 burst.
- **burst int13d1** (tip 7712f5886): build=0 at ~17:47Z; unit test phase running (burst_int13d1.DONE pending).
- **set9**: 88/100 at 16:37Z, tail (Cyclone/EE games 4-5 h each). Waiter on 22-set9.DONE.
- **abd1 A/B RUNNING** (launched 17:49Z via prio_run, job 23-abd1, beside set9's tail; RSS cap 14): build/scratch/duel/abd1,
  binary int13d1, 360 games = 6 arms x 60 fresh paired deals (seeds 105xxxxx, gi 99xx): ctl, main2 (MTG_NCK_MAIN2),
  burnh6 (LEAF_BURN + LEAF_CLOCK_H6), expo (LEAF_EXPOSURE) on SIDE A ONLY; cfchg (FCAST_CF_CHARGE), tpool
  (FCAST_TURN_POOL) on BOTH sides. Est ~900K CPU-s (~12 h on 20 cores). Waiter on 23-abd1.DONE. Burn-alone / H6-alone
  arms only if burnh6 moves.
- set9 review brief + tools READY: logs/duel/set9-review/BRIEF.md, build/scratch/set9tools (old = set8; diff.py maps
  R13__ -> S8__).
- NEXT: set9 done -> 10 Opus pairing reviewers + lazyfc identity (4 lzoff pairs) + slow re-rank (S9 per-game CPU is HIGHER
  than set8's: EE/Stompy 5330 vs 1747 CPU-s -- check whether that is deals or int13c). eefov final -> fold -> int13d2.
  abd1 done -> per-arm paired win table + CPU, review divergent games (X-3b).

## 2026-12-29 ~21:30Z -- eefov folded (int13d2 built), set9 reviewed (9/10), s9fix round RUNNING

- **wip/ctl-int13 tip e5f3cc098** (pushed) = int13d1 + s8fix-eefov (240da69ed resolved via build/scratch/int13d_sim *.res;
  f2986539d; 16a6a8848). New defaults ON: MTG_DUEL_NC_KEEPCOND_SORTED (sampling fix; broad duel drift),
  MTG_DUEL_FC_ALT_ANIMATED, MTG_EE_WAVE_ATTACK_BACK. OFF lever MTG_DUEL_LEAF_CYCLE_FOV (needs EE-Cyclone A/B).
- burst int13d1: build=0 test=0. burst int13d2: build=0, test phase running. int13d2 binary FROZEN at
  build/scratch/duel/int13d2/{mtg.kab,cards.json,HEAD.txt}.
- **abd1** (int13d1): first launch aborted at its 14 GB RSS cap (rc=137, 20:48Z; 12 games streamed; LPT put all 6 arms'
  EE-Cyclone games in flight together). RELAUNCHED 20:49Z with MTG_RSS_CAP_GB=24 (--resume). Waiter on 23-abd1.DONE.
- **lazyfc identity PASSED**: 4/4 lzoff digests equal; fc_made(on)==fc_read(off) every half-turn. Saving small (~8/56
  forecasts unread per game; cpu -24%/-1.5%/+1.5%/-5.8%).
- **SLOW: Merfolk own-turn search 10-150x on int13c** (S8 vs R13 Stompy__Merfolk__00 r2 B 7 s -> 1,131 s; NC-K agree0 8->7,
  cands 12, extra_units 1.93M). Agent slow-merfolk running (logs/duel/slow-merfolk-nck.md, <=5 lane replays).
  Other: S9__Stompy__Cyclone__01 Cyclone r1 forecast 51 min (dev_ms 3,070,509). Overall R13 vs S8 cpu x1.21.
- **set9 reviews** logs/duel/set9-review/<Pairing>.md: 9 done; Cyclone-EE waits for S9__Cyclone__EE__01 (still running).
- **s9fix round** (FIX-BRIEF logs/duel/set9-review/FIX-BRIEF.md; base origin/wip/ctl-int13 e5f3cc098; <=3 lane replays each):
  rules (Image-Ulamog trigger, Sink vs Wave bounce, Rift Bolt self-face, O-Ring+FoV same target, Terastodon response,
  Seas double target), life2 (twin rule gaps: Wild Growth key, dig lands, pass root, Sink land, Grove upkeep payment,
  Exploration Garden, double Grove, T1 Vents), vote2 (POSSIBLE GREEDY no-win fallback S9__EE__Merfolk__00 seq 38;
  full-line idle -1; unpayable Song; noisy win-turn tie drops land; land-only optimistic bound/main2), deck (fading
  Wave held; Stompy mana-creature blocks; Merfolk free attackers; Burn vs EE lock; Craterhoof into Image; cycler data).
- NEXT: fold s9fix-* + slow-merfolk -> int13e; Cyclone-EE review when set9 ends; abd1 table; next A/B adds
  MTG_DUEL_LANDHATE_NEED, MTG_DUEL_LEAF_CYCLE_FOV, burn-alone/H6-alone if burnh6 moves.

## 2026-12-29 ~22:30Z update (pre-compact)
- **slow-merfolk DONE** (335K, not resumed): cause = s8fix-leaf MTG_DUEL_LA_OPP_HOLDBACK (correct model; Merfolk worlds now see
  T5 kills -> disagree -> NC-K completeness round). Merfolk-off-holdback replay: 2,508 s -> 118 s. Round overshoots its
  720K pool (1.37M), 59% duplicate sweep variants. wip/slow-merfolk f86266ada2 + 1ce5c3570e (syntax only):
  (a1) MTG_SWEEP_AXIS_ENGINE_GATE DEFAULT ON (sound fold; unit test OWED) -> fold into int13e;
  (b) MTG_NCK_COMPLETENESS_PRICE DEFAULT OFF (re-price, inert at unlimited) -> next A/B (needs heurarm slot?).
  (a2) duplicate recognition of excluded plans: designed only. Report logs/duel/slow-merfolk-nck.md (PRIMARY, uncommitted
  -- copy into the int13e fold commit).
- **s9fix-vote2 DONE** (126K): wip/s9fix-vote2 76a2ff0f81, ba747bb3d4, 4b89d2977d. Item 1 NOT greedy (all 316 fallback
  candidates dead; EE dead anyway). Item 2 idle pass 0 at full-line main1/main2/NC chooser. Item 3 MTG_FS_HELD_TIE_END
  DEFAULT ON (also moves GOLDFISH GT for ritual decks Dragonstorm/Hinata -- note at landing). Item 6
  MTG_NCK_SPARE_INSTANT_TIE DEFAULT ON. Items 4/5 no change (5 = "deferred twins" design, needs build + A/B).
  USER Q22: vote key (2) summed win turns -- full key / after exact-tie keys / >=1 turn in >=2 worlds (default no change).
- Still running: s9fix-rules, s9fix-life2, s9fix-deck; abd1 (int13d1, cap 24); int13d2 unit tests; set9 last game
  S9__Cyclone__EE__01 (then Cyclone-EE review with set9-review/BRIEF.md).
- USER Qs added this session: 17 LTP_LAND widening; 18 Wraith/Curator cycler rules; 19 Toxic Deluge goldfish-inert bottom
  vs Merfolk (keep data); 20 LANDHATE_NEED into next A/B; 21 COMPLETENESS_PRICE; 22 vote key (2).

## 2026-12-29 ~23:55Z update (int13e building)
- wip/ctl-int13 tip **233d648319** (pushed) = int13d2 e5f3cc098 + s9fix-vote2 + slow-merfolk (+ its record) + s9fix-deck +
  s9fix-rules (items 1,2,4,5,6; item 3 diagnosis) + sweep-gate unit test + set6 C(3) test fix + s9fix-suspend
  (MTG_DUEL_SUSPEND_KVOTE ON) + s9fix-life2 (items 1-5,7,8; item 6 still on its replay) + s9fix-eecyc
  (MTG_DUEL_LA_ATTACK_MILL ON, Wave begin-combat menu by params, MTG_DUEL_REPLY_LEAVES ON).
  One conflict: life2 x vote2 progress-tie check in TurnSolver.cpp -> kept vote2's `!tie_owed` (covers life_tie); TU syntax rc=0.
- int13d2 units: 6281/6282; the one failure (test_ee_selfharm set6 C(3) control arm) was an outdated CHECK -> fixed e3de838d99.
- Burst int13e launched 23:50Z via **burst5.sh** (= burst4 + MemAvailable job cap in locked mode; jobs=5 beside abd1),
  memguard on ninja 308184. Marker build/scratch/duel/stage3_stack/burst_int13e.DONE.
- set9 DONE (100/100). Cyclone-EE review written (logs/duel/set9-review/Cyclone-EE.md): EE 4-2; Ulamog attack mill decided
  both Cyclone wins (-> eecyc fix); Gap B / Gap D decided games (-> s9fix-cycgap running); slow game
  S9__Cyclone__EE__01 25,488 CPU-s, forecasting EE's turns 67-94% (-> s9slow-cyc running).
- Running: abd1 (int13d1), agents s9fix-life2 (item 6), s9fix-cycgap, s9slow-cyc.
- NEXT: int13e units + repros (vote2, deck, rules, suspend S9__EE__MBurn__01 seq 42, eecyc seeds 10400023/10410023/10400022);
  fold cycgap + slow-cyc + life2 item 6 -> int13f; abd1 table; next A/B adds MTG_DUEL_LANDHATE_NEED, MTG_DUEL_LEAF_CYCLE_FOV,
  MTG_DUEL_LEAF_MANA, MTG_NCK_COMPLETENESS_PRICE.
- New USER Qs: 23 (EE tutor fading-Wave: 1 counter on opp turn?), 24 (LTP fetching Emrakul w/o cycler), 25 (curator_spare
  with two Curators), FoV bottomed vs Cyclone (keep data).

## 2026-12-30 ~00:40Z update (pre-compact)
- int13e burst (233d648319) still BUILDING (burst5, jobs=5, memguard log build/scratch/int13e_sim/memguard.log); waiter on
  burst_int13e.DONE. abd1 36 games. Watcher re-armed.
- DONE agents: s9fix-life2 (+4f3b9c300d item 6 analysis/trace; item 6 repro = S9__Merfolk__EE__02 r4 B with
  MTG_LIFE_TWIN_TRACE=1; item 5 MTG_UPKEEP_SPARE_AURA_HOST is NOT duel-only -> goldfish Aura decks move, note at landing),
  s9fix-cycgap (6df8fc486d Gap B MTG_DUEL_FC_ADD_CF ON -- CPU cost unmeasured, A/B =0 vs =1 on Cyclone-EE; c2b8d45e89 Gap D
  MTG_DUEL_GAINED_EXTRA_ROUND ON (turn-label model fix); 35a9c91ff4 record).
- int13f fold plan (AFTER the int13e build finishes -- never edit the tree mid-build): cherry-pick 4f3b9c300d, 6df8fc486d,
  c2b8d45e89, 35a9c91ff4 onto int13e tip. HeuristicArm.h conflicts (enum + kNames tail): UNION, same order in both places:
  DUEL_SUSPEND_KVOTE, DUEL_FC_ADD_CF, (DUEL_GAINED_EXTRA_ROUND). Sim script build/scratch/int13e_sim/sim.sh.
- Running: s9slow-cyc (Cyclone forecast cost). Then fold it too.
- Repros owed on int13e: eecyc seeds 10400023/10410023 (gi 9822), 10400022 (gi 9821, STOP_AFTER_ROUND=10); suspend
  S9__EE__MBurn__01 seq 42; vote2 S9__Cyclone__Merfolk__00 r4 A, S9__Stompy__MBurn__01 seq 47; life2 list in s9fix-life2.md.
- USER Qs added: 26 (EE second Sterling Grove tutor for a card already on top: lossy prune, not implemented);
  24 extended (LTP: known Emrakul on top -> fetch Wraith?). FYI: Gap D labelling taken as a model fix (ON).

## 2026-12-30 ~07:10Z -- int13e green, int13f built, USER rulings
- int13e (233d648319): build=0 test=0 (6307/6307). Binary frozen build/scratch/duel/int13e/. Repro agent (int13e-repro)
  running in the lane -> logs/duel/int13e-repro.md.
- **int13f** = wip/ctl-int13 tip **6509ff0033** (pushed) = int13e + life2 4f3b9c300d (trace) + cycgap 6df8fc486d/c2b8d45e89/
  35a9c91ff4. HeuristicArm.h union: DUEL_SUSPEND_KVOTE, DUEL_FC_ADD_CF, DUEL_GAINED_EXTRA_ROUND. Tree == sim 553854cb50.
  build=0 (06:19Z), unit tests running; binary frozen build/scratch/duel/int13f/. Ruled defaults grep-verified ON.
- Worktrees removed: s9fix-life2/-suspend/-cycgap; s9fix-eecyc partially (9p EPERM; unregistered, dir remains; branch pushed).
- abd1: 87/360 (EE games 5+ h each; ~1 day left).
- **USER 12-30 rulings:** (1) land the small set only after an agent review round shows no game-deciding defects;
  (2) MTG_FS_HELD_TIE_END + MTG_UPKEEP_SPARE_AURA_HOST apply everywhere (goldfish GT moves accepted at landing; candidate
  to normalize to phase-1-2 later; root-cause any game they make slower, as usual); (3) MTG_DUEL_PROGRESS_TIE ON confirmed;
  MTG_CYCLONE_LTP_LAND: limit to 1-2 lands, consider Seething Song (agent ltp-narrow, wip/ltp-narrow);
  MTG_EE_TUTOR_FADING_WAVE stays ON; sure-draw vs likely-loss: USER suspects horizon/turn-limit artifact ("an actual draw
  should be very very rare") -> agent dr-horizon (wip/dr-horizon, logs/duel/dr-horizon.md).
- NEXT: int13f units -> cycgap repros on int13f; fold s9slow-cyc, ltp-narrow, dr-horizon (if a fix) -> int13g; set10
  review on int13g when abd1 frees the box; then the next A/B (LANDHATE_NEED, COMPLETENESS_PRICE, LEAF_CYCLE_FOV,
  LEAF_MANA, FC_ADD_CF cost).

## 2026-12-30 ~08:40Z -- abd1 STOPPED (inert arms), cost ledger, int13g simulated
- **abd1 stopped** (own experiment; rc=143 at 112/360). main2/burnh6/expo/tpool byte-identical to ctl on all 16-17 paired
  deals; a traced main2 replay (build/scratch/abd1_chk, MTG_NCK_TRACE=1, 4 rounds) printed NO [wp-k] line -> the MAIN2
  plateau path never runs in that config (gate: wp_k>1 && duel_hex_search && blindsearch::On() && !NoopOn && !rollout).
  cfchg: 5/16 differ, CPU 0.963x, side-A wins 8 vs 9. Lesson: verify each arm FIRES (trace) before a big A/B.
- **Cost ledger** logs/duel/cost-ledger.md (wip/duel-cost 7fc68b8ed6): set9 CPU = NC-K stage 2 39%, CF forecast games 24%,
  worlds' searches 21%, main forecasts 11%, windows 5%. set8->set9 same-deal growth only 1.21x (rest = deal mix).
  **MTG_DUEL_FC_ADD_CF ~2x** on R13__EE__Stompy__01 r1-2 (2,127 vs 1,111 CPU-s) -> agent addcf-bound (wip/addcf-bound).
  Prunes P1 block-search charge, P2 completeness price, P3 CF charge (+CPU price, zone fold), P6/P7 re-score ceilings.
  USER knobs: K=4 (~-50% CPU; old A/B K8 +1.1pp se 1.2), turn budget 100->50, fewer forecasts than worlds.
  Cost gate proposal: 6 fixed set9 repros cut early, flag on/off same binary.
- **dr-horizon**: 'never dies' = alive at the round-15 cap (cap == search horizon); 1/231 games hit the cap, 0 real draws;
  decking-as-alive bug fixed d6306a2179 (MTG_DECKED_IS_DEATH ON). Projection fix (alive-at-horizon graded) = USER Q, design
  in logs/duel/dr-horizon.md.
- **ltp-narrow** 92ab65d44f: MTG_CYCLONE_LTP_LAND_NARROW ON (<=2 lands: best castable-now land; + free twin if shock),
  MTG_CYCLONE_LTP_LAND_SONG ON (Song never slower than the land). Moves goldfish Cyclone too.
- **s9slow-cyc DONE** (366K): MTG_DUEL_CF_ZONE_FOLD ON (sound, ~7.5% of S9__Cyclone__EE__01), MTG_FCAST_CPU_PRICE OFF
  (re-price), MTG_DUEL_CF_TRACE; designs D1-D4; latent TT gap (Emrakul/Ulamog gy shuffle has no gy-reader bit).
- **int13g simulated** on int13f 6509ff0033: s9slow-cyc (82f9e73b45 f371f756c4 e936a06083 035b385eac 95ee3d9d4f 4a14bb5688;
  DuelLandForecast.cpp union ADD_CF + zone fold; HeuristicArm union) + ltp-narrow 92ab65d44f + dr-horizon 754ba137ff
  d6306a2179. Sim final 42f2649028 tree 745804af9e. Resolutions/tools build/scratch/int13g_sim/ (apply.sh, blobmerge.sh,
  union.py, r.cpp, ha1-3.r). Apply after int13f tests finish (+ addcf-bound when done, or int13h).

## 2026-12-30 ~09:35Z update (pre-compact)
- **int13g** = worktree .claude/worktrees/ctl-int13g, branch wip/ctl-int13g (pushed; tree 745804af9e == sim) = int13f +
  s9slow-cyc + ltp-narrow + dr-horizon (decking). burst_int13g: build=0 09:21Z; unit tests running (1 core). Waiter on
  burst_int13g.DONE. memguard log build/scratch/int13g_sim/memguard.log.
- **int13f unit tests SUSPECT HANG**: mtg-test pid 411847 (ctl-int11) running 3h+, output silent since 08:19 after Cyclone
  [exec-drop] seed=21 lines (Street Wraith/Curator). gdb cannot attach (ptrace_scope). Compare with int13g's test run (same
  code + more): if int13g passes that point, int13f's is contention; if it stalls at the same place, find the test
  (likely test_s9fix_cycgap.cpp or a Cyclone test; FC_ADD_CF?) and root-cause before set10.
- **int13h fold list** (onto int13g, after its tests): wip/addcf-bound 550cc42de0 (MTG_DUEL_FC_ADD_BLIND ON sound fold,
  ~4% Burn only; MTG_DUEL_FC_ADD_CF_CHARGE OFF re-price); wip/nowindow 44a6f6152c (MTG_DUEL_FETCH_RESPONSE_PUBLIC_PUT ON:
  under nc the responder's public spell copy has tutor_target wiped, so item 5's @TD pin check never fired; trace
  MTG_DUEL_FETCH_RESP_TRACE; repro build/scratch/nowindow/run.sh); wip/tiefix (agent RUNNING: double Worldly Tutor on the
  NC-K agreement path + Burn T2 Fireblast main-2 tie). Expect HeuristicArm tail conflicts: union (int13g_sim tools).
- **int13e repros** (logs/duel/int13e-repro.md + -handoff.md): FIXED life2 1/2/4, rules 2; NOT FIXED vote2 6 (-> tiefix),
  rules 5 (-> nowindow); suspend not reached. Lane job (box_lane pid 369390; groups late/m4/m6 under
  build/scratch/int13e_repro/) still running; waiter on pid 369390. When done: FRESH agent from the handoff file.
- **addcf-bound finding**: FC_ADD_CF's ~2x cost on EE-Stompy is real work (27/29 addition games change EE's play); only a
  budget charge reaches it. Strategic point put to USER: turn budget 100 ms does not bound CPU because forecast/CF work is
  uncharged or ~1/16-priced -> charge levers (FCAST_CF_CHARGE, FCAST_CPU_PRICE, FC_ADD_CF_CHARGE, block-search charge).
- **Open USER Qs (new, defaults in force)**: (a) charge forecast work at CPU-calibrated price so the turn budget bounds CPU
  (default: build + measure, OFF); (b) WITHDRAWN 12-30 (K=4 contradicts the USER 12-20 lean toward MORE worlds; see 12-30 K note below); (c) turn budget 100 vs 50 (default
  re-check); (d) dr-horizon projection fix (default build OFF, look in set10); (e) LTP Song ON now vs A/B (default ON);
  (f) LTP 2nd land = shock's free twin (default yes). Earlier list 5-26 unchanged.
- Rule adopted: every A/B arm must be shown to FIRE (traced replay) before launching; every fold gets the cost-gate panel.
- Waiters: b3vmpxqkx (int13g DONE), b0cfy3rxl (repro lane pid), watcher bpxr6p0ln (claude-watch3 6600; re-arm on 75).
  Cron 853277d7. Agent running: tiefix.

## 2026-12-30 ~10:00Z update
- **Unit-test "hang" = slow duel tests, not a loop** (int13f/int13g identical): per-test timing of the stall range on int13g
  (build/scratch/testhang/out.txt, 1 core, uncontended): `Duel human side: the defender's decisions...` 393 s (207 s with
  MTG_DUEL_FC_ADD_CF=0), `...all-pass human...` 204 s, `counter replay resumed...` 114 s, `library reader's forecast` 83 s,
  `Duel human side over the split` >11 min and counting. gdb (launched as parent; ptrace_scope=1 allows a child) sample: the
  side thread inside PlayForecast -> RunDuelTurn -> FullSearchLine (a forecast game's own search). At the tests' 5 ms budget
  the uncharged forecast/CF games dominate -> the same "turn budget does not bound CPU" issue as the review games. int13f's
  and int13g's full runs were killed (superseded by int13h's).
- **int13e repro lane stopped by me** (its binary is stale); the 10 unfinished games + the new fix repros go into set10 as
  R14__ jobs on int13h.
- **int13h** = worktree .claude/worktrees/ctl-int13h, branch wip/ctl-int13h (pushed) = int13g 098f9e8f5a + tiefix
  b0027f0e7a + nowindow d150815d74 + addcf-bound b6ff06b22b (conflicts: HeuristicArm tail union; DuelLandForecast.cpp zone
  fold + blind fold kept, ChargeForecastCf = addition-charge gate + FCAST_CPU_PRICE; DuelRunner.cpp both zone_blind and
  add_blind set; resolutions build/scratch/int13h_sim/r.*) + cbc5cf68f7 per-job duel "stop_after_round" + 0c6c1f2100 heurarm
  slots for FC_MANA_CF / SWEEP_AXIS_ENGINE_GATE / CF_ZONE_FOLD. burst_int13h building (jobs 14, started 09:55Z).
- **set10 prepared** (build/scratch/duel/set10/: mk_manifest.py, manifest.json, run.sh): 40 S10 fresh full games + 16 R14
  cut-early fix repros + 62 P__ cost-gate panel jobs (6 set9 repros x 10 arms: ctl, addcf0, manacf0, holdback0, kvote0,
  sweepgate0, zonefold0, addblind0, price1, charge1; + FC_ADD_BLIND identity pair on R13__EE__MBurn__01 r2). Est 61 CPU-h,
  ~3-4 h on 20 workers. NEXT: build=0 -> freeze mtg.kab + cards.json into set10/ + HEAD.txt -> targeted unit tests
  (tiefix, addcf_bound, landchoice, cyclone_phase5, nck) -> launch run.sh (nohup setsid; box locks) + waiter on set10/DONE.
- **10:44Z: set10 LAUNCHED** on int13h (frozen set10/mtg.kab, HEAD.txt 0c6c1f2100): nohup setsid run.sh (box locks), mtg.kab
  pid 483077, 20 threads; DONE marker set10/DONE; waiter armed. Targeted units 56/57 (the one failure = test_tiefix_spare
  asserting its slot is the enum tail; fixed in 60be9a4cce, test-only). burst_int13h full unit run going (1 core; expect
  hours: duel human/split tests are slow, see 10:00Z). Ruled defaults grep-verified ON in int13h.

- **12-30 K note (USER asked why K=4 was back):** K=4 was a cost-ledger agent's suggestion (old K4-vs-K8 A/B +1.1 pp for
  K8, se 1.2) that I copied into question (b) without checking the USER's own direction. WITHDRAWN. The USER (12-20) leaned
  toward more worlds so 1-2 bad samples cannot derail play; the K census found 43% of sample-decided picks flip with 1-2
  samples. The USER-approved (12-22 Q7) K 8/12/16 paired A/B (build/scratch/duel/int/kab, old int binary) is PAUSED at
  455/600 since 12-26. Interim, 150 complete triples: EE wins K8 57 / K12 56 / K16 58; by opponent Stompy 10/11/14,
  Merfolk 5/9/7, Cyclone 31/26/28, MBurn 11/10/9 (Cyclone favours K8, Stompy/Merfolk more K; all within noise).
  Cost work stays on prunes/re-prices (P0-P7), not on cutting K. Default: resume the K A/B to 600 when set10 frees the box.

- **12-30 owed fix (land timing, held-up mana):** `DuelLandTimingFold` drops a shock's untapped entry when the tapped twin
  makes the same OWN-TURN actions, so mana held up for the opponent's turn does not count (Cyclone: Steam Vents + Remand
  or Brainstorm in hand enters tapped). Fix: keep pay when an instant-speed card in hand becomes castable before our next
  untap only with the untapped land. Added to the set10 review checklist (look for Cyclone passing with Remand up and a
  tapped shock). Goes in int13i with the review fixes.
  - USER addition, verbatim: *"Actually if we are holding mana up and have a fetch we probably should not crack it until
    we commit to casting the spell."* Fix scope:
    * (a) A held fetch counts as held-up mana. The land-timing fold keeps the fetch uncracked, and the response window
      cracks it only as part of paying for the instant (crack -> untapped basic, or shock with 2 life paid -> tap).
      VERIFY FIRST that the response window's payment can crack a held fetch. If it cannot, that is the core of the fix.
    * (b) The end-of-opponent's-turn crack (DuelRunner EOT crack, into a TAPPED land) runs only after our last chance
      to cast the held instant that turn, e.g. an end-step Brainstorm. A crack before that cast must never strand it.
    * USER, verbatim: *"Because, for example, if you hold up mana for Remand and your opponent casts nothing or nothing
      relevant then you would probably let the land enter tapped or use it to cast something else in which case you
      might need a different land."* So the crack target is chosen at crack time, for whatever we actually cast. If
      Remand is not needed, the existing end-step crack searches the target and lets a shock enter tapped for free
      (or holds). If we cast something else (Brainstorm), we fetch the land that spell needs.

### 12:52Z pre-compact status
- set10 running (pid 483077, 10/118 played, 20/20 workers). Waiter bivypihcf on set10/DONE. NEXT on DONE: cost panel
  report, R14 repro checks, S10 per-pairing agent reviews (add the held-up-mana / tapped-shock-with-Remand item to the
  checklist).
- int13h full unit run (burst5 pid 470535, mtg-test 482341) is inside "Duel human side over the split": one thread
  has been busy for over 50 CPU-min at Cyclone vs EE seed 21 T5, the same spot where int13f/g went silent. My int13g timing
  run of that test (silent for 2 h+) was killed. A diagnosis is in the lane: build/scratch/testhang/gdb_split.sh runs that
  test alone on int13h under gdb and samples all stacks at 40/45/50/60 min into gdb_split.txt (DONE marker gdb_split.DONE;
  waiter bp299q28f). If the samples show one repeating frame with no progress, it is a loop: root-cause it, and the
  int13h unit run may be killed under the proven-loop exception. If they show forecast search progressing, the cost is
  uncharged forecast work; then the remedy is the charge levers or a smaller test.
- Watcher claude-watch3 re-armed (bejaslui3). K 8/12/16 A/B paused at 455/600, to resume after set10.
- 12-30 USER design direction is recorded in docs/design/duel-heuristic-prunes.md (end sections) and memory
  duel-k-no-fewer-worlds-2026-12-30.md: K>=8 floor; shared prune categories with per-card punisher tags plus severity;
  stall test; EE breakpoint 5 / taper 6; land order vs punishers; held-up mana and held fetches (fix owed, int13i).

### 13:50Z status
- gdb_split verdict: NOT a proven loop. 4 samples (40/45/50/60 min) all in SideThread -> FillForecast -> PlayForecast ->
  RunDuelTurn -> TakeTurn -> FullSearchLineHybrid -> FSLineWin -> SimulateToEnd -> SolveWithLookahead, different leaf each
  time: a very large amount of forecast-game work at Cyclone vs EE seed 21 T5 (int13e passed the whole suite; int13f+
  stall). Root-cause agent running (worktree int13i-split, branch wip/int13i-split, scratch build/scratch/splithang/).
- int13h burst unit run (my experiment) killed (test=143); re-run in the lane minus that one test:
  build/scratch/int13h_unit/{run.sh,test.out,test.rc,DONE}.
- Held-up mana fix agent running (worktree int13i-heldup, branch wip/int13i-heldup).
- USER 12-30 rulings on counterspell opponents (hold-land option, tax margin, three anti-counter routes, Cyclone = 4
  Remand so force it, bait only with the key spell, tapped-out windows) recorded in duel-heuristic-prunes.md; they are
  set10 review criteria.

### 14:45Z status
- Split-test root cause (agent, record build/scratch/splithang/): NOT a loop. The addition counterfactual
  (MTG_DUEL_FC_ADD_CF, a3fb63db74, int13f) plays one whole UNCHARGED forecast game per distinct set of our added
  non-creature permanents; EE's enchantment combinations make that huge. Cyclone vs EE s21 act=1 d1 b5: 1,031 s default
  (5 main + 91 addition games, 6.26M units) vs 73 s with ADD_CF=0 (identical digests in that game) vs 280 s with
  ADD_CF_CHARGE=1 (digests change; decisions collapse after the first read). Fix 55a2050531 (wip/int13i-split): new lever
  MTG_DUEL_FC_ADD_CF_AFFORD (default OFF, heurarm slot): an addition read plays only if the decision can afford it
  (inert at unlimited budget); the split test pins it ON. Default choice (uncharged / CHARGE / AFFORD) is a USER call
  after an A/B on Cyclone-EE and EE-Stompy; set10's addcf0/charge1 panel arms give the first numbers.
- Combined branch wip/ctl-int13i = int13h + e4ad81c607 (held-up mana) + 3ca004b6f3 (AFFORD, cherry-pick of 55a2050531),
  worktree .claude/worktrees/int13i-heldup. burst5 build+test launched 14:43Z (set10 SIGSTOPped during the build).
  Markers build/scratch/duel/stage3_stack/burst_int13i.*. Held-up agent handoff:
  .claude/worktrees/int13i-heldup/logs/duel/int13i-heldup-handoff.md (tests not yet run; label assumptions may fail).
- Tool: build/scratch/splithang/clone_build.py clones a built tree's build dir with rewritten paths for fast incremental
  builds of a new worktree (8 targets in ~8 min on one slot when headers are untouched).

### 22:55Z status
- int13i fixes, commit 240fc0995b on wip/ctl-int13i (pushed). (1) The held-up 2-life test case: the expectation was
  wrong (no pin exists at 2 life). (2) NEW DEFECT FOUND + FIXED: the per-thread flag g_searched_play is set only by the
  AIEngine ctor / SetSearchSettings, not by an engine copy; PlayForecast and the SearchVariants/SearchBoundary scratch
  games play an engine copy on REUSED pool threads, so their flag-gated paths (cantrip-first, the land-timing fold's
  shock deferral, ...) read whatever that thread's previous game left. Duel results therefore depended on thread history
  (two identical in-process duels in one process differed). Fix: SearchedPlayScope from the playing engine's depth.
  Consequence: set10 (int13h) games are thread-history-dependent; a repro may not replay byte-identically on int13i.
- Full unit suite on int13i 240fc0995b running in the lane: build/scratch/int13i_unit2/{test.out,test.rc,DONE}.

### 12-31 USER directive: human-playable speed
- USER, verbatim: *"One thing that we absolutely need to deal with is those super slow games. The duel running needs to
  be fast enough for a Human to play against at minimum. That means it cannot take several hours to play 1 game."* and
  *"So this means we are lacking necessary prunes."*
- set10 cost panel (2 rounds, budget 20 ms/decision): Cyclone-EE 00 ctl 166 min wall (ADD_CF=0 64, CF_CHARGE=1 28);
  EE-Stompy 01 ctl 367 (ADD_CF=0 58, CF_CHARGE=1 99, OPP_HOLDBACK=0 109); Stompy-Cyclone 01 6-13 for every arm.
  Folds sweepgate/zonefold/manacf/kvote/addblind: identical digests, ~no CPU change.
- Speed agent launched on wip/duel-speed (base wip/ctl-int13i): per-decision CPU vs budget breakdown, the human-play
  path's settings and wait, a budget-faithful bundle (AFFORD, CF_CHARGE+CPU price, P1 block-search price, P2, P6),
  panel ctl vs bundle in the lane, a proposed human-play target and the remaining prune gap. Scratch
  build/scratch/duel-speed/, handoff there.
- 00:30Z 12-31: int13i 240fc0995b full unit suite 6336/6336 PASS (1 core, 1.6 h; build/scratch/int13i_unit2/).
  int13i is the base for the set10 review fixes and the speed work.

## 01:30Z 12-31 status
- Speed agent stopped at handoff: wip/duel-speed 360278a7ed (levers MTG_FCAST_AFFORD, MTG_FCAST_POOL, MTG_DUEL_BLOCK_PRICE,
  MTG_NCK_RESCORE_BASE_CEIL, MTG_DUEL_DCOST; all default OFF, inert at unlimited budget). Handoff
  build/scratch/duel-speed/handoff.md. Panel batches running in the lane: panelA ctl (pid 649828), panelB bundle (649997),
  panelC bundle+pool (chainC.sh 651964 after build 651900). Waiter build/scratch/duel-speed/wait_panels.sh.
- Findings: slow EE decisions are ~98% uncharged addition-CF forecast games (EE-Stompy 01 R4: 7,946 s, 86 s with ADD_CF=0).
  Bundle on the human route: ~90 s typical / 180 s worst per AI decision (target <=10 s / <=60 s). Remaining: main forecasts
  (8/decision, uncharged), own-search per-unit cost 6-25x reference (perf profile owed), opponent-aware prunes (lossy, USER).
- New agent: parallel K worlds on the human route (identity class), branch wip/duel-parworlds from wip/duel-speed.
- set10: 93/118 at 01:11Z.

## 06:10Z 12-31 status
- USER 12-31: no 20 ms for 1v1; target = not notably slower than a human (wall); determinism required. Recorded in
  duel-heuristic-prunes.md with 16 prune proposals awaiting USER feedback.
- wip/duel-speed2 5ab467568f (handoff build/scratch/duel-speed3/handoff.md): identity with levers off PASSES (3 games =
  int13i); determinism audit passes sequentially (AFFORD + pools need fixed per-world shares for parallel). Panel (game CPU /
  worst decision CPU s): EE-Stompy ctl 13107/8622, bundle 726/167, +fcast pool 453/108; Cyclone-EE ctl 6437/2904, bundle
  1826/987, pool 1451/738 (same game, 4.4x less CPU). Vote pool does not bind: priced counter sees 10-20% of duel CPU;
  MTG_DUEL_COMBAT_PRICED built (build3 -> panels E1/E2, waiter wait_e.sh).
- Profile (Stompy-Merfolk ctl): 61% LookaheadOpponentCombat (block search 39%, IncomingDamage 31%), ComputeLordBonus ~42%
  inclusive: static P/T/keywords recomputed per query. New agent: byte-identical memo on wip/duel-memo from int13i.
- wip/duel-parworlds (fdd6096fac+): identity holds 1/4/8 lanes; speedup only 1.65k -> 1.39k s (lanes barely engage;
  completeness rounds are sequential by construction); agent rebuilding with a [parworlds] exit-cause log.
- K A/B resumed beside the set10 tail at 10 threads, nice 19 (kab_resume_tail.sh; waiter wait_kab.sh). set10 111/118.

## 09:30Z 12-31 status
- set10 ENDED 09:00Z by its own RSS cap (rss 20.42G > 20G; 6.6G at the previous heartbeat) with 7 games in flight:
  111/118 done. Unfinished: S10__EE__Stompy__01, S10__Stompy__EE__01, S10__Merfolk__EE__00, S10__Cyclone__EE__00,
  S10__EE__Cyclone__01, S10__Cyclone__EE__01, R14__EE__Stompy__00 (the 22 h+ EE games). Memory spike = open defect
  (one in-flight duel grew ~14 GB fast); root cause owed.
- set10 review launched: 10 Opus agents, brief logs/duel/set10-review/BRIEF.md, outputs logs/duel/set10-review/<Pairing>.md,
  tools build/scratch/set10tools/ (set9tools retargeted).
- Speed: original speed agent final (wip/duel-speed 43f4a94ce6; superseded by speed2-4). speed4 agent: refit + panel R.

## 11:00Z 12-31 set10 review (8/10 in; files logs/duel/set10-review/<Pairing>.md)
Game-deciding (landing bar NOT met):
- Cyclone-Merfolk: Merfolk never deploys/holds Hexcatcher vs Cyclone's 5-land Cyclone (duel-hold-vs-deploy.md, unbuilt; USER
  ruling exists). s9fix-vote2 item 3 (unpayable Seething Song) still present.
- EE-Stompy: S10__Stompy__EE__00 seq 97-100 EE tutors Wave, never casts it (no re-search after tutor) -> agent s10fix-exec.
- Cyclone-Stompy: S10__Stompy__Cyclone__00 seq 66-70 executor casts 2nd Brainstorm vs voted Cyclone+Curator ("no pass
  committed" -> suspected candidates.front() greedy) -> agent s10fix-exec (wip/s10fix-exec).
- EE-MBurn: EE life for nothing (MTG_DUEL_LIFE_TIE OFF, USER lever); Burn suspend valued 0 (s8fix-burn2 2c, USER);
  S10__EE__MBurn__01 seq 61 Wave over Evening (replay owed).
- Merfolk-Stompy: Stompy leaves Mystic in hand at 2 life (main-2 continuation not executed / vote2 item 5); Image copies
  Fyndhorn -> Priest mana -> T3 Terastodon; Merfolk attacks into revealed Craterhoof (forecast misses Hoof pump).
  RULES BUG: duel channel applies opp life events before permanent removals (Elderscale floor survives its sacrifice).
- MBurn-Stompy, Cyclone-EE, MBurn-Merfolk: none certain. Recurring: forecast under-states the opponent's next turn
  (Natural Order, Hoof, revealed EE combo); vote key 2 (summed win turn) decides ties by one world (open USER Q);
  land-only + one-world main 2 (vote2 item 5 unbuilt); Ponder fork (s8fix-cyc 2, USER); Cyclone wastes Remand; skipped
  land drops (R14__EE__Cyclone__02__s8); Searing Blaze held past landfall; Image+Hexcatcher sacrifice (replay owed);
  Light Up the Stage card vanishes at expiry (minor rules).
Pending: EE-Merfolk and MBurn-Merfolk... (MBurn-Merfolk done; EE-Merfolk + Cyclone-MBurn still running).
Agents running: s10fix-exec, duel-memo, speed4 (panel R), parworlds. K A/B 10t nice 19 (wait_kab.sh).
Next: when all 10 reviews are in, group fixes into agents on top of int13i (exec re-search; channel life/removal order;
forecast opponent-turn under-statement; hold-vs-deploy Hexcatcher; vote2 item 3/5), and put USER questions with numbers:
LIFE_TIE, suspend valuation, vote key 2, Ponder fork, forecast settings, prunes list.

## Status 2026-12-31 ~14:30Z (pre-compact)
- Fix branches DONE (not built; inference + syntax-only): wip/s10fix-cyclone, wip/s10fix-merfolk, wip/s10fix-rules,
  wip/s10fix-forecast, wip/s10fix-nowin, wip/s10fix-cyc2 (fetch rule + Ponder hint; supersedes the EOT sample evaluator),
  wip/s10fix-counterhold, wip/duel-memo (static-stat memo, byte-identical, -45% CPU on Stompy-Merfolk; default ON).
  Still running: s10fix-exec (executor re-search).
- Speed: wip/duel-speed2 (levers, refit prices; speed6 agent running identity + panel for W0 / window pool / bind log),
  wip/duel-parworlds (parworlds2 agent: speculative world 0, parallel completeness, unit test shrink),
  wip/duel-prunes (sound folds: bind log, one-decl block fold, ADD_CF trunc, Wave twin fold; verification chain
  build/scratch/duel-prunes/chain_all.sh pid 857480 -> chain1.done; then a fresh agent from its handoff.md).
- Memory spike agent (wip/duel-memspike) running, incl. a general memory inventory (USER direction).
- Prune agents running: prunes-deck (Vial, Stompy tutors, permanent ranking, Burn targets, Mountain T1),
  vote-adaptive (super-majority, completeness-when-close, adaptive K 8->12/16), prunes-ee (card classification table,
  Wave windows, full EE cast order draft, draw re-solve reuse, item-1 explanation), prunes-cyc (Remand top threat,
  1v1 put-back buckets, last-Cyclone, shared instant-window category).
- USER rulings 12-31: in docs/design/duel-heuristic-prunes.md (three new sections) and logs/duel/set10-review/FIX-BRIEF.md.
- K A/B: 569/600, waiter wait_kab.sh. Watcher claude-watch3.sh.
- NEXT: when s10fix-exec is back, integrate all fix branches + memo + LIFE_TIE default ON into int13j on int13i; build,
  unit, repros; A/B the default-OFF levers; set11 review (incl. the 6 unfinished EE games) once the memory fix is in.
- Open USER questions: forecast agent Q1-3 (attack hold-back vs crack-back, disruption-aware forecast, opponent block
  model); nowin Q A-C (survival before win turn on equal wins, horizon clock key, Rift Bolt self-target prune);
  fetch life threshold; counterhold threat list (Presence?); elf card_scores unification; snapshot-resume for ADD_CF;
  plan-cache per-thread share; block estimate board-vs-life.

## Status 2026-12-31 late (post-compact)
- DONE (inference only, syntax-checked, unbuilt): wip/prunes-cyc 8fee66fa0f (base s10fix-cyc2; RETURN_COUNTER_TOP, CYC_PB_BUCKETS+DELUGE_PRESSURE, CYCLONE_KEEP_LAST_CYCLONE, INSTANT_WINDOWS; all OFF);
  wip/prunes-deck 055f5a5281 (VIAL_WINDOWS, STOMPY_TUTOR_SHORTLIST, PERM_RANK, MBURN_MUSTKILL OFF; MBURN_T1_MOUNTAIN **ON**);
  wip/prunes-ee 6849401acc (duel_card_roles.json + duelroles::Find, EE_WAVE_WINDOWS OFF, EE_CAST_V2 OFF pending USER; D re-solve reuse not worth it (~4% CPU cap); E item-1 explanation -> rec drop fold).
- Each record lists its USER questions (logs/duel/prunes-{cyc,deck,ee}.md in their worktrees); relayed to USER in chat.
- Still running: s10fix-exec, speed6 (panel pair), parworlds2 (panel chain), memspike (replay queued), vote-adaptive; duel-prunes chain (b98aev9w9), K A/B waiter, watcher (bfv2jx9po).
- NEXT unchanged: on s10fix-exec -> int13j = int13i + all s10fix-* + memo + LIFE_TIE ON + prunes-{cyc,deck,ee}; build, unit (incl. test_prunes_*), repros; A/B OFF levers.

## K A/B final (2026-12-31 15:53Z; build/scratch/duel/int/kab, EE as side A vs 4 decks, 200 paired deals, d? b20/turn100, old int binary)
- EE wins K8/K12/K16 = 81/78/83 of 200. Per opp [8,12,16]: Cyclone 40/34/36, MBurn 13/12/12, Merfolk 12/17/14, Stompy 16/15/21.
- Discordant pairs 8v16: 12 vs 14 -> no detectable K effect. Cost (vote-adaptive est.): x1.52 at K12, x2.07 at K16.
- Speed6 done (wip/duel-speed2 bd59b48f83: OUTCOME_POOL + budget-bind lines); speed7 done (wip/duel-speed7 59a313aed5: CHOOSER_STOP + OUTCOME_DUP_FOLD ON sound; CHOOSER_BUCKETS, WINDOW_SACDRAW_SURPLUS, W0_SHARES OFF; proposed pools 96/6/288/256). s10fix-exec done (ef3b3268c3, bd7d16fff3) -> int13j integrator running.

## set11 LAUNCHED 2026-12-31 18:11Z (int13j)
- int13j: wip/ctl-int13j 1488e2f33e (code d84df32520); unit 6405/6405; record logs/duel/int13j.md. Repro concerns: S10__Stompy__Merfolk__01 Image T2 still copies; S10__Merfolk__Cyclone__00 T3 pick Mistbinder not Hexcatcher; S10__MBurn__Cyclone__01 EOT fetch cracked at 5 life vs Burn (died r6).
- set11 = build/scratch/duel/set11 (mk_manifest.py, run.sh, mtg.pid, DONE): S11 40 fresh review deals + S10r 7 set10 leftovers (weight-first), then AB lever screen (ctl 40 + 15 lever arms, 2 deals x 10 pairs x 2 seats, flags on lever deck side; vote levers side A). Est ~4 h review CPU (tail longer), ~27 h AB.
- Waiters: wait_review.sh (47 review jobs) -> launch round-11 review agents per logs/duel/set10-review/BRIEF.md pattern; wait_s11.sh (DONE).
- duel-prunes verified (68a138fde3: 3 folds identity -> ON); speed6 (bd59b48f83), speed7 (59a313aed5), parworlds2 (ba3a072905: PW_SPEC ON identity; PAR_COMPLETENESS OFF) -> int13k later. cfcost agent running (wip/duel-cfcost: CF prefetch + read-set memo).
- s11fix-repro DONE (wip/s11fix-repro a6e88b5b9c): fetch reach completeness (Lavamancer ping, Chandra +1) + MTG_DUEL_EOT_LIFE_SAVE_ONLY ON -> int13k. CARRY-OVER to round-11 fixes: (a) S10__Stompy__Merfolk__01 T2 Image vote 5v4 rests on worlds 2/3 reading wins vs forecast Craterhoof -- replay with MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=3 (no cand filter); decision cost 1.8M cpu_ms; (b) Merfolk deploy-first order WP-C6 (docs/design/duel-hold-vs-deploy.md) USER-ruled, NOT BUILT -> build in Merfolk provider.

## Status 2026-12-31 ~22:45Z (pre-compact #2)
- set11 RUNNING: build/scratch/duel/set11 (mtg pid in mtg.pid = 978594; DONE marker; ~31 h total, review jobs first). Box CPU-bound (load ~40; batch gets ~10 cores).
  Waiter: wait_pair.sh (exits 0 when a new pairing is READY; launched list review_launched.txt; pairs_ready.py). Re-arm on 75.
  Review brief logs/duel/set11-review/BRIEF.md; tools build/scratch/set11tools/.
- Reviews DONE: Cyclone-Stompy (no game-deciding), EE-MBurn (none clear), Merfolk-Stompy (1 GAME-DECIDING: S11__Merfolk__Stompy__01 seq 39-40 lookahead ignores forecast lethal / islandwalk), MBurn-Merfolk (none proven).
  PENDING: Cyclone-EE (7 incl. S10r), Cyclone-MBurn, Cyclone-Merfolk, EE-Merfolk (5), EE-Stompy (7), MBurn-Stompy -> launch each when READY (append to review_launched.txt).
- Fix agents RUNNING (base wip/ctl-int13j): s11fix-lethal (islandwalk/forecast-lethal family + Image vote + Terastodon own targets + Elderscale floor + empty forecast; plus MBurn-Merfolk islandwalk cases), s11fix-vote (candidate gap, survival-vs-lone-win lever, T1 land skip: search fix + 3-threshold early-land prune OFF, idle-loses rule + hold hints, "suspicious pick" K escalation OFF), cfcost (wip/duel-cfcost: CF prefetch + read-set memo), memspike (replay).
- Fix agents DONE: s11fix-burn (74eeadcb17: SPARE_INSTANT_NOWMODE ON, SPARE_MDFC_LAND_TIE ON, EXPIRING_LAND_TIE ON, SACDRAW guard copied from speed7 OFF), s11fix-repro (a6e88b5b9c), duel-prunes (68a138fde3 verified ON), speed6/7, parworlds2.
- NEXT: int13k = int13j + s11fix-* + s11fix-repro + duel-prunes + duel-speed2/speed7 (dedupe SACDRAW + PonderHintVerdict copies) + duel-parworlds (+ cfcost if sound) ; build, unit, repros; then set12 / AB as fixes land. Read AB results from set11 when DONE (paired per deal; lever arms on lever-deck side).
- All 12-31 night USER rulings (land-drop: search fix first + guard prune; idle loses; escalate K on suspicious picks; hold hints; 3-threshold land design; Land Tax/Burgeoning/Archive Trap deferred) are verbatim in logs/duel/set10-review/FIX-BRIEF.md and duel-heuristic-prunes.md.

## Status 2027-01-01 ~22:00Z (pre-compact #3)
- **Builds, chained in ONE tree** (.claude/worktrees/ctl-int13k, used detached for incremental builds; no ccache, so a header change means a full ~10 h build under load):
  1. int13k-b (wip/ctl-int13kb 888bbf2175), lane build at 632/713. Script build/scratch/int13kb/build_run.sh, marker logs/build.DONE, binaries mtg-int13kb / mtg-test-int13kb.
  2. memspike-fix 628adb564a: build/scratch/memspike-fix/chain_build.sh waits on int13kb build.DONE, then binaries mtg-memspike / mtg-test-memspike.
     Its agent runs the 6-arm identity/RSS check itself (rep/identity.sh).
  3. int13k-c (wip/ctl-int13kc 72048bd8c3 = int13k-b + memspike + s12fix-vote/ee/fc/fc2): build/scratch/int13kc/chain_build.sh waits on the memspike
     build.DONE, then build/scratch/int13kc/mtg-int13kc. THEN: unit tests, plus the repros of int13kb-integration.md AND int13kc-integration.md on that one binary
     (the fc2 repros run twice, with and without MTG_DUEL_DEF_WAVE_RESERVE=1).
- **int13k-a VALIDATED** (origin/wip/ctl-int13k 25042ee628): 6441/6441 units, parworlds identity OK, repros 6 match + 4 partial/accepted + v4 needs a fixture.
- **set11**: hit its 20 GB RSS cap at 19:51Z (EE-vs-Cyclone AB games, as the memspike record predicted). Relaunched 19:53Z with --resume and
  without the EE-Cyclone jobs (manifest.noeec.json; full list manifest.full.json; dropped_eec.txt = 25 jobs to re-run on int13k-c). 137/320 lines at 22:00Z.
  Waiter wait_done.sh. ALL 10 pairing reviews done (logs/duel/set11-review/*.md).
- **Fix queue**: logs/duel/set11-review/FIX-QUEUE.md (items 1-29); shared brief FIX-BRIEF.md.
  Done and pushed, for int13k-d on top of int13k-c: wip/s12fix-cyc 43fb44c869, wip/s12fix-cf ec4b95059d, wip/s12fix-budget 12a1531cd7.
  Next round: #29 (carry FIT R across forecast games), #17 Stompy threat-rank tie-break, #15 land-swap fixture, #20 LTP FOV_DUMP confirm, #22, fc "next round" items.
- **Open USER questions** (defaults taken): early-land prune (OFF); EE pitch-bucket (ON); forecast Hexcatchers count (ON, reverses 12-10);
  Wave counter reserve (OFF, pending repros); FoV 0-counter Vial 2-for-1 options (not built); Cyclone self-Remand prune (OFF, records conflict);
  cycler hold (nothing); CTR_RESUME (OFF); CF_ALLOW (OFF, mult 64); forecast-only ceiling (not built); full resume identity (not built);
  FIT_CAL_REUSE (OFF); memspike abandon valve (not built); Stompy keeps/mulligans strong 7s (data only); plus the earlier lists.

## Status 2027-01-01 ~23:40Z
- int13k-b build FAILED at the mtg-test link (DuelFcEotWindowForTest defined inside an anonymous namespace, DuelRunner.cpp). mtg linked:
  saved as build/scratch/int13kb/mtg-int13kb (sha256 ded99ab8...). Separate memspike / int13k-c builds SKIPPED.
- wip/ctl-int13kd 8a6672e432 = int13k-c + s12fix-cyc/cf/budget + link fix. BUILDING in ctl-int13k (lane 2 slots, full ~723 steps):
  build/scratch/int13kd/build_now.sh -> logs/build.DONE, binaries mtg-int13kd / mtg-test-int13kd. Record logs/duel/int13kd-integration.md.
- wip/ctl-int13ke 1cc4760de5 = int13k-d + s12fix-tiefix (#17 STOMPY_THREAT ON, #15 LandSwap fixture) + s12fix-fitr (#29 FC_R_CARRY OFF)
  + s12fix-calzero (#30 FIT_CAL_ZERO OFF). Syntax + link-risk clean. Chained build: build/scratch/int13ke/chain_build.sh (after int13kd DONE).
- Memspike agent runs its identity arms inside mtg-int13kd (MTG_PB_LAZY_CANDS=1 vs 0) once int13kd is built.
- Next: validator for int13k-d (units + int13kb/kc/kd repro lists); then int13k-e validation; set 11 (144/320 at 22:37Z) continues.
- New USER Qs: STOMPY_THREAT keep ON?; FC_R_CARRY ON after verify?; FIT_CAL_ZERO ON if zero_same==zero_verified?

## Status 2027-01-02 ~09:00Z (pre-compact #4)
- int13k-d BUILT rc=0 05:52Z: build/scratch/int13kd/mtg-int13kd (sha 977646b5...) + mtg-test-int13kd. Units 6473/6483: 3 memspike test-only
  (fixed 69d88372fa), 6 test issues + 1 REAL defect, all handled on wip/s12fix-utfix (see below). Repro validation: 6/42 done
  (validator #2 from build/scratch/int13kd/validation-handoff.md; driver PID 1557705, rep/<tag>/DONE, rep/ALL.DONE; results in VALIDATION.md).
- wip/ctl-int13ke now 9e201dfc89 = 1cc4760de5 (int13k-d + tiefix + fitr + calzero) + memspike test fix f524afc7ec + s12fix-utfix
  (MTG_DUEL_LORD_EVASION_LIVE ON: lord evasion grants now reach the other side's projections; kb-lethal1 root cause).
  Main build (ctl-int13k at 1cc4760de5, chain_build.sh -> int13ke/logs/build.DONE) then follow-up build followup_build2.sh
  (checkout 9e201dfc89, incremental -> logs/build2.DONE, binaries mtg-int13ke / mtg-test-int13ke).
- memspike-fix DONE: play identical lazy vs eager inside int13kd (both seats); round-1 RSS flat (spike is round 4); record on wip/memspike-fix.
- Agents running: int13k-d repro validator #2; s12fix-manaland (early-land thresholds in MANA, per-deck placeholders, flag OFF);
  s12fix-fullresume (full forecast resume identity; default ON if identity proven).
- USER rulings 2027-01-02 (verbatim in logs/duel/set11-review/FIX-BRIEF.md): no significant counterfactual cuts (CF_ALLOW stays OFF);
  calibration-cost flags ON if same decisions with less time; early-land thresholds in mana; lossless reuse defaults ON (incl. CTR_RESUME
  once full identity is shown).
- Next: int13k-e validation (units, memspike 3/3, kb-lethal1, verify arms for FC_R_CARRY / FIT_CAL_ZERO / FIT_CAL_REUSE -> ON if identical);
  merge manaland + fullresume as int13k-f; set 11 DONE -> AB analysis + rerun 25 dropped EE-Cyclone jobs (dropped_eec.txt) + S10r__EE__Cyclone__01.
- Open USER Qs: Force of Vigor 0-counter Vial (a/b/c, rec c); Cyclone cycler conservation (a/b/c, default a, lean b); self-Remand on surplus
  Cyclone (ruling conflict, OFF); Stompy threat ranking ON?; per-deck mana thresholds (placeholders Stompy 3/4, Merfolk 3/4, EE 3/5,
  Cyclone 4/6, MBurn 3/4; elves count as mana).

## Status 2027-01-02 ~10:40Z (idea fan-out)
- USER 01-02: double usage until 2027-01-04 00:00Z; front-load inference (designs, code ahead of integration, next-set audits).
  Shared briefs: logs/duel/ideas/IDEAS-BRIEF.md, STAGE2-BRIEF.md; index of branches/flags/syntax/repros: logs/duel/ideas/INDEX.md.
- Idea agents done (all wip/idea-*, based on int13ke 9e201dfc89): nextset (proposal: Delver Counterspell, 8 Rack, Dragonstorm, Mill,
  White Knights), timectl (per-move cost; AI turn p50 191 CPU-s, 69% over 60 s), mburn, worlds, quality, reuse, fcfid, winprob, cyclone,
  nck (+N4/N3), s2-dragonstorm, s2-mill, s2-wknights, s2-delver (continuing: modal counters / trigger windows), xdeck rules.
  Running: s2-8rack, wk-engine (Bodyguard/Swords/Silverblade), int13k-f merge agent.
- s12fix-manaland (53d758c562) and s12fix-fullresume (56cbd2b8ac, FULL_RESUME + CTR_RESUME ON, identity test is the gate) done.
- int13k-d repros: 8/42 judged (build/scratch/int13kd/VALIDATION.md); driver stopped 09:12Z, remainder moves to int13k-e/f.
- int13k-e full build at 447/719 (lane 2 slots); followup_build2.sh adds utfix + memspike test fix after it.
- Plan: int13k-f (= int13ke + manaland + fullresume + idea branches) built as the big job on all cores once set 11 (309/320) ends.
- FIX-QUEUE new: #31-#36 (MBurn LUTS re-entry = fixed by s11fix-vote2; DCOST in set 12; EOT-window tie; kb-sbA1 = Cyclone forecast
  overrun; NC-K "complete" test ignores truncation).

## Status 2027-01-02 ~11:50Z (pre-compact #5)
- int13k-f MERGED: wip/ctl-int13kf 6fa7ac7463 (record logs/duel/int13kf-integration.md in .claude/worktrees/ctl-int13kf); 17 branches on
  int13ke; union syntax 78 files clean; struct sizes unchanged (Player 256, GameState 2264, StackEntry 424, Permanent 344). ON flags:
  FULL_RESUME+CTR_RESUME, REENTRY_NOPROG_STOP, Dragonstorm 3, Mill 7, WK_THREAT/WK_UA, xdeck 4, delver modal/trigger counters, 8 Rack
  BRIDGE_HAND_COUNT/OWNER_ART_ALT/OWNER_MODEL_GENERIC/LOCK_PIECES + REAL_HAND_REFRESH/OWNER_SYNC/PICK_K. Movers for current 5:
  STORM_ANY_CASTER, EOT_ARCHIVE_TRAP (TT keys), RESPONSE_MANA_FOLD (EE-Stompy), REENTRY_NOPROG_STOP. Control arm = those =0.
- BUILDS: int13k-e full build in ctl-int13k (547/719 at 11:40Z; chain b48yqoyjw -> followup_build2.sh baww6jput builds 9e201dfc89 ->
  build/scratch/int13ke/logs/build2.DONE). int13k-f full build in ctl-int13kf via lane 2 slots (task b3o94kztj,
  build/scratch/int13kf/build_now.sh -> logs/build.DONE rc + mtg-int13kf/mtg-test-int13kf). If set 11 ends first: kill the lane
  build and rerun ./build.sh in ctl-int13kf at full cores (incremental).
- Deferred to int13k-g: wip/idea-wk-engine 3d4ce236b3 (D3 Silverblade search is engine-wide -> goldfish GT for White Knights/Knights).
- Set 11: ~11 jobs left (tail), 20/20 busy. Then: AB analysis + re-run 25 dropped EE-Cyclone + S10r__EE__Cyclone__01 on newest build.
- NEXT: validate int13k-e (units, kb-lethal1, verify arms FC_R_CARRY/FIT_CAL_ZERO/FIT_CAL_REUSE -> ON if same decisions less time),
  then int13k-f (units incl. s12fix-fullresume identity + test_w3_r45/test_s7fix_ce/test_w3_x; byte-identity of current 5 vs control
  arm; remaining int13kd repros via build/scratch/int13kd/rep/list.txt + run_repros.py with new binary; census/audit flags:
  CYC_OPT_CENSUS, NCK_COMPLETE_BOUND_CHECK, FC_FID, CF_COPY_FOLD_VERIFY, NCK_DIG_TWIN_FOLD_VERIFY, NCK_EXCL_FOLD_VERIFY; Delver sanity
  with GEARHULK_FLASH/_OBJECTS; 8 Rack PICK_K cost repro).
- Top USER questions asked 11:45Z: (1) 60 s ceiling: what is a move / which machine / what gives; (2) next 5 decks + duel tier;
  (3) early-land mana thresholds + Stompy creature mana vs sweepers (rec c: hold point ~6); (4) Cyclone self-Remand (rec c).

## Status 2027-01-02 ~13:10Z (pre-compact #6)

- USER rulings 12:30-14:10Z recorded VERBATIM at the end of logs/duel/set11-review/FIX-BRIEF.md (and logs/duel/ideas/SPEED-BRIEF.md):
  60 s too slow / never plan < full turn / minimise redone work / multi-thread human play OK / SERIOUS confounder-gated
  prunes; scaling futures (start 4-6, escalate on disagreement); trained model investigation; order canonicalisation
  (land order as classes; Blood Sun -> PLAY fetches early, confounders perturb only the affected class boundary;
  bouncelands unproven); next 5 = Delver Counterspell, 8 Rack, Dragonstorm, Mill, White Knights (+ duel tier sizing);
  early-land mana thresholds Stompy {3,6}, Merfolk {3,4}, EE {3,5}, Cyclone {4,6}, MBurn {3,4}; Fireblast hold-until-lethal
  prune (offer vs tapped-out counter / discard threats); self-Remand prune with exceptions (a) Cyclone-cast cycler,
  (b) opponent can recast the counter from MANA, (c) counter's rider fizzles; P2 take-free supported (no known reason to
  decline; Confusion in the Ranks reopens; Teferi = no choice).
- Speed fan-out (brief logs/duel/ideas/SPEED-BRIEF.md, rows in logs/duel/ideas/INDEX.md), all on wip/ctl-int13kf 6fa7ac7463:
  spd-prunecyc 1119050f7d (P1 Ulamog opp-only 4-13%, P2 take-free 2-6%, P3 EE forecast Wave; SpdPrunes.h helper; syntax clean);
  spd-remand 74d44fa221 (on prunecyc; MTG_DUEL_CYC_SELF_REMAND; syntax queued); spd-model d8ee9725c3 (agreement gate only,
  12-25%; MTG_DUEL_MODEL_TRACE); spd-adaptk afbed5377e (MTG_NCK_EARLY*, ~14% vote CPU, 92.7% same pick at 4; conflicts with
  spd-model in AIEngine stage-1 loop); spd-latency cbee3c86d5 (CF games = 69.9% of AI-turn CPU; R1 MTG_DUEL_WORLD_LINE_CACHE
  + _VERIFY; projections 8 thr p50 43 s -> ~29 s). STILL RUNNING: spd-prunefw (framework), spd-pruneaggro (syntax wait).
  Conclusion: reuse/threads/adaptive-K give ~1.5-2x; the 20-40x must come from prunes inside forecast-opponent models.
- int13k-e (ctl-int13k @ 9e201dfc89): build + build2 rc=0; units (unit_par, logs/unit.DONE) running; repro arms
  build/scratch/int13ke/rep (driver run_repros.py, list.txt: kb-lethal1 DONE digest 3c4b9d70f66ecf28 (was 51238730 on kd;
  verdict pending: check seq 40-41 Terastodon), r3-A..D FC_R_CARRY, r4-A/B/reuse FIT_CAL, r1-tiefix).
- int13k-f: full-core rebuild (build_full.sh, MTG_BUILD_JOBS=18) running -> logs/build.DONE.
- Set 11: 1/20 busy (AB__eWAVE__Merfolk__EE__00 ~8.9 h). Waiter build/scratch/duel/set11/wait_done.sh.
- Next: judge kb-lethal1; read r3/r4 arms and adopt FC_R_CARRY / FIT_CAL_ZERO / FIT_CAL_REUSE if identical decisions;
  int13k-f validation (section 7 of the summary list); then a merge agent for the speed branches (int13k-g, + wk-engine).

## Status 2027-01-02 ~15:20Z
- Set 11 DONE 13:44Z (320/320). A/B analysis: logs/duel/set11-review/AB-analysis-1.md / -2.md (+ ab/, ab2/, scripts/duel_ab_set11.py
  uncommitted in primary). No arm significant at 14-16 pairs; vGATE adopt-after-more-data, vADK reject, cLAST adopt candidate,
  CH promising; cIW/cPH/bMK amended (s12fix-levers). Digest misses play changes -> compare per-step duel records.
- set11b: the 25 dropped EE-Cyclone jobs re-running on int13k-f (build/scratch/duel/set11b, 13 thr, DONE marker).
- int13k-e validation DONE (build/scratch/int13ke/VALIDATION.md): units 6493/6494 (flake passes alone); kb-lethal1 defect gone;
  FC_R_CARRY + FIT_CAL_ZERO identical play -> ON in int13k-h; FIT_CAL_REUSE 66/67 -> OFF; r1-tiefix running.
- int13k-f units: all shards pass (build/scratch/int13kf/VALIDATION.md); FULL_RESUME stays ON.
- int13k-g (speed merge) a16e0e932d + eCAST V2 ON f8edbcf556 + MSVC popcount fix dda732c0e0 (CI run 53307783097 was red).
- int13k-h = int13k-g + s12fix-vote3 (#37/#38) + s12fix-deck3 (#39-#41) + s12fix-levers (#42-#47) + FC_R_CARRY/FIT_CAL_ZERO ON:
  wip/ctl-int13kh 565e679407 in worktree ctl-int13kg; record logs/duel/int13kh-integration.md; BUILDING (build/scratch/int13kh,
  10 jobs -> logs/build.DONE); CI run 53315439977 watched.
- Next: int13k-h validation (units, repros m37/m38/r39-r41, census run, R1 verify, step-identity vs int13k-f by flag); wk-engine
  goldfish validation; set 12 brief (DCOST=1, MODEL_TRACE, PRUNE_CENSUS, NCK_EARLY_CENSUS) on int13k-h.
- Open USER questions: see the closing list in the session (vADK off, vGATE on-after-data, end-step tie, cLAST, put-back shuffle,
  Sink-Wave EOT prune, EOT cycle tie, adaptk Q1-3, model Q1-2, latency Q2-3, Myriad Landscape class, Fiery Islet cut-off removed).
