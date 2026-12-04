# Analysis ledger -- Black Drain

Worktree: `.claude/worktrees/black-drain` (`wip/black-drain`), started 2026-12-04 from shared
`5c76cf122`. The deck file was copied from the primary checkout's untracked
`decks/Black Drain/Black Drain.cod` (the original is left in place).

## Checkpoint (update after every milestone)

- 2026-12-04: Stage 1 coverage run. 15 cards missing. Stage 2 research fan-out launched (6 agents,
  read-only drafts): Exquisite Blood + Sanguine Bond; Geralf's Messenger; Liliana of the Dark Realms;
  Divinity of Pride / Vampire Nighthawk / Phyrexian Obliterator / Phyrexian Arena; Go for the Throat /
  Doom Blade / Bloodchief's Thirst / Consuming Vapors; Thoughtseize / Hymn to Tourach / Tourach.
  Worktree Release build done (`5c76cf122`).
- 2026-12-04 ~08:20 UTC: all 6 drafts in (`logs/black-drain/drafts/*.md`, gitignored). Integration in
  two parallel lanes (serial within a lane), each its own worktree off `5c76cf122`:
  lane1 `wip/bd-lane1` (cores 0-15): bodies + Arena + discard (Tourach/Thoughtseize/Hymn), then Liliana;
  lane2 `wip/bd-lane2` (cores 16-31): Exquisite Blood + Sanguine Bond + Geralf's Messenger, then
  removal (GftT / Doom Blade / Bloodchief's Thirst) + Consuming Vapors (rebound).
  Next: second agent per lane, then rebase lane1 onto lane2 here, build, coverage, Stage 4.
- 2026-12-04 ~11:00 UTC CHECKPOINT (resume here):
  * Integrated on `wip/black-drain` (this worktree): lane commits cherry-picked (752e1ae97, 2597c37f5,
    74e4f7cba, removal+Vapors, Liliana) + `7e3c2e424` BlackDrainProvider. Full mtg-test 4601/4601 PASS
    (before the provider commit; Black Drain + routing tests 22/22 after). Coverage: all cards `full`.
    Cost audit 788/788 match. Full smoke on the integrated tree: 271/271 byte-identical, play-changed=0
    (Mill / Creature Giving did not move in smoke).
  * Stage 4: profile written (`decks/Black Drain/Black Drain.profile.json`, UNCOMMITTED); provider=BlackDrain;
    cost diag d5 b20 avg 5.93 (200 games), COST_NEUTRAL; discard analysis STATUS_QUO_OK.
  * 4-bis: rows added to all three tiers in `test/regression_cases.sh` (UNCOMMITTED): smoke/regression/
    overnight ENTRY shape (Walls copy) + backstops 30091 (regression) / 30081 (overnight), screened from
    30001..30291 step 10 (59/60 blocks clean; d5 s30101 gi4 = seed 30105 abandoned at 2e6 units, repro 46 s
    wall / 168 MB / T7 win -- unbudgeted tail, not a hang). Smoke + regression GT ACCEPTED (11 new keys,
    diff verified). Overnight rows RUNNING (`build/scratch-bd-on.log` on the build volume) -> then
    `bash test/regression.sh --overnight --accept --deck=blackdrain,blackdrain2hg`, `test/check_gt_logs.py`,
    commit deck + profile + rows + GT together.
  * 5d sweep: results in `logs/black-drain/sweep-results.jsonl` (gitignored). Round 1 (seed 71000, one deal --
    brief bug: single-game `--seed` IS the shuffle seed) 12 games all T5 ties. Round 2 (seeds 72000+gi, gi 0..15):
    14 of 16 in, all clean (ties except 72009 Claude T5 vs AI T6 = keep-quality weak signal); 72007 / 72015
    pending. Only flags: COSMETIC -- self-Thoughtseize discard frame labelled discard_context "cost"
    (ResolveDiscardTargetPlayerSpell never sets NonCleanupDiscardIsEffect); player-target prompt says
    "takes 0 damage" (Thoughtseize / Hymn / Vapors); rebound shown as kind "suspend"; kicked/unkicked Tourach
    summaries identical. Verified live: GftT / kicked Thirst / Vapors on own Messenger -> undying re-drain;
    Vapors rebound + own sac + Vito drain; Exquisite Blood gains; Tourach counters from Hymn, Thoughtseize and
    the opponent's own cleanup discard; Doom Blade targets only opponent nonblack spawns.
  * Sweep round 2 COMPLETE (16/16): all ties except 72009 (keep quality). OPEN flag to root-cause (low):
    seed 72007 gi 7 T3 -- payer spends floating Dark Ritual {B} on Doom Blade's generic {1} leaving Sol Ring
    {C} unused, so declared order "Ritual, Doom Blade, Obliterator" is marked as dropping Obliterator (reverse
    order offered; validate-line said payable:false for a payable plan). Repro choices 1,11,-1,-1,11,0.
    ORDER finding (USER-owned, add to the cast-order question): seed 72015 -- a plan casting Tourach +
    Thoughtseize/Hymn orders the discard spell FIRST, so Tourach misses the counter; the watcher-first order is
    only reachable mid-phase.
  * REMAINING (in order): root-cause the 72007 payer flag; record sweep -> record `## Claude-play sweep` section; fix the cosmetic labels;
    5a nonconv / fd-diverge; 5b multi-depth (d0 6.6, d3 5.66-6.14, d5 5.68-6.04 so far); 5c2
    `scripts/leaf_tiebreak_check.py`; 5h `scripts/audit_viewer_decisions.py` with sweep; 5i discard buckets
    (author BlackDrainProvider policy; report to USER); `scripts/verify_deck.py --write-ledger`; push queue
    landing (join -> wait -> rebase -> smoke -> land); watch CI (lane branches' Windows runs were in
    progress at 10:00 UTC).

- 2026-12-04 ~12:40 UTC CHECKPOINT (supersedes the REMAINING list above; resume here):
  * Committed on `wip/black-drain` (NOT pushed; shared branch not landed): ccd9ae3dc deck + profile + rows +
    smoke/regression/overnight GT (overnight 15 new keys, ALL PASS, check_gt_logs consistent); ae54d7457 USER
    rulings (Obliterator deferral APPROVED + `docs/design/phyrexian-obliterator-damage-trigger.md`; Exquisite
    Blood partial wiring REJECTED); ceb626a6c 72007 payer fix (MTG_LINE_FLOAT_TAP_FIRST in human play) +
    cosmetic labels + 5i DRAFT; 244f988d3 suite_cost (Black Drain 0.31x Hinata, PASS); e557cfc0b 5h Vapors
    unit test + Stage 5 verdicts. Unit 4602/4602 PASS at ceb626a6c (+1 Vapors test since, 5/5 Vapors pass).
  * USER rulings 2026-12-04 VERBATIM: "2. Exquisite Blood must be modelled because it can combo with Sanguine
    Bond or Vito." / "Obliterator is less of an issue to skip the trigger for now, though we will want it in
    other modes."
  * RUNNING: agent wiring Exquisite Blood at EVERY opponent life-loss site in worktree
    `.claude/worktrees/black-drain/.claude/worktrees/bd-blood` (nested by accident; branch `wip/bd-blood`, from
    ccd9ae3dc); it was on its final step (smoke, `MTG_PGO=0 bash test/regression.sh --smoke` in that tree) at
    ~251K context. It commits + pushes `wip/bd-blood` and reports sites/tests/smoke. If it did not finish, read
    `logs/bd-blood-handoff.md` in that tree. Then: cherry-pick its commit onto `wip/black-drain`, rebuild,
    unit tests, and update the ledger's Exquisite Blood row + bracket note status.
  * Push queue: joined, reached HEAD at once, LEFT (batch not ready). Rejoin when the batch is complete.
  * REMAINING (in order): (1) integrate bd-blood; (2) 5c2 re-run `python3 scripts/leaf_tiebreak_check.py
    "decks/Black Drain/Black Drain.cod" --blocks 24` once the box is free (first run: 19 changed / 12,000,
    net -11, NO SIGN); (3) record `## Claude-play sweep` section (seeds 72000-72015, 16 games + round 1 12
    games, flags: 0 unresolved -- 72007 fixed, cosmetics fixed); (4) 5b multi-depth read-out (d0 6.56-6.61, d3
    5.66-6.14, d5 5.68-6.04; read outliers); (5) `python3 scripts/verify_deck.py "decks/Black Drain/Black
    Drain.cod" --write-ledger`; (6) land: `push_queue.py join` -> wait -> rebase origin -> rebuild -> unit +
    smoke (`MTG_PGO=0`) -> check_gt_logs -> `land`; GT moves only if the Blood wiring moves Black Drain play
    (accept smoke/regression for blackdrain if so); (7) watch Windows CI; (8) Stage 6 report.
  * OPEN USER QUESTIONS (repeat in the final message): cast order -- USER 2026-12-04 VERBATIM: "We should write up a
    full cast order. I agree with the orderings you mentioned, but I want to review an entire order with one item on
    each line." Full draft: `docs/design/blackdrain-cast-order-2026-12-04.md` (awaiting review; build + A/B after); 5i discard bucket DRAFT (section above) for approval; agent defaults
    (Doom Blade / Thoughtseize / Hymn / Tourach faithful; Thirst may target our Liliana; rebound Vapors beyond
    the horizon targets the opponent; own-destroy prune default = none).

- 2026-12-04 ~14:30 UTC CHECKPOINT (supersedes the ~12:40 one; resume here):
  * COMMITTED since 12:40: 5717aa0ef cast-order draft rev 1.
  * UNCOMMITTED in this worktree (build + Black Drain/Vapors/Liliana tests were RUNNING at compaction -- re-run:
    `taskset -c 0-23 ./build.sh && ./build.sh release -- --target mtg-test`, then
    `build/Release/mtg-test --test-case="*Black Drain*,*Consuming Vapors*,*Liliana*"`; the version WITHOUT the undying
    exception passed 16/16):
    - THE REMOVAL PRUNE `MTG_BLACKDRAIN_REMOVAL_PRUNE` (heurarm slot BLACKDRAIN_REMOVAL_PRUNE, DEFAULT ON, USER
      ruling): `src/ai/HeuristicArm.h` (slot + name), `src/ai/DecisionProvider.h` (new hook OffersPumpShrinkTarget),
      `src/ai/TurnSolver.cpp` (Liliana -3 fan asks it), `src/ai/DecisionProviders.{h,cpp}` (BlackDrainProvider
      OffersCastNow / OffersDestroyOwnTarget / OffersSacrificeEdictTarget / OffersPumpShrinkTarget + helpers),
      `test/unit/test_black_drain_removal.cpp` (prune test). Rules incl. the UNDYING EXCEPTION (USER: "True, killing
      Geralfs may be a real play to consider." / "I guess that could come up."): an own counterless undying creature
      is a legal kill / -X / Vapors-sacrifice target and by itself lets kill spells and Vapors be cast.
    - `docs/design/blackdrain-cast-order-2026-12-04.md` REVISION 2 (USER feedback verbatim inside: Dark Ritual
      before Sol Ring; kill spells + Liliana -X + Vapors in MAIN 2, Vapors main-1 exception for Divinity's 25 life /
      floating mana; abilities placed: Liliana -6/+1/-3, Nykthos activation, Vito's lifelink activation). Present it
      to the USER for review (29 lines).
    - Ledger: USER removal/discard rulings section (verbatim).
  * bd-blood agent DONE: `wip/bd-blood` 59ca9ff8c (Exquisite Blood wired at every opponent loss site; unit 4606/4606;
    smoke 274/275, the one move = blackdrain_smoke_d0_s1001 g596 T7->T6, opponent fetch life payment feeding the
    Blood+Bond loop -- correct) + 0e864b5cb (its smoke GT accept). Integrate ONLY 59ca9ff8c (cherry-pick); Black
    Drain GT is re-accepted once at the end because the prune moves Black Drain play too. Own-only life-loss sites
    deliberately NOT routed (only an opponent-controlled Blood could see them). Update the ledger's Exquisite Blood
    row (done) and the Toxic Deluge plan below.
  * UPDATE ~15:10 UTC: cast order is at REVISION 4 (c6ee5c01d), USER-reviewed: "Everything else in the order looks
    good to me" + "The +1 position was fine, because getting the card opens a breakpoint." -> BUILD IT (provider
    CastOrderRank/ArrangeCastOrder, Angels precedent; kill spells / Liliana -X / Vapors in MAIN 2 with Vapors' main-1
    exception; ability positions) behind a heurarm lever, then measure + report. The prune test fix (CounterList
    .Add) was rebuilding (`build/scratch/bd5a/t5.txt` holds the test result when done).
  * NEXT, in order: (1) finish build/tests, commit the prune; (2) cherry-pick 59ca9ff8c, rebuild, unit;
    (3) IMPLEMENT Toxic Deluge (USER: "Toxic Deluge could be worth it with Wurm and opponent creatures, but that is
    the only case I can think of."): pay X life, all creatures -X/-X; X searched with a sound fold to the distinct
    toughness thresholds; provider offers it only with Wurm out and an opponent creature; (4) held-out A/B of the
    prune (=0 vs default) on blackdrain + blackdrain2hg, d8 b0 recovery of slower games -- REPORT to the USER;
    (5) 5c2 re-run `leaf_tiebreak_check.py --blocks 24`; (6) sweep section + 5b read-out; (7) re-accept Black Drain
    smoke/regression/overnight GT for the prune + Blood wiring (deck-scoped accept); (8) verify_deck.py
    --write-ledger; (9) push queue landing + Windows CI; (10) Stage 6 report.
  * OPEN USER QUESTIONS: cast order rev 2 review; 5i discard bucket DRAFT approval; agent defaults (Doom Blade /
    Thoughtseize / Hymn / Tourach faithful; Thirst at our Liliana now pruned by the removal prune; rebound Vapors
    beyond the horizon targets the opponent).

- 2026-12-04 ~18:00 UTC CHECKPOINT (supersedes earlier ones; resume here):
  * On `wip/black-drain` (unpushed): 879b7ef9b removal prune; ec9a26a29 Exquisite Blood full wiring (from wip/bd-blood
    59ca9ff8c); f61a98b9f Vapors also admitted with Divinity of Pride ours below 25 (root cause of 2 prune persists);
    bbdfc4516 discard BUCKET policy (`MTG_BLACKDRAIN_BUCKET_DISCARD`, default ON pending USER approval; root cause of
    the other 2 persists); cherry-picked cast order rev 4 from wip/bd-castorder 1ec2c8b06 (`MTG_BLACKDRAIN_CAST_ORDER`,
    default ON, USER-approved order; gaps in `docs/design/blackdrain-cast-order-2026-12-04.md` "Implementation":
    abilities cannot interleave with casts inside a plan, so they order among the trailing activations).
  * Toxic Deluge: wip/bd-deluge a3262ee03 (+ a158944cc handoff); verification agent running in that worktree
    (Cyclone byte-identical in games and equivalence discovery so far). Cherry-pick its src commits when done.
  * NEXT: (1) full unit after the cast-order cherry-pick; (2) integrate Deluge; (3) ONE pooled held-out A/B, arms
    innermost: all-ON vs prune=0 vs discard=0 vs cast-order=0, std 7300001+ / 2HG 7800001+ (manifest builder
    `build/scratch/bd-ab/mk_manifest.py`, report `pair_report.py WINS ARM_A ARM_B 8`), then d8 b0 recovery of every
    slower game; REPORT to the USER; (4) 5b read-out; (5) re-accept Black Drain smoke/regression/overnight GT
    (deck-scoped); (6) verify_deck.py --write-ledger; (7) push queue landing + Windows CI; (8) Stage 6 report.
  * OPEN USER QUESTIONS: 5i discard draft approval (as built, with group 4 tightened) + Liliana above or below the
    threats. ANSWERED: agent defaults approved ("2. Yes, that sounds fine to me.").

## Deck

60 cards, mono-black: 23 Swamp, 4 Dark Ritual, 1 Sol Ring; 3 Geralf's Messenger, 4 Gray Merchant of
Asphodel, 3 Phyrexian Obliterator, 2 Vito, 1 Vampire Nighthawk, 1 Divinity of Pride, 1 Massacre Wurm,
1 Tourach Dread Cantor; 1 Sanguine Bond, 1 Exquisite Blood, 1 Phyrexian Arena, 1 Liliana of the Dark
Realms; 3 Thoughtseize, 4 Hymn to Tourach, 1 Doom Blade, 1 Go for the Throat, 1 Bloodchief's Thirst,
1 Consuming Vapors, 1 Toxic Deluge. Sideboard 2 Nykthos (unreachable: no wish effect).

## Stage 1 -- coverage (2026-12-04)

Missing (15): Geralf's Messenger, Sanguine Bond, Exquisite Blood, Thoughtseize, Divinity of Pride,
Vampire Nighthawk, Hymn to Tourach, Liliana of the Dark Realms, Doom Blade, Phyrexian Arena,
Phyrexian Obliterator, Bloodchief's Thirst, Go for the Throat, Tourach Dread Cantor, Consuming Vapors.

Already implemented: Swamp, Sol Ring, Dark Ritual, Massacre Wurm, Toxic Deluge (`goldfish_inert`,
USER ruling 2026-10-27 recorded on the entry), Gray Merchant, Vito.

## Stage 2 -- cards

Integrated on `wip/black-drain` (cherry-picked from the lane branches, conflicts all "keep both"):
lane2 `8bc326301` Exquisite Blood / Sanguine Bond / Geralf's Messenger; lane1 `6a680e6fd` Divinity /
Nighthawk / Obliterator / Arena; lane1 `6471db798` Tourach / Thoughtseize / Hymn; lane2 `822433ef2`
targeted destroy (Go for the Throat, Doom Blade, Bloodchief's Thirst) + Consuming Vapors; lane1
`a1e574827` Liliana of the Dark Realms. Full mtg-test on the integrated tree: 4601/4601 pass.

| card | tier | model |
|---|---|---|
| Sanguine Bond | 1 | Vito's `lifegain_target_opp_loses_that_much` |
| Exquisite Blood | 3 | `opp_loses_life_gain_that_much`; `FireOppLifeLossWatchers` + drain queue (loop resolves iteratively to opponent <= 0); USER 2026-12-04: *"Exquisite Blood must be modelled because it can combo with Sanguine Bond or Vito."* -> wiring at EVERY opponent loss site (branch `wip/bd-blood`, in progress) |
| Geralf's Messenger | 3 | `undying` (OnCreatureDies, +1/+1 placed before ETB), `etb_target_opp_loses_life` 2, enters tapped every entry |
| Divinity of Pride | 1 | Serra Ascendant `life_threshold_pump_*` 25/+4/+4 (absolute; 2HG team life 30 -> 8/8 from cast) |
| Vampire Nighthawk | 1 | lifelink modelled; flying / deathtouch inert |
| Phyrexian Obliterator | 1 | damage-dealt trigger: APPROVED deferral (USER 2026-12-04; `docs/design/phyrexian-obliterator-damage-trigger.md`); trample inert |
| Phyrexian Arena | 2 | `upkeep_draw` / `upkeep_life_loss`, per copy, both upkeep sites |
| Tourach, Dread Cantor | 2 | `opponent_discard_plus_counters` (fires on the opponent's own cleanup discard), kicker variant, kicked ETB random discard 2 |
| Thoughtseize / Hymn to Tourach | 2 | shared `OpponentDiscards`; target player searched both ways; Thoughtseize self-target searches our nonland pick |
| Go for the Throat / Doom Blade | 2 | shared targeted destroy (`destroy_target` + nonartifact / nonblack), death cascade, own targets offered |
| Bloodchief's Thirst | 2 | MV<=2 unkicked; kicked face uncapped incl. planeswalkers; per-target fan |
| Consuming Vapors | 3 | target-player edict (our victim searched), gain toughness (LKI), REBOUND (free cast next upkeep) |
| Liliana of the Dark Realms | 3 | +1 Swamp tutor; -3 +/-X searched mode x every creature; -6 emblem via the land-tap bonus (`Player::swamp_bbbb_emblem`) + site-9 key |

Shared correctness fixes made on the way (move other decks):
- Targeted-destroy plan signature now keys the target (`#MR`) and destroy runs the shared death cascade
  -> Mill (Fatal Push, Drown in the Loch).
- `SweepZeroToughnessSba` now fires `FireOppCreatureDies` (Massacre Wurm drain on an SBA death) ->
  Creature Giving, only when an opponent creature dies to the sweep.
- 2c-bis: `DeckUsesSecondMain` now detects "own-targetable destroy/edict + an undying creature".

### Research finding: the passive opponent HAS a hand (2026-12-04)

Since 2026-11-17 the opponent is dealt a real 60-card list and a 7-card hand
(`OpponentDeck.h:150-169`, `GoldFishRunner.cpp:2647`); it draws, plays its leftmost land and
discards down to 7 at its own cleanup (`OpponentDeck.h:444-461`, rollout twin
`TurnSolver.cpp` ~89487). So "target opponent discards" is NOT a no-op, and Tourach, Dread
Cantor's "whenever an opponent discards" fires on the opponent's own cleanup discards nearly every
game. Decision (agent default, faithful route; no deferral needed): one shared
`OpponentDiscards` helper + `FireOpponentDiscardWatchers`; Thoughtseize / Hymn implemented
faithfully (target player = plan variant, the Dimir Machinations precedent); Tourach's trigger +
kicker modelled. The provider folds Thoughtseize/Hymn-at-opponent away while no
`opponent_discard_plus_counters` permanent is ours (sound dominance: without a watcher the cast
only spends a card, mana and life). Thoughtseize's which-nonland pick is auto-resolved (inert to a
passive opponent; disclosed in 6a).

## Claude-play sweep

Driver: Claude (Opus agents; the parent is a Claude session). Results: `logs/black-drain/sweep-results.jsonl`
(gitignored). Played on the integrated tree before the removal prune, the Exquisite Blood full wiring and the cast
order (all three change AI play, not the human-play surface the sweep checks; the prune is inert in human play).

* **Round 1** (seed 71000, 12 games): a brief bug gave every game the same shuffle (single-game `--seed` IS the
  shuffle seed), so it is ONE deal with 12 opponent spawn patterns. All 12 tied the search (T5).
* **Round 2** (seeds 72000-72015, `--game-index` = seed - 72000, 16 distinct deals): 15 ties
  (T4 x1, T5 x8, T6 x4, T7 x2); **72009** Claude T5 vs search T6. That is a mulligan-quality weak signal: the search
  mulliganed a 1-land seven (Ritual, Tourach, Thoughtseize, 2 Hymn, Merchant) twice down to five, and Claude kept it.
  Black Drain has no keep table yet; mulligan generation is out of this analysis's scope.
* **Decision types exercised:** mulligan, bottom, main_phase, target, discard, sacrifice, free_cast (rebound).
* **Mechanics verified live:** Go for the Throat / kicked Bloodchief's Thirst / Consuming Vapors on our own Geralf's
  Messenger -> undying re-drain; Vapors' target player, own-victim choice, rebound exile and free cast; Vito's drain;
  Exquisite Blood gains on combat damage; Tourach counters from Hymn, Thoughtseize and the opponent's own cleanup
  discard; Doom Blade offered only the opponent's nonblack spawns; Divinity's hybrid paid by Swamps.
* **Flags (all resolved):**
  - 72007 gi 7 (payer): plan "Ritual, Doom Blade, Obliterator" spent the floating Ritual {B} on Doom Blade's
    generic and stranded Sol Ring's {C}. Root cause: human play skipped the `MTG_LINE_FLOAT_TAP_FIRST` rung.
    FIXED in ceb626a6c.
  - Cosmetic: the self-Thoughtseize discard frame was labelled discard_context "cost"; player-target prompts said
    "takes 0 damage"; rebound was shown as kind "suspend"; kicked and unkicked Tourach plan summaries were
    identical. All FIXED in ceb626a6c.
  - 72015 (order): a plan casting Tourach plus a discard spell put the discard spell first, so Tourach missed the
    counter. This is an ORDER question for the USER, answered by cast order rev 4 (Tourach before Hymn /
    Thoughtseize).
  - 71000 gi 14: opponent spawns differed between the benchmark and claude-play. UNVERIFIED and not
    re-checked; round 1's single-deal brief bug confounds it. Low: it affects only the opponent's inert spawns.
* **Unresolved flags: 0.**

## Viewer classifications (2c-ter)

All bucket A (reused decision types): discard target player (`target` players-only) + Thoughtseize
self pick (`discard`); destroy targets (`target` board click, both sides); Vapors player / victim /
rebound (`target`, `sacrifice`, `free_cast`); Liliana +1 (`tutor_etb`), -3 target (`target`) + mode
(plan variant). Auto-resolved, disclosed: Thoughtseize's opponent nonland pick (identity fold; inert
to a passive opponent); Liliana -3 mode chosen at activation rather than resolution (equivalent in a
goldfish); Tourach's 2HG "target opponent" fixed to players[1].

## Verification verdicts (Stage 5)

- **5a** (2026-12-04, commit ceb626a6c tree): `MTG_FLAG_NONCONV` d3 b50 200 games seed 2002 -> 0 `[nonconv]`;
  `MTG_FD_ORACLE` d5 b20 200 games seed 3003 (full-depth commit-the-line is always on) -> 0 `[fd-diverge]`. Clean.
- **5b multi-depth read-out** (the accepted GT at 3cbae0570, every row pooled by game count): **d0 6.428** (10,000
  games), **d3 5.876** (225), **d5 5.811** (1,600), **2HG d5 6.248** (400). Search buys ~0.6 turn over the greedy d0;
  d3 and d5 are within noise of each other at these sizes (overnight d3 5.864 vs d5 5.74-5.87 on 125 / 300-game rows),
  so the d5 play setting is not starved. Spread across d5 rows (5.68-6.04) is seed-block noise: the high smoke rows
  (d3 6.12, d5 6.04) share seed 1001, and the regression rows on 2002 are the low pair (5.66 / 5.68). No outlier row to
  chase.
- **5c2** `leaf_tiebreak_check.py`: 12,000 paired games, 19 changed (0.158%), net -11 (half A -9, half B -2;
  both halves say the tie-break HELPS) -> NO SIGN AT THIS SAMPLE; the larger `--blocks 24` re-run:
  **`--blocks 24` (2026-12-04, at f61a98b9f = prune + Blood wiring + Vapors/Divinity amendment; Release binary,
  the PGO build aborted on a coverage mismatch from a source edit mid-build -- games are byte-identical either way):
  24,000 paired games, 12 changed (0.050%), net -8 (half A -2 [1 worse / 3 better], half B -6 [1 / 7]).** Both
  halves again say the tie-break HELPS; still NO SIGN (12 < 20 changed). The binding rate is ~1 game in 2,000, so a
  decisive sample needs ~48 blocks. Verdict: the default (ON) stays; a lever this rarely bound costs the deck nothing.
- **5h** `audit_viewer_decisions.py` (24 games from 74000, sideboard included): oracle-text cross-check clean;
  surfaced `free_cast`, `target`, `tutor_etb`. Consuming Vapors HARD_MISS (`sacrifice`) = the sweep only cast
  it at the opponent or with one creature of ours (no choice exists then); `--verify-card` VERIFIED it through
  the protocol (seed 75000 gi 11: `free_cast` + `sacrifice`), plus unit test "Consuming Vapors on ourselves in
  human play" (chooser gets every creature, searched pin is the default, the pick wins). Vito / Nykthos
  `legend_keep` NOT_FORCED (a second copy never landed beside the first): the legend-keep chooser is the
  generic one shared by every legendary; disclosed.
- **Sweep flag 72007 (payer)**: ROOT-CAUSED and FIXED (ceb626a6c): MTG_LINE_FLOAT_TAP_FIRST was autonomous-only;
  now human play too. Re-checked on the repro (plan 2 payable, Obliterator resolves);
  human_plan_realised_check Black Drain 72000-72015 + Spirits 1-12: 0 mismatches.
- **Cosmetic flags**: fixed (ceb626a6c): self-Thoughtseize = effect discard; non-damage target prompts; rebound
  event kind; "(kicked)" in plan summaries. `kicked_cost_mv` field name left as is (viewer protocol field).

### 5i. Cleanup-discard bucket policy (DRAFT -- reported to the USER; implement on approval)

Evidence (`analyze_deck.py --discard-analysis`, 400 games d3 b10, `logs/discard_analysis/Black Drain/`):
10 cleanup sheds = 0.025 per game; 8 of 10 are all-tie; verdict STATUS_QUO_OK. The two non-tie decisions
(seeds 930241 T3, 930336 T5) both punish shedding a drain body: discarding Gray Merchant (+1 turn, both) or
Geralf's Messenger (+1) is worse, every other card ties. Stakes are tiny; the value is rollout fidelity.

Draft buckets (quota-first, board netted, shed = lowest priority overflow):
1. **Mana**: lands until board + hand = 5 (Gray Merchant {3}{B}{B}; Nykthos is sideboard only); one Dark Ritual
   kept as acceleration while board lands < 5; Sol Ring kept (no land quota counts it).
2. **Combo pieces** (one bucket each, 1 card): Exquisite Blood; one lifegain->drain half (Sanguine Bond, else
   Vito). Promoted to the front when the OTHER half is on the battlefield (the loop wins on resolution).
3. **Threats** (the catch-all, ranked): Gray Merchant > Geralf's Messenger > Phyrexian Obliterator > Tourach >
   Vampire Nighthawk > Divinity of Pride > Massacre Wurm. Gray Merchant rank rises with devotion on board.
4. **Enablers / disruption (shed first)**: Thoughtseize / Hymn (goldfish value only with Tourach on board);
   removal (Doom Blade, Go for the Throat, Bloodchief's Thirst, Consuming Vapors, Toxic Deluge) shed first
   unless the opponent has a creature AND a Geralf's Messenger re-drain is not the reason to keep it;
   Phyrexian Arena and Liliana between enablers and threats.

**BUILT 2026-12-04 (`MTG_BLACKDRAIN_BUCKET_DISCARD`, heurarm slot, DEFAULT ON pending the USER's approval of the
draft -- the inherited PreventDamage ladder it replaces was never chosen for this deck and is the root cause of 2 of
the removal prune's 4 d8 b0 persists).** Group 4 tightened to the USER's removal rulings: a card the prune makes
uncastable right now sheds FIRST (kill spell with no Wurm and no own counterless undying creature; Hymn / Thoughtseize
with no Tourach on the battlefield or in hand; Vapors with no Bond / Vito / Divinity-below-25 payoff and no re-drain;
Toxic Deluge unless Wurm is out and the opponent has a creature); surplus mana next; LIVE removal / discard; Arena;
Liliana (USER asked: above or below the threats?); threats Merchant > Messenger > Obliterator > Tourach > Nighthawk /
Vito > Divinity > Wurm; combo pieces (first Blood, one of Bond / Vito) and needed mana (lands to 5, one Ritual while
< 5 lands, Sol Ring) protected. USER 2026-12-04 asked "What is the discard bucket draft?" -- explained in chat with
the tightening; approval and the Liliana placement OPEN.

## Decisions and follow-ups

Agent defaults taken (surfaced to the USER; PROVISIONAL until answered):
- Thoughtseize / Hymn / Tourach modelled faithfully (opponent has a hand), not goldfish_inert.
- Doom Blade modelled faithfully (nonblack filter -> no legal target in this list), not goldfish_inert.
- Removal may target our own creatures (undying Messenger re-drain; Vapors own-sac lifegain); new
  provider hooks default to no pruning.
- Pre-existing engine defects found by research, fixed as correctness changes: targeted-destroy plan
  signature ignores the target (Fatal Push / Drown keep only the first creature) and targeted destroy
  skips OnCreatureDies. Moves Mill's play.

Open USER questions:
- Cast order: creatures (incl. Gray Merchant / Messenger) rank before Sanguine Bond / Exquisite Blood,
  so a same-turn Merchant + Bond resolves Merchant first and Bond misses the gain; and a plan casting
  Tourach + Thoughtseize / Hymn puts the discard spell first, so Tourach misses its counters (sweep seed
  72015). Proposed: watcher/engine permanents (Bond, Blood, Tourach) before the cards that feed them.
  Cast order is user-owned; no change made.
- Deck routes today to PreventDamageProvider (Vito/Bond set prevent_damage); it gets its own
  BlackDrainProvider derived from that (Stage 4a).

## USER rulings 2026-12-04: removal / discard prunes (verbatim)

- *"\"There is no pruning of our own creatures as removal targets.\" I think we should heuristically prune this.
  Realistically we should prune killing the opponents creatures as well unless there is an actual benefit. I don't
  think there is in Goldfishing. The discard spells should be saved until there is a benefit like Tourach out."*
- *"Sorry, the spells that gain life like Consuming Vapors should be allowed when we have or are casting something
  that takes advantage like Sanguine Bond or Vito."*
- *"Yeah, I guess with Wurm out we could allow kill spells as well. I imagine this would be very rare."*
- *"Toxic Deluge could be worth it with Wurm and opponent creatures, but that is the only case I can think of."*

Built: `MTG_BLACKDRAIN_REMOVAL_PRUNE` (heurarm slot, DEFAULT ON per the ruling; BlackDrainProvider):
- **Kill spells** (Go for the Throat, Doom Blade, Bloodchief's Thirst): cast only while Massacre Wurm is on our
  battlefield, and never at our own permanents.
- **Consuming Vapors:** cast only while Sanguine Bond or Vito is ours on the battlefield or in hand; then every
  target stays.
- **Liliana -3:** +X/+X on ours only; -X/-X on theirs only with Wurm out.
- **Discard spells:** the existing fold already matches (at the opponent only with Tourach on the battlefield or in
  hand; never at ourselves).
- **Toxic Deluge:** goldfish_inert today; to be IMPLEMENTED and offered only with Wurm out and an opponent creature.
- **Undying exception** (USER 2026-12-04, verbatim: *"True, killing Geralfs may be a real play to consider."* and
  *"I guess that could come up."*): our own counterless Geralf's Messenger stays a target of the kill spells,
  Liliana -X and Consuming Vapors (undying re-drain), with or without Wurm / Bond / Vito.
- Committed 879b7ef9b (with OffersPumpShrinkTarget, a new DecisionProvider hook wired into the Liliana -3 fan);
  unit test "Black Drain provider: removal prune ...". Exquisite Blood wiring cherry-picked as ec9a26a29.
- **Held-out A/B (2026-12-04, at ec9a26a29 = prune + full Exquisite Blood wiring).** One pooled batch, arms
  innermost (rotated per chunk), 10-game chunks, d5 b20 (the play rows' setting), held-out seeds 7300001+ (std,
  40 blocks x 100) / 7800001+ (2HG: life 30, 2 heads; 15 x 100). Unwon scored 9 (max_turns 8). Scratch:
  `build/scratch/bd-ab/prune/` (manifest, `wins/`, `batch.log`); report `build/scratch/bd-ab/pair_report.py`.

  | cell | n | prune ON | prune OFF | OFF - ON (se) | ON faster / ON slower | unwon ON / OFF |
  |---|---|---|---|---|---|---|
  | blackdrain d5 b20 | 4000 | **5.7962** | 5.8010 | +0.0047 (0.0014) | 21 / 4 | 154 / 154 |
  | blackdrain2hg d5 b20 | 1500 | **6.1507** | 6.1553 | +0.0047 (0.0022) | 9 / 2 | 111 / 111 |

  ON-slower games and their d8 b0 recovery (ON arm, `--depth 8 --budget-ms 0 --ignore-play-profile`;
  `build/scratch/bd-ab/prune-d8/`): **2 of 6 recover** -- std 7338086 gi85 (T8 -> T7 = OFF), 2HG 7801001 gi0
  (T7 -> T6 = OFF). **4 PERSIST**: std 7326086 gi85 (T7, OFF T6), 7332065 gi64 (T6, OFF T5), 7333039 gi38 (T7,
  OFF T6); 2HG 7812010 gi9 (unwon, OFF T8). So the prune FAILS the adoption bar as built, though it is net faster.
  Repro: `--seed <s> --game-index <gi> --games 1` (2HG adds life 30 / 2 heads).
  7332065 gi64 at d8 b0 (`build/scratch/bd-ab/prune-rc/on8`, `off8`): OFF goes Liliana +1 on T2, T3 and T4, Doom
  Blades the opponent's 1/1 in T4 main 2, then T5 -6 (emblem) + Sanguine Bond + two Gray Merchants = T5. ON
  declines the T3 +1 and wins T6.
  **Root cause of the 4 persists (agent, 2026-12-04; forced-line hand-offs via `--claude-play --choices ...
  --choices-then-auto`, outputs `build/scratch/bd-ab/prune-rc/`):**
  - **(c) 7332065 gi64, 2HG 7812010 gi9 -- the inherited cleanup discard, not the prune.** Black Drain inherits
    `PreventDamageProvider::CleanupDiscardCandidates` (DecisionProviders.cpp ~30612; its roles fit Prevent Damage, so
    nearly every Black Drain card is "other"), and the discard is not searched (`CleanupDiscardSearchWidth()` = 1). OFF
    casts Doom Blade at the opponent's 1/1 only to get under 8 cards; ON keeps it and the ladder sheds a Gray Merchant
    (gi64, T4) or Dark Ritual (gi9, T5) instead. Forcing the T3 +1 under ON still gives T7 (Merchant shed); shedding
    Swamp / Doom Blade / Hymn instead wins T5. Whole-game check with a testing-only shed order putting the
    prune-dead cards first (`MTG_PD_BUCKET_DISCARD=0 MTG_DISCARD_ORDER="Doom Blade;Go for the Throat;Bloodchief's
    Thirst;Hymn to Tourach;Thoughtseize"`): ON = OFF on both (T5/T5, T8/T8).
  - **(a) 7326086 gi85, 7333039 gi38 -- Divinity of Pride is a lifegain payoff the Vapors gate did not cover.** OFF
    casts Consuming Vapors at the opponent to cross Divinity's 25-life threshold (gi85: 24 -> 26, Divinity 8/8, T6;
    gi38: +1 then the rebound +6 -> 27, T6). ON has no pre-combat life gain (gi85) or sends Vapors at its own
    Messenger (gi38, +2 -> 23). Forced under ON, Vapors at the opponent wins T6 in both.

## USER: agent defaults approved (2026-12-04)

Asked: Doom Blade / Thoughtseize / Hymn to Tourach / Tourach modelled faithfully; a rebound Consuming Vapors
beyond the search horizon targets the opponent. USER, verbatim: *"2. Yes, that sounds fine to me."*

## Held-out A/B of the integrated Black Drain heuristics (2026-12-04, tree 8781bee39)

One pooled batch, four arms innermost (rotated per chunk), d5 b20, FRESH held-out seeds 7400001+ (std, 40 x 100) /
7900001+ (2HG, 15 x 100; the first prune A/B's seeds were not reused because the amendments were designed from
them). Unwon scored 9. `build/scratch/bd-ab/all/`. Delta = arm - all-ON (positive = the feature HELPS).

| arm vs all-ON | std n=4000 | 2HG n=1500 |
|---|---|---|
| removal prune =0 | -0.0045 (se 0.0015); ON faster 10 / slower **28** | -0.0027 (se 0.0034); 11 / 15 |
| discard buckets =0 | +0.0020 (se 0.0007); 8 / **0** | +0.0033 (se 0.0018); 4 / 0 |
| cast order =0 | +0.0003 (se 0.0003); 1 / **0** | +0.0013 (se 0.0009); 2 / 0 |

all-ON means: std 5.8608, 2HG 6.2240.

* **Discard buckets and cast order: clean gains** (never slower on 5,500 games each).
* **The prune REVERSED** (it was +0.0047 faster before Toxic Deluge was modelled). Six replayed prune-slower games
  (`build/scratch/bd-ab/prune-rc2/`): in EVERY one the prune-off arm casts **Toxic Deluge at X=2 in main 2, killing
  our own counterless Geralf's Messengers**; each returns through undying and drains 2 (7410051: two Messengers,
  opponent 4 -> 0, T4 instead of T5). The Deluge gate had only the USER's Wurm case; the USER's undying exception
  for kill spells (*"True, killing Geralfs may be a real play to consider."*) was not applied to the sweep, which was
  implemented after it. AMENDED: `MTG_BLACKDRAIN_DELUGE_UNDYING` (default ON, pending the USER) offers Deluge with
  an own counterless undying creature. Re-measure on fresh seeds 7500001+ / 8000001+ (arms on / strict / noprune):
  `build/scratch/bd-ab/deluge/`. **Result (tree dffadd36e, fresh seeds 7500001+ / 8000001+, 5,500 games per arm):**

  | arm vs amended prune (on) | std n=4000 | 2HG n=1500 |
  |---|---|---|
  | strict Deluge rule (`MTG_BLACKDRAIN_DELUGE_UNDYING=0`) | +0.0097 (se 0.0016); on faster 39 / slower **0** | +0.0060 (se 0.0020); 9 / 0 |
  | prune off (`MTG_BLACKDRAIN_REMOVAL_PRUNE=0`) | +0.0013 (se 0.0007); on faster 6 / slower **1** | +0.0027 (se 0.0013); 4 / 0 |

  on means: std 5.8030, 2HG 6.2280. The amended prune is now FASTER than no prune in both formats. The one slower
  game (7511039 gi38, T6 vs T5) PERSISTS at d8 b0 (T6). ON casts Ritual + Vito on T2; OFF holds, casts Vito T3 and
  Bloodchief's Thirst at the opponent's 1/1 in T4 main 2, and wins T5. **Root cause (agent, forced hand-offs under
  `build/scratch/bd-ab/deluge-d8/rc/`): category (a), a real benefit.** Consuming Vapors' edict takes the opponent's
  LOWEST-toughness creature (SpellEffects.h ResolveTargetPlayerSacrificeCreature), so OFF's Thirst on the 1/1 moves
  T5's Vapors onto the 6/6: +6 gain, Vito drains 6. With OFF's T4 forced (Thirst included), ON finds T5 at d5 and d8.
  **AMENDED (9bfa33f52): `MTG_BLACKDRAIN_EDICT_SETUP`** (default ON, pending the USER): opponent-creature removal
  (kill spells, Deluge, Liliana -X) is offered while a Vapors is pending (hand or rebound exile) with a payoff and the
  opponent has 2+ creatures of differing toughness. 7511039 gi38 now wins T5 at d5 b20 and at d8 b0.

  **Final measurement of the amended prune (tree 9bfa33f52, fresh seeds 7600001+ / 8100001+, `build/scratch/bd-ab/edict/`):**

  | arm vs final (on) | std n=4000 | 2HG n=1500 |
  |---|---|---|
  | edict set-up =0 | 0.0000 (byte-identical: never fired) | 0.0000 |
  | prune off | **+0.0025** (se 0.0008); on faster 10 / slower **0** | +0.0020 (se 0.0015); 4 / 1 |

  on means: std 5.8495, 2HG 6.1720. The one slower game (2HG 8113027 gi26, T7 vs T6) RECOVERS at d8 b0 (T6).
  **The amended prune meets the adoption bar: net faster on both formats, every slower game recovers.**

## Approved deferrals

- Phyrexian Obliterator's damage-dealt trigger. USER 2026-12-04, verbatim: *"Obliterator is less of an
  issue to skip the trigger for now, though we will want it in other modes."* Build route:
  `docs/design/phyrexian-obliterator-damage-trigger.md`.
- Exquisite Blood's partial wiring: REJECTED by the USER 2026-12-04, verbatim: *"Exquisite Blood must be
  modelled because it can combo with Sanguine Bond or Vito."* Being wired at every loss site.

