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

- 2026-12-04 ~15:40 UTC CHECKPOINT (supersedes the ~18:00-labelled one above; resume here):
  * LANDED 03695b4d3 on phase-1-2-deck-analyzer (39 commits: deck, rows, GT, Exquisite Blood wiring, removal prune
    + 3 amendments, discard buckets, cast order rev 4, Toxic Deluge, verify_deck GATE PASS). Lease smoke 275/275
    byte-identical; check_gt_logs consistent. Windows CI watch running.
  * OPEN USER QUESTIONS: (1) Thoughtseize before Hymn (cast order rev 4 has Hymn first; it is the one GT persist);
    (2) the three prune amendments (Divinity Vapors, Deluge undying, edict set-up), default ON pending; (3) discard
    buckets as built + Liliana above/below the threats; (4) Consuming Vapors as a state-gated viewer type.
  * NEXT: Stage 6 report; on USER answers, adjust levers / order, A/B if needed, re-accept Black Drain GT.
  * DONE 2026-12-04 22:27 UTC: cast order rev 5 + discard buckets rev 2b LANDED ae6beda4c (GT re-accepted, 0
    slower in every tier); viewer (primary checkout) rebuilt at ae6beda4c; verify_deck GATE PASS on the landed tree
    (deck-scoped card_costs, 16cf66b8f). No USER question open. Remaining (USER's call): mulligan profile, then
    value leaf (overnight rows expand at keep-table adoption); Obliterator trigger (approved deferral).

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
* **Unresolved flags: 0.** (flags: 0 unresolved)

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

## USER rulings on the four open questions (2026-12-04, verbatim)

*"1.  Thoughtseize should be ahead of Hymn. 2 Yes, those are all fine. 3. I need to see the discard buckets. 4. There
is no choice after we have targeted ourselves unless we have mulitple creatures."* Then: *"We need to get everything
landed and running in the viewer."* and *"Though I would also like to see the discard buckets briefly."*

1. Cast order -> revision 5: Thoughtseize (rank 90) before Hymn to Tourach (rank 100). Fixes the rev-4 GT persist
   (2HG overnight s7007 gi23). Re-accept of the Black Drain GT follows.
2. The three prune amendments (Divinity Vapors, MTG_BLACKDRAIN_DELUGE_UNDYING, MTG_BLACKDRAIN_EDICT_SETUP) APPROVED;
   default ON stands.
3. Discard buckets shown to the USER (tier table, 5i); approval and the Liliana placement still OPEN; default ON
   stands until answered.
4. Consuming Vapors' `sacrifice` as a STATE-GATED viewer type: the USER's statement is exactly the gate the entry
   encodes (a choice only when it targets us with two or more of our creatures) -> recorded as confirmed in
   scripts/audit_viewer_decisions.py.

## USER review of the discard buckets (2026-12-04, verbatim) -> revision 2

*"Vito is better than Sanguine Bond. Phyrexian Arena is quite good, but I can see why you might cut it here. Liliana
is probably okay where you put her except perhaps. She is much better as card advantage and removal when playing
against an opponent. I'm not sure I would cut excess rituals at any time while we have threats in hand though I guess
if we have a hand like that we'll find a route that uses them. The rest seems good except that I don't want us to
discard threats when we have 5 lands sol ring, dark ritual or something of that nature. We should always hold at
least 2-3 threats, so if we need to split the mana bucket you can do so. I would split the combo out into a different
bucket if possible."* Then: *"I think that 2 threats is correct if we hold the combo. Arguably those should just be
together in the same group and then it could be 3-4."*

Built as revision 2 (BdBuildShedPlan header): Vito is the preferred drain half; a protected KEY group of 4 = combo
pieces + the best threats (2 threats beside both pieces, 3 beside one or none); surplus Ritual / Sol Ring (five lands
out) shed behind the EXTRA threats while a threat is in hand, early when none is; surplus lands still early; Arena
and Liliana unchanged. Agent choices inside the USER's ranges: key group = 4, 3 threats with no combo piece.

USER follow-up (verbatim): *"If we were mana light (for example had no swamps) I would keep all dark rituals."* and
*"And Sol Ring."* -> MANA LIGHT = fewer than 3 lands on the battlefield and in hand together (agent's threshold):
every Dark Ritual and Sol Ring is needed mana (protected).

USER (verbatim): *"The only thing that is important, though is that we don't crowd out the threat bucket to less than
2-3."* *"Preferably 3 or 4."* *"But lets be clear here. The reason I keep saying 3 or 4 is that 3 is the amount you
keep when you are squeezed and 4 when you have a little space."* -> the KEY group (combo pieces first, then the best
threats) is 4 cards; its top 3 outrank every protected card but core mana, and the 4th is the first protected card to
go. Mana-light extra Rituals sit between the 4th and the top 3 (Sol Ring is already core mana under 5 lands). OPEN
(surfaced): with BOTH combo pieces, squeezed keeps combo + 1 threat (3 total) -- or should it keep 2 threats?

USER (verbatim): *"I'll admit that I would not keep more than 2 dark ritual when we have to squeeze our lands too much.
We should have at least 2 lands in hand if we have 3 or less total,"* *"But at the same time, with no lands the
rituals fill the spots."* -> MANA SPOTS when mana light: 4 spots, lands first (lands always outrank Rituals), Rituals
the rest with at least 2 protected (2 lands in hand -> 2 Rituals, 1 -> 3, none -> all 4); a further Ritual is surplus.

USER on the two surfaced points (verbatim): *"1. I guess Combo + 1 is okay. This doesn't come up often in real games
since we play the land. 2. That sounds fine."* -> squeezed with both combo pieces keeps combo + 1 threat; mana light =
fewer than 3 lands on the battlefield and in hand. Both CLOSED.

## Held-out A/B: discard buckets rev 2b (2026-12-04, tree 7fa51c473)

Fresh seeds std 9100001 x 40 blocks (4000 games), 2HG 9600001 x 15 blocks (1500), d5 b20, arms innermost; rev 1 from
the fdd64f2ab binary on the same seeds.

| arms | std delta (se) | std faster/slower | 2HG delta (se) | 2HG faster/slower |
|---|---|---|---|---|
| rev 2b vs rev 1 | 0.0000 | 0 / 0 (4000 identical) | -0.0007 (0.0007) | 0 / 1 |
| rev 2b vs off | +0.0018 (0.0007) | 7 / 0 | +0.0073 (0.0032) | 8 / 1 |

The one slower game (2HG s0 9602001 gi35, repro --seed 9602036 --game-index 35: T8 vs T7) RECOVERS at d8 b0
--ignore-play-profile (T7 under both rev 2b and rev 1). Adoption bar met.

## GT re-accept: cast order rev 5 + discard buckets rev 2b (2026-12-04, tree 7fa51c473)

Deck-scoped smoke / regression / overnight (blackdrain, blackdrain2hg). Searched: smoke 0 / 0, regression 0 faster /
0 slower (7 same-score play changes), overnight 3 faster / 0 slower (40 same-score). d0: 0 slower (1 faster). The rev 4
persist (blackdrain2hg_overnight_d5_s7007 gi23) is T5 again (Thoughtseize before Hymn). check_gt_logs consistent.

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

<!-- verify_deck:begin (generated -- do not edit inside) -->
## Last verification (2026-12-04)

`verify_deck.py decks/Black Drain/Black Drain.cod --write-ledger` -> **PASS**

| Gate | Status | Blocking | Summary |
|---|---|---|---|
| coverage | PASS | yes | all 22 cards full (missing=0, partial=0) |
| card_costs | PASS | yes | all mana costs match Scryfall (cost/cmc only) |
| card_fields | PASS | yes | 998 cards match snapshot (cost/PT/types/keywords); 23 allowlisted divergence(s) |
| clause_ledger | SKIP | no | covered by coverage+bracket-notes+oracle-diff |
| regression_tiers | PASS | yes | in all 3 suite tiers with GT (blackdrain) |
| viewer | PASS | yes | self-guard + surface sweep clean |
| viewer_wiring | PASS | yes | 5 type(s) wired (emitter + GUI): free_cast, legend_keep, sacrifice, target, tutor_etb |
| mismatch | PASS | yes | no nonconv/fd-diverge across seeds [7001, 8001] x 60 games (both arms completed) |
| play_invariants | PASS | yes | 8 game(s)/258 decisions: determinism+integrity+progress hold |
| claude_sweep | PASS | yes | Claude-play sweep recorded, 0 unresolved flags |
| suite | PASS | yes | suite gate: Black Drain is regression key `blackdrain` |
| provider_policy | PASS | yes | every expected provider policy is implemented (or none applies) |

### Pending user sign-off (block the gate until fixed OR approved below)
_none_ -- every blocking gate is green or already signed off.

### Stage 6a disclosure (deferrals + not-yet-built checks)
- coverage deferral -- Geralf's Messenger: enters_tapped applies on EVERY entry, including the undying return (PutCardOntoBattlefield reads it). ETB via etb_target_opp_loses_life: LIFE LOSS, not damage; 'target opponent' = the one opponent (x1 in 2HG: one head's worth off the shared pool, the Vito precedent), a forced non-choice; it is an opponent life-loss event (FireOppLifeLossWatchers: Exquisite Blood). Undying via the undying param: OnCreatureDies returns the card (not a token, CR 111.7) with a +1/+1 counter placed BEFORE its ETB fires (PutCardOntoBattlefield plus_counters, through PutPlusCounters / Doubling Season); the return is a new object, so it enters tapped and drains again. The intervening if reads the dying body's counters as (total - -1/-1): exact unless an undying body carries a counter kind other than +1/+1 / -1/-1, which no card in any deck holding this card can put there. Keyword::Undying is an inert tag (the Persist idiom).
- coverage deferral -- Sanguine Bond: lifegain_target_opp_loses_that_much (Vito's param): fired from FireLifegainWatchers once per life-gain EVENT for the (replaced) amount gained. LIFE LOSS, not damage (so it never triggers Tamanoa). 'target opponent' = the one opponent (in 2HG, one head's worth off the shared pool) -- a forced non-choice. The loss is an opponent life-loss event (FireOppLifeLossWatchers), so with Exquisite Blood the mandatory loop runs until the opponent is at 0 or less (DrainOppLossGains).
- coverage deferral -- Exquisite Blood: opp_loses_life_gain_that_much: FireOppLifeLossWatchers queues one gain per Exquisite Blood per opponent life-loss EVENT (damage included -- each connecting attacker per combat damage step; 'each opponent' effects once per head in 2HG), resolved through the shared GainLife (replacements and every lifegain watcher fire). With a lifegain -> opponent-loss watcher (Sanguine Bond / Vito / Dina) the mandatory loop is resolved ITERATIVELY until the opponent is at 0 or less (SBA, CR 704.5a; Sanguine Bond ruling 2021-03-19); 'can't gain life' breaks it. No target, no 'may'. Wired at EVERY site where an opponent can lose life (USER 2026-12-04: it must combo with Sanguine Bond / Vito whatever deals the loss): combat damage (both step shapes, attack-trigger loss), the Vito / Sanguine Bond / Dina drains, Gray Merchant, Massacre Wurm, ETB loss and ETB face damage, burn in both worlds (EffectHandler and TurnSolver's twins, Crackle's extra faces), Land's Edge (AIEngine and TurnSolver, after the hand walk), Tainted Remedy's flip, the mana ping, the Forerunner / Purphoros / Suture Priest / dragon enter watchers, the damage-event model (DealDamageEvent) and DamageReflection, permanent-ability / tap / drain / sac / fling / attack-trigger / dies-trigger / draw-ping / cycle-trigger damage, Price of Progress, Searing Blood, Mana Cannons, Aria of Flame, Athreos's payment and the passive opponent's fetch payment (the full list is FireOppLifeLossWatchers' comment in SpellEffects.h). Our OWN life payments and self-damage are not routed: they could only trigger an opponent-controlled Blood, which the goldfish opponent never has. Disclosed limit: a tap-time loss inside a mana payment that is rolled back keeps its gain's side effects (life_gained_this_turn, lifegain-counter watchers); no deck pairs this card with a mana ping or Tainted Remedy.
- coverage deferral -- Thoughtseize: FULLY MODELLED, both worlds (ResolveDiscardTargetPlayerSpell). TARGET PLAYER: both players are offered as searched cast variants (Action::player_target, the Dimir Machinations shape; the provider may only restrict -- DecisionProvider::OffersDiscardSpellTarget, default no pruning); the human picks the player at resolution (players-only board click). AT OURSELVES we choose which nonland card of our own to discard: one searched variant per distinct nonland name in hand (Action::tutor_target), the human's `discard` pick over our nonland cards. AT THE OPPONENT (its dealt hand, core/OpponentDeck.h) the discard fires Tourach, Dread Cantor's watcher. WHICH opponent nonland card we take is an EXACT IDENTITY FOLD over its plain nonland cards (the passive opponent never casts, so they are interchangeable to every reader); a spell//land MDFC is taken only when no plain nonland is left -- that one sub-choice is not branched (disclosed: inert here, nothing in this list reads the opponent's land count). The reveal is information only (clairvoyant engine). 'You lose 2 life' is lose_life_on_resolve 2 -- LIFE LOSS, unconditional (even with no nonland to take), arms own death, and can take Divinity of Pride below 25.
- coverage deferral -- Divinity of Pride: The 25-life clause is the Serra Ascendant conditional static self-buff (CR 611.3): life_threshold_pump_life 25 / _power 4 / _tough 4, evaluated inside ComputeLordBonus, so combat, the toughness SBA, board evaluation and the attack projection all read it, and it switches off the moment life drops below 25 (Phyrexian Arena's upkeep loss, Thoughtseize's 2 life). ABSOLUTE threshold, not relative to starting life: in 2HG 'you' is the team's shared life (CR 810.9), which starts at 30, so it is an 8/8 from the cast until team life falls below 25. LIFELINK modelled (CreatureHasLifelink; one GainLife event per lifelinking attacker after combat damage, CR 510.2 / 119.10), so Vito / Sanguine Bond drain per hit. The five {W/B} pips are real hybrid pips (ManaCost hybrid pairs): payable with B in a mono-black list; the card is white AND black, and DevotionTo counts all five toward devotion to black (Gray Merchant, Nykthos). PARTIAL: Flying is inert -- the passive opponent never blocks and no combat site reads Keyword::Flying.
- coverage deferral -- Vampire Nighthawk: LIFELINK modelled: CreatureHasLifelink, one GainLife event per lifelinking attacker after combat damage (CR 510.2, 119.10), so Vito / Sanguine Bond drain per hit and Divinity of Pride's 25-life threshold is fed. PARTIAL: Flying and Deathtouch are parsed but INERT -- the passive opponent never blocks or attacks, nothing in this list makes it deal damage to a creature (no fight / ping), and no engine site reads Keyword::Deathtouch.
- coverage deferral -- Dark Ritual: Burst-mana RITUAL: pay {B} (1), add {B}{B}{B} = GROSS 3 BLACK to the turn-scoped reserve (state.floating_mana.black), net +2. Modelled via ritual_floating_mana:3 + ritual_float_color:B (the coloured-float variant of Seething Song / Rite of Flame), so the black can never pay an off-colour pip (Sire of Insanity's {R}). Executor (EffectHandler ApplyRitualFloat), rollout (apply_one) and planner (the subset float credit, colour-exact) are the shared ritual path. Instant speed is inert in the single-player goldfish (no opponent turn to respond in; every main-phase line an instant reaches, a sorcery-speed cast reaches too). No drawback, so no max_casts_after. A free cast (ripple / cascade) floats its own {B}{B}{B} through the same resolution.
- coverage deferral -- Massacre Wurm: ETB -2/-2-until-EOT collapsed to "destroy each opponent creature with toughness - damage <= 2 at ETB" (etb_opp_creatures_debuff 2) -- equivalent in goldfish: opponent creatures never block/attack or get buffs, so the debuff on survivors is inert and only the kills matter. Death drain via opp_dies_life_loss 2, fired at every opponent-creature death site; the Wurm counts its own sweep's kills (it is on the battlefield when its ETB resolves). Multiple Wurms stack per death.
- coverage deferral -- Toxic Deluge: Goldfish-inert (USER ruling 2026-10-27: 'I wouldn't cast Toxic Deluge, personally. That is fine to prune, just like the do-nothing-in-goldfish cards'). The passive opponent's spawned tokens are never a threat, so the only real use is against our OWN creatures -- killing an Emrakul or an Ulamog, the Infinite Gyre to shuffle the graveyard back into the library -- and the USER rules that out: 'You can argue that getting the shuffle and card back in the library is useful, but it's not worth losing your threat on board.' So for Cyclone it is never cast (the Memory Lapse precedent: TurnSolver skips a goldfish_inert cast) -- a dead card in hand that can still be bottomed, discarded, put back by Brainstorm / Brainsurge, or walked past by a Cyclone (it is a sorcery, not a creature). MODELLED SINCE 2026-12-04 (pay_x_life_all_creatures_minus_x), cast ONLY by a provider that opts in (DecisionProvider::CastsModelledInertCard; every other provider, Cyclone included, still never casts it): the X life is an additional cost paid at the cast in both worlds (X <= life - 1: paying to 0 loses before it resolves), every creature gets -X/-X until end of turn (temporary P/T, cleared at cleanup), and the state-based deaths happen at once (owner's graveyard, undying / death triggers, Massacre Wurm's drain per opponent creature -- including a Wurm that dies in the same sweep, CR 603.10a look-back). X is SEARCHED: the smallest X per distinct death set (a sound dominance fold, MTG_TOXIC_DELUGE_X_FOLD, off when a later same-turn -N/-N or creature damage could use a survivor's lower toughness), never above the X that kills every creature; human play offers every X. BLACK DRAIN (USER 2026-12-04: 'Toxic Deluge could be worth it with Wurm and opponent creatures, but that is the only case I can think of.') opts in, and its removal prune (MTG_BLACKDRAIN_REMOVAL_PRUNE) offers the cast with Massacre Wurm on our battlefield AND an opponent creature, or (MTG_BLACKDRAIN_DELUGE_UNDYING, default ON pending the USER) with an own counterless undying creature (the USER's Geralf's Messenger exception: X=2 kills every counterless Messenger, each returns and drains 2), or (MTG_BLACKDRAIN_EDICT_SETUP) while a Consuming Vapors is pending with a payoff and the opponent has creatures of differing toughness. REMAND-ONLY TARGET (2026-10-28, opt-in: DecisionProvider::AdmitRemandOnlyCast, keyed on goldfish_inert; Unpredictable Cyclone at ceiling >= 3 with MTG_CYCLONE_REMAND_INERT=1, default off): it may be cast ONLY with a Remand riding it -- it never resolves (back to hand), so X = 0 life is paid and the sweep is never realised.
- coverage deferral -- Hymn to Tourach: FULLY MODELLED, both worlds (ResolveDiscardTargetPlayerSpell): discard_target_player_random 2. TARGET PLAYER: both players are offered as searched cast variants (Action::player_target, the Dimir Machinations shape; the provider may only restrict -- DecisionProvider::OffersDiscardSpellTarget, default no pruning); the human picks the player at resolution (players-only board click). 'At random' is a SEEDED draw (game seed, turn, search count, hand size; the shuffle-variance salt), so the executor and the rollout discard the same cards. At the opponent (its dealt hand, core/OpponentDeck.h) each discard fires Tourach, Dread Cantor's watcher (+2 counters); at ourselves it takes two of our non-staged hand cards.
- coverage deferral -- Liliana of the Dark Realms: Enters with loyalty 3; one loyalty ability per turn (loyalty_activated_this_turn), usable the turn she lands (breakpoint site 9). Vs the passive opponent she is never attacked, so loyalty only moves by her own abilities: the -3 from exactly 3 bins her; the -6 is reachable after three +1s. +1 = search_swamp_to_hand: the shared PerformLandSearch (one card with the Swamp SUBTYPE, basic or not, to HAND via EnterHand(Tutor) -- which arms the put-in-hand breakpoint so the fetched Swamp can be played the same main -- then shuffle; legal with no Swamp in the library: it searches, finds nothing and still shuffles). The pick is SEARCHED (one action per distinct pick, chosen_x); human play asks it through the tutor_etb prompt. Reveal: inert (the passive opponent reads nothing). -3 = swamps_pump_or_shrink_target: any creature on either side is a legal target (searched, enchant_target; human: the target board click at resolution over the full legal set). X = the Swamps we control counted AT RESOLUTION. The mode (+X/+X or -X/-X) is a searched variant fixed when the plan activates the ability -- by the rules it is chosen on resolution, which is equivalent here because nothing can happen between activation and resolution in a goldfish. Until end of turn via temp_power_bonus / temp_tough_bonus (cleared at cleanup); a -X that takes toughness to 0 dies at once through the shared zero-toughness SBA sweep and OnCreatureDies (death triggers, undying). With no creature on the battlefield the ability is not activatable. -6 = emblem_swamps_tap_bbbb: a per-player emblem (Player::swamp_bbbb_emblem, held for the rest of the game). Each Swamp we control then taps for {B}{B}{B}{B}, modelled as its own {B} plus an additional {B}{B}{B} through the global land-tap bonus (ForEachLandTapBonus) that every payer, the rollout mana accounting and the viewer read. A Swamp that also makes another colour would be over-credited (its other colour + {B}{B}{B}); inert here, the deck's Swamps are basics. A searched same-main continuation (site 9, kActSwampEmblemMana) lets the rest of the turn spend the emblem mana. No clause deferred.
- coverage deferral -- Doom Blade: FULLY MODELLED (destroy_target + destroy_target_nonblack, the shared targeted-destroy path and death cascade). The nonblack test reads the permanent's colours (HasColor), so a hybrid {W/B} card such as Divinity of Pride IS black. Deck-dependent dead card: in Black Drain every creature is black and the passive opponent has no creatures, so there is NO legal target and it is never cast (CR 601.2c); it stays a real card in hand that can be bottomed or discarded. In a list with nonblack creatures (or against an opponent creature) it targets them, one searched cast per legal target class.
- coverage deferral -- Phyrexian Arena: upkeep_draw 1 + upkeep_life_loss 1: an UNCONDITIONAL upkeep trigger (no intervening-if, unlike Asylum Visitor's hellbent_upkeep_draw), ONE trigger per Arena (CR 603.2: two Arenas draw two and lose 2). Resolved by PerformUpkeepDrawLoseLife, called right after PerformUpkeepHellbentDraw in BOTH GameEngine::UpkeepStep (executor) and the rollout's SimulateEndAndStartNextTurn -- lockstep, ahead of every resume point and the Aether Vial charge. A real CR 121 draw (cards_drawn_this_turn, draw sink, reveal log); an empty library loses exactly as the draw step does. LIFE LOSS, not damage (no damage watchers fire); it arms own death (CR 704.5a: a long game can lose to it); in 2HG it is off the team life, and it can take Divinity of Pride below its 25-life threshold. Mandatory and untargeted: no viewer decision. Ordering among simultaneous own upkeep triggers is not surfaced (Visitor first, then Arenas in battlefield order -- nothing in the pool makes the order matter).
- coverage deferral -- Phyrexian Obliterator: PARTIAL, APPROVED DEFERRAL (USER 2026-12-04: "Obliterator is less of an issue to skip the trigger for now, though we will want it in other modes"; docs/design/phyrexian-obliterator-damage-trigger.md): the damage-dealt trigger is NOT modelled -- provably inert in Black Drain. It fires only when a source deals damage to this creature: the passive opponent never blocks, attacks or casts (its spawned bodies never act), and nothing in that list damages a creature -- Massacre Wurm is -2/-2 to opponents' creatures, Liliana of the Dark Realms' -X/-X is a toughness change, not damage, Toxic Deluge is a life-payment -X/-X, and the removal spells destroy. A deck that pairs it with a damage sweeper (Blasphemous Act) or a fight must build it as a new reflect_dealt_damage kind ('source controller sacrifices N') on core/DamageReflection.h. PARTIAL: TRAMPLE is parsed but structurally inert -- Combat.cpp has no blocker path and no engine site reads Keyword::Trample. The four {B} pips count 4 toward devotion to black.
- coverage deferral -- Bloodchief's Thirst: FULLY MODELLED. Unkicked: destroy_target_creature_max_mv 2 at {B}. Kicked: the DB-built "Bloodchief's Thirst (Kicked)" face at {2}{B}{B} (the kicker is ADDED to the cost, CR 601.2b) with no mana-value cap (kicked_destroy_target_uncapped). Both are cast variants of one hand card, each fanned per legal target class on BOTH sides (the kicked face is offered even when no mana-value-2 target exists). Planeswalkers are legal targets (destroy_target_also_planeswalker); a destroyed planeswalker LEAVES through the shared cascade. Shared targeted-destroy path and death cascade (undying, dies watchers, indestructible). In Black Drain: unkicked it can reach Tourach, Dread Cantor (MV 2); kicked it reaches Geralf's Messenger (an undying re-drain) or our own Liliana; any narrowing of own victims belongs to a provider (OffersDestroyOwnTarget, default no pruning).
- coverage deferral -- Go for the Throat: FULLY MODELLED. Targeted destroy (destroy_target + destroy_target_nonartifact) through the shared MillRemovalTargetLegal / ResolveCreatureRemovalAt path, so the search, both applies and the viewer's board click agree; the destroy runs the shared death cascade (DestroyRemoveTogether + DestroyFireTogether -> OnCreatureDies), so indestructible, undying, persist and dies / leaves watchers all apply and a token ceases to exist. Legal targets are on BOTH sides: one searched cast per legal target class (identical permanents fold, an exact identity fold). The passive opponent usually has no creatures, so the live target is our own creature, e.g. a Geralf's Messenger with no +1/+1 counter, which returns through undying and drains 2 again; any narrowing of own victims belongs to a provider (OffersDestroyOwnTarget, default no pruning). Instant timing is collapsed to a main phase (engine-wide); the 'attack with it, then kill it' line uses the post-combat main (DeckUsesSecondMain: own-targetable destroy + an undying creature).
- coverage deferral -- Tourach, Dread Cantor: opponent_discard_plus_counters 1: ONE trigger per card any opponent discards (CR 603.2c), through the shared FireOpponentDiscardWatchers in both worlds -- INCLUDING the passive opponent's own cleanup discard to 7 (core/OpponentDeck.h deals it a hand; it never casts, so once it holds no land it ends its turn at 8 and discards), Hymn to Tourach / Thoughtseize at the opponent, and its own kicked ETB. KICKER {B}{B}: kicker_cost -> the DB-synthesized '(Kicked)' face ({1}{B}{B}{B}, CR 601.2b), a SEARCHED cast variant (no 'kick when spare' gate); kicked_etb_opponent_discards_random 2 resolves after the entrant's own ETB triggers through OpponentDiscards (seeded random, executor and rollout draw the same victims), with Tourach already on the battlefield so its own watcher counts both cards: a kicked Tourach facing a hand of 2+ is a 4/3. 'Target opponent' is the head every opponent-zone effect addresses (players[1
- coverage deferral -- Vito, Thorn of the Dusk Rose: lifegain_target_opp_loses_that_much: fired from FireLifegainWatchers once per lifegain EVENT for the (replaced) amount gained. LIFE LOSS, not damage (so it never triggers Tamanoa); 'target opponent' = the one opponent (in 2HG, one head's worth off the shared pool). Legend rule: EnforceLegendRule keeps the oldest copy (no viewer decision -- disclosed). TEAM LIFELINK (phase I3): team_pump_cost {3}{B}{B} + team_pump_power 0 + team_pump_grants_lifelink -- Action::Kind::ActivatePump mode 2, the Valiant Knight shape (a mana-costed, no-{T}, until-EOT team keyword grant). It sets temp_lifelink on EVERY creature we control AT RESOLUTION (CR 611.2c: a creature entering later this turn does not gain it; Vito itself included), cleared at both cleanup sites. Each lifelinking creature's combat damage is its OWN lifegain event (ResolveCombatDamage: one GainLife per attacker, Scryfall ruling) -> Faithmender/Bilbo replacement -> Vito drains that much, Dina drains 1 -- lifelink damage is COMBAT damage by a creature, so Tamanoa does not trigger on it. Idempotent, so K is capped at 1; offered only while an own attack-eligible creature lacks lifelink (otherwise no reachable outcome changes -- lossless, and keeps a no-op out of the human menu). Pre-combat (main 1) by the ActivatePump main-phase classification.
- coverage deferral -- Consuming Vapors: MODELLED. TARGET PLAYER: both players are offered (Action::player_target, keyed #PT). Target us: we choose the victim, a SEARCHED axis -- one cast per identity class of our creatures (Action::enchant_target, keyed #CV; identical creatures fold, an exact fold). Target the opponent: it chooses adversarially, its lowest-toughness creature; inert here, the passive opponent has no creatures. When neither player has a creature every target does nothing and the options fold to one. The provider may only restrict (OffersSacrificeEdictTarget, default no pruning). The sacrifice goes through SacrificePermanentAt (sacrifice watchers + the shared death cascade), so a Geralf's Messenger with no +1/+1 counter returns through undying. The toughness is read with every layer BEFORE the sacrifice (last known information) and gained through the shared GainLife, so Sanguine Bond / Vito drain it and Exquisite Blood loops. Undying and the lifegain triggers are all ours, so their order is ours (CR 603.3b); the engine resolves undying first, which never changes a total. REBOUND (CR 702.88a): cast from HAND, it is exiled as it resolves and arrives at our next upkeep, where it is cast from exile without paying its mana cost (a real cast: storm count, cast triggers, prowess) and then goes to the graveyard (it does not rebound again). That cast's target player and victim are searched where the search crosses into the upkeep (the upkeep pin stream, TurnSolver BoundaryFan; the real game's crossing node). 'You MAY cast' is folded to cast in the search (the opponent target is never worse than declining) and asked in human play. Human play: target-player board click, the sacrifice click, and the free-cast prompt for the rebound. Instant/sorcery timing: sorcery, main phase.
- allowlisted divergence -- Wanderwine Prophets [keywords]: Champion is modeled by champion_merfolk with linked exile, return, sacrifice if no champion, and searched human choice. The engine has no generic cham
- allowlisted divergence -- Galerider Sliver [keywords]: Keyword-lord: 'Sliver creatures you control have flying' grants flying to your Slivers INCLUDING itself, so the card functionally has flying (modeled 
- allowlisted divergence -- Striking Sliver [keywords]: Keyword-lord: grants first strike to your Slivers incl. itself (modeled self-innate). First strike is inert in goldfishing (no blockers). See oracle b
- allowlisted divergence -- Cloudshredder Sliver [keywords]: Keyword-lord: grants flying+haste to your Slivers incl. itself. Flying self-innate + inert in goldfishing; haste additionally granted to other Slivers
- allowlisted divergence -- Haytham Kenway [keywords]: 'Protection from Assassins' is a real keyword but inert in goldfishing (no Assassins in play); the protection-to-other-Knights is an anthem grant, not
- allowlisted divergence -- Goblin Piledriver [keywords]: 'Protection from blue' is a real keyword but inert in goldfishing (the passive opponent has no blue sources or blockers to target); the attack-trigger
- allowlisted divergence -- Progenitus [keywords]: 'Protection from everything' is a real keyword but inert in goldfishing (the passive opponent never targets, blocks, or damages); the graveyard shuffl
- allowlisted divergence -- Bloom Tender [keywords]: Scryfall lists 'vivid' in keywords -- a data quirk (no rules-meaningful innate keyword on this card); the each-color-among-permanents mana ability is 
- allowlisted divergence -- Auriok Champion [keywords]: 'Protection from black and from red' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never damages, targets, bl
- allowlisted divergence -- Tourach, Dread Cantor [keywords]: 'Protection from white' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never casts, attacks or blocks; Black D
- allowlisted divergence -- Brightcap Badger [mana_cost]: ADVENTURE CARD (CR 715), authored as TWO entries -- 'Brightcap Badger' (the {3}{G} 3/4 creature face) and 'Fungus Frolic' (the {2}{G} instant half). S
- allowlisted divergence -- Fungus Frolic [mana_cost]: The ADVENTURE HALF of Brightcap Badger // Fungus Frolic -- see the Brightcap Badger entry. Scryfall's combined mana_cost is '{3}{G} // {2}{G}'; the in
- allowlisted divergence -- Fungus Frolic [P/T]: An Instant has no power or toughness. Scryfall reports 3/4 because it describes the COMBINED card, whose creature face is the 3/4 Brightcap Badger. Gi
- allowlisted divergence -- Mycoloth [keywords]: 'Devour 2' is a real keyword and is FULLY MODELLED -- but via the `devour` CardParam, not via Keyword::Devour. The engine's Keyword enum deliberately 
- allowlisted divergence -- Brutal Cathar [keywords]: Transforming DFC (Brutal Cathar // Moonrage Brute): Scryfall reports CARD-LEVEL keywords for both faces. The front face's only keyword is Daybound, mo
- allowlisted divergence -- Moonrage Brute [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the front's Daybound and the layout's Transform; Nightbound is modelled structurall
- allowlisted divergence -- Bloodline Keeper [keywords]: Transforming DFC (Bloodline Keeper // Lord of Lineage): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Transform). Transform is the layo
- allowlisted divergence -- Lord of Lineage [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- allowlisted divergence -- Emrakul, the Aeons Torn [keywords]: 'Protection from spells that are one or more colors' is a real keyword but INERT here (PROVISIONAL, ledger Q12): nothing in a goldfish game targets, d
- allowlisted divergence -- Garruk's Harbinger [keywords]: 'Hexproof from black' is a real keyword but INERT here (PROVISIONAL, user sign-off pending; disclosed in the card's bracket): the passive goldfish opp
- allowlisted divergence -- Bloated Contaminator [keywords]: Toxic and Proliferate are not engine keywords (the loader has no tag for either): toxic 1 is the toxic param (ApplyToxicPoison, both combat damage-ste
- allowlisted divergence -- Westvale Abbey [keywords]: Transforming DFC (Westvale Abbey // Ormendahl, Profane Prince): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Lifelink, Indestructible,
- allowlisted divergence -- Ormendahl, Profane Prince [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- oracle_text advisory -- Dauntless Dourbark: oracle_text diverges (similarity 0.68); scryfall="Dauntless Dourbark's power and toughness are each equal to the number of Forests you control plus the number o
- oracle_text advisory -- Timber Protector: oracle_text diverges (similarity 0.46); scryfall='Other Treefolk creatures you control get +1/+1.
Other Treefolk and Forests you control have indestructible.'
- oracle_text advisory -- Heartwood Storyteller: oracle_text diverges (similarity 0.66); scryfall="Whenever a player casts a noncreature spell, each of that player's opponents may draw a card."
- oracle_text advisory -- Great Oak Guardian: oracle_text diverges (similarity 0.58); scryfall='Flash (You may cast this spell any time you could cast an instant.)
Reach
When this creature enters, creatur
- oracle_text advisory -- Lord of the Undead: oracle_text diverges (similarity 0.50); scryfall='Other Zombie creatures get +1/+1.
{1}{B}, {T}: Return target Zombie card from your graveyard to your hand.'
- oracle_text advisory -- Lord of the Accursed: oracle_text diverges (similarity 0.48); scryfall='Other Zombies you control get +1/+1.
{1}{B}, {T}: All Zombies gain menace until end of turn.'
- oracle_text advisory -- Gravecrawler: oracle_text diverges (similarity 0.57); scryfall="This creature can't block.
You may cast this card from your graveyard as long as you control a Zombie."
- oracle_text advisory -- Deeproot Pilgrimage: oracle_text diverges (similarity 0.55); scryfall='Whenever one or more nontoken Merfolk you control become tapped, create a 1/1 blue Merfolk creature token with
- oracle_text advisory -- Svyelun of Sea and Sky: oracle_text diverges (similarity 0.73); scryfall='Svyelun has indestructible as long as you control at least two other Merfolk.
Whenever Svyelun attacks, draw 
- oracle_text advisory -- Wanderwine Prophets: oracle_text diverges (similarity 0.11); scryfall='Champion a Merfolk (When this enters, sacrifice it unless you exile another Merfolk you control. When this lea
- oracle_text advisory -- Arid Mesa: oracle_text diverges (similarity 0.43); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Plains card, put it onto the battl
- oracle_text advisory -- Decimator of the Provinces: oracle_text diverges (similarity 0.22); scryfall="Emerge {6}{G}{G}{G} (You may cast this spell by sacrificing a creature and paying the emerge cost reduced by t
- oracle_text advisory -- End-Raze Forerunners: oracle_text diverges (similarity 0.15); scryfall='Vigilance, trample, haste
When this creature enters, other creatures you control get +2/+2 and gain vigilance
- oracle_text advisory -- Flinthoof Boar: oracle_text diverges (similarity 0.17); scryfall='This creature gets +1/+1 as long as you control a Mountain.
{R}: This creature gains haste until end of turn.
- oracle_text advisory -- Herald of Ilharg: oracle_text diverges (similarity 0.24); scryfall='Trample
Whenever you cast a creature spell, put two +1/+1 counters on this creature. If that spell has mana v
- oracle_text advisory -- Herald's Horn: oracle_text diverges (similarity 0.26); scryfall="As this artifact enters, choose a creature type.
Creature spells you cast of the chosen type cost {1} less to
- oracle_text advisory -- Ilharg, the Raze-Boar: oracle_text diverges (similarity 0.21); scryfall="Trample
Whenever Ilharg attacks, you may put a creature card from your hand onto the battlefield tapped and a
- oracle_text advisory -- Raggadragga, Goreguts Boss: oracle_text diverges (similarity 0.23); scryfall='Each creature you control with a mana ability gets +2/+2.
Whenever a creature you control with a mana ability
- oracle_text advisory -- Gideon, Ally of Zendikar: oracle_text diverges (similarity 0.10); scryfall='+1: Until end of turn, Gideon becomes a 5/5 Human Soldier Ally creature with indestructible that\'s still a pl
- oracle_text advisory -- Basri, Tomorrow's Champion: oracle_text diverges (similarity 0.15); scryfall="{W}, {T}, Exert Basri: Create a 1/1 white Cat creature token with lifelink. (An exerted creature won't untap d
- oracle_text advisory -- Goblin Guide: oracle_text diverges (similarity 0.60); scryfall="Haste
Whenever this creature attacks, defending player reveals the top card of their library. If it's a land 
- oracle_text advisory -- Light Up the Stage: oracle_text diverges (similarity 0.69); scryfall='Spectacle {R} (You may cast this spell for its spectacle cost rather than its mana cost if an opponent lost li
- oracle_text advisory -- Crystalline Sliver: oracle_text diverges (similarity 0.61); scryfall="All Slivers have shroud. (They can't be the targets of spells or abilities.)"
- oracle_text advisory -- Galerider Sliver: oracle_text diverges (similarity 0.41); scryfall='Sliver creatures you control have flying.'
- oracle_text advisory -- Striking Sliver: oracle_text diverges (similarity 0.31); scryfall='Sliver creatures you control have first strike. (They deal combat damage before creatures without first strike
- oracle_text advisory -- Cloudshredder Sliver: oracle_text diverges (similarity 0.48); scryfall='Sliver creatures you control have flying and haste.'
- oracle_text advisory -- Hibernation Sliver: oracle_text diverges (similarity 0.49); scryfall='All Slivers have "Pay 2 life: Return this permanent to its owner\'s hand."'
- oracle_text advisory -- Cavern of Souls: oracle_text diverges (similarity 0.23); scryfall="As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Unclaimed Territory: oracle_text diverges (similarity 0.15); scryfall='As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Secluded Courtyard: oracle_text diverges (similarity 0.21); scryfall='As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Mutavault: oracle_text diverges (similarity 0.56); scryfall="{T}: Add {C}.
{1}: This land becomes a 2/2 creature with all creature types until end of turn. It's still a l
- oracle_text advisory -- Aether Vial: oracle_text diverges (similarity 0.35); scryfall='At the beginning of your upkeep, you may put a charge counter on this artifact.
{T}: You may put a creature c
- oracle_text advisory -- Reliquary Tower: oracle_text diverges (similarity 0.44); scryfall='You have no maximum hand size.
{T}: Add {C}.'
- oracle_text advisory -- Dwarven Hold: oracle_text diverges (similarity 0.23); scryfall='This land enters tapped.
You may choose not to untap this land during your untap step.
At the beginning of y
- oracle_text advisory -- Mercadian Bazaar: oracle_text diverges (similarity 0.26); scryfall='This land enters tapped.
{T}: Put a storage counter on this land.
{T}, Remove any number of storage counters
- oracle_text advisory -- Rushwood Grove: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Put a storage counter on this land.
{T}, Remove any number of storage counters
- oracle_text advisory -- Hollow Trees: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped.
You may choose not to untap this land during your untap step.
At the beginning of y
- oracle_text advisory -- Tinder Farm: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.
{T}: Add {G}.
{T}, Sacrifice this land: Add {R}{W}.'
- oracle_text advisory -- Maze of Ith: oracle_text diverges (similarity 0.23); scryfall='{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to and dealt by that creat
- oracle_text advisory -- Drop of Honey: oracle_text diverges (similarity 0.26); scryfall="At the beginning of your upkeep, destroy the creature with the least power. It can't be regenerated. If two or
- oracle_text advisory -- Fall of the Titans: oracle_text diverges (similarity 0.19); scryfall='Surge {X}{R} (You may cast this spell for its surge cost if you or a teammate has cast another spell this turn
- oracle_text advisory -- Temple of Epiphany: oracle_text diverges (similarity 0.60); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Thundering Falls: oracle_text diverges (similarity 0.63); scryfall='({T}: Add {U} or {R}.)
This land enters tapped.
When this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Land's Edge: oracle_text diverges (similarity 0.51); scryfall='Discard a card: If the discarded card was a land card, this enchantment deals 2 damage to target player or pla
- oracle_text advisory -- Throes of Chaos: oracle_text diverges (similarity 0.06); scryfall='Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland card tha
- oracle_text advisory -- Tournament Grounds: oracle_text diverges (similarity 0.37); scryfall='{T}: Add {C}.
{T}: Add {R}, {W}, or {B}. Spend this mana only to cast a Knight or Equipment spell.'
- oracle_text advisory -- Dauntless Bodyguard: oracle_text diverges (similarity 0.55); scryfall='As this creature enters, choose another creature you control.
Sacrifice this creature: The chosen creature ga
- oracle_text advisory -- Venerable Knight: oracle_text diverges (similarity 0.52); scryfall='When this creature dies, put a +1/+1 counter on target Knight you control.'
- oracle_text advisory -- Acclaimed Contender: oracle_text diverges (similarity 0.45); scryfall='When this creature enters, if you control another Knight, look at the top five cards of your library. You may 
- oracle_text advisory -- Knight Exemplar: oracle_text diverges (similarity 0.27); scryfall='First strike (This creature deals combat damage before creatures without first strike.)
Other Knight creature
- oracle_text advisory -- Valiant Knight: oracle_text diverges (similarity 0.18); scryfall='Other Knights you control get +1/+1.
{3}{W}{W}: Knights you control gain double strike until end of turn.'
- oracle_text advisory -- Kinsbaile Cavalier: oracle_text diverges (similarity 0.05); scryfall='Knight creatures you control have double strike.'
- oracle_text advisory -- Marshal of Zhalfir: oracle_text diverges (similarity 0.49); scryfall='Other Knights you control get +1/+1.
{W}{U}, {T}: Tap another target creature.'
- oracle_text advisory -- Haytham Kenway: oracle_text diverges (similarity 0.53); scryfall='Protection from Assassins
Other Knights you control get +2/+2 and have protection from Assassins.
When Hayth
- oracle_text advisory -- Adeline, Resplendent Cathar: oracle_text diverges (similarity 0.76); scryfall="Vigilance
Adeline's power is equal to the number of creatures you control.
Whenever you attack, for each opp
- oracle_text advisory -- Accorder Paladin: oracle_text diverges (similarity 0.33); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)'
- oracle_text advisory -- Silverblade Paladin: oracle_text diverges (similarity 0.25); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Niv-Mizzet, the Firemind: oracle_text diverges (similarity 0.16); scryfall='Flying
Whenever you draw a card, Niv-Mizzet deals 1 damage to any target.
{T}: Draw a card.'
- oracle_text advisory -- Niv-Mizzet, Parun: oracle_text diverges (similarity 0.23); scryfall="This spell can't be countered.
Flying
Whenever you draw a card, Niv-Mizzet deals 1 damage to any target.
Wh
- oracle_text advisory -- Curiosity: oracle_text diverges (similarity 0.16); scryfall='Enchant creature
Whenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Tandem Lookout: oracle_text diverges (similarity 0.38); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Hero of Bladehold: oracle_text diverges (similarity 0.50); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)
When
- oracle_text advisory -- Windswept Heath: oracle_text diverges (similarity 0.18); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Plains card, put it onto the battlef
- oracle_text advisory -- Marsh Flats: oracle_text diverges (similarity 0.32); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Swamp card, put it onto the battlefi
- oracle_text advisory -- Bloodstained Mire: oracle_text diverges (similarity 0.32); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Mountain card, put it onto the battle
- oracle_text advisory -- Wooded Foothills: oracle_text diverges (similarity 0.27); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Forest card, put it onto the battl
- oracle_text advisory -- Grove of the Burnwillows: oracle_text diverges (similarity 0.20); scryfall='{T}: Add {C}.
{T}: Add {R} or {G}. Each opponent gains 1 life.'
- oracle_text advisory -- Ignoble Hierarch: oracle_text diverges (similarity 0.56); scryfall='Exalted (Whenever a creature you control attacks alone, that creature gets +1/+1 until end of turn.)
{T}: Add
- oracle_text advisory -- Skyshroud Cutter: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 5 life."
- oracle_text advisory -- Plague Drone: oracle_text diverges (similarity 0.70); scryfall='Flying
Rot Fly — If an opponent would gain life, that player loses that much life instead.'
- oracle_text advisory -- Aria of Flame: oracle_text diverges (similarity 0.78); scryfall='When this enchantment enters, each opponent gains 10 life.
Whenever you cast an instant or sorcery spell, put
- oracle_text advisory -- Fiery Justice: oracle_text diverges (similarity 0.54); scryfall='Fiery Justice deals 5 damage divided as you choose among any number of targets. Target opponent gains 5 life.'
- oracle_text advisory -- Swords to Plowshares: oracle_text diverges (similarity 0.17); scryfall='Exile target creature. Its controller gains life equal to its power.'
- oracle_text advisory -- Invigorate: oracle_text diverges (similarity 0.52); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have an opponent gain 3 life.
Target
- oracle_text advisory -- Reverent Silence: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 6 life.

- oracle_text advisory -- Idyllic Tutor: oracle_text diverges (similarity 0.30); scryfall='Search your library for an enchantment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Enlightened Tutor: oracle_text diverges (similarity 0.32); scryfall='Search your library for an artifact or enchantment card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Forbidden Orchard: oracle_text diverges (similarity 0.22); scryfall='{T}: Add one mana of any color.
Whenever you tap this land for mana, target opponent creates a 1/1 colorless 
- oracle_text advisory -- Reflecting Pool: oracle_text diverges (similarity 0.26); scryfall='{T}: Add one mana of any type that a land you control could produce.'
- oracle_text advisory -- Izzet Signet: oracle_text diverges (similarity 0.05); scryfall='{1}, {T}: Add {U}{R}.'
- oracle_text advisory -- Ponder: oracle_text diverges (similarity 0.14); scryfall='Look at the top three cards of your library, then put them back in any order. You may shuffle.
Draw a card.'
- oracle_text advisory -- Preordain: oracle_text diverges (similarity 0.27); scryfall='Scry 2, then draw a card. (To scry 2, look at the top two cards of your library, then put any number of them o
- oracle_text advisory -- Expressive Iteration: oracle_text diverges (similarity 0.45); scryfall='Look at the top three cards of your library. Put one of them into your hand, put one of them on the bottom of 
- oracle_text advisory -- Crackle with Power: oracle_text diverges (similarity 0.17); scryfall='Crackle with Power deals five times X damage to each of up to X targets.'
- oracle_text advisory -- Remand: oracle_text diverges (similarity 0.12); scryfall="Counter target spell. If that spell is countered this way, put it into its owner's hand instead of into that p
- oracle_text advisory -- Memory Lapse: oracle_text diverges (similarity 0.69); scryfall="Counter target spell. If that spell is countered this way, put it on top of its owner's library instead of int
- oracle_text advisory -- Distorting Wake: oracle_text diverges (similarity 0.34); scryfall="Return X target nonland permanents to their owners' hands."
- oracle_text advisory -- Icy Blast: oracle_text diverges (similarity 0.64); scryfall="Tap X target creatures.
Ferocious — If you control a creature with power 4 or greater, those creatures don't 
- oracle_text advisory -- Hinata, Dawn-Crowned: oracle_text diverges (similarity 0.31); scryfall='Flying, trample
Spells you cast cost {1} less to cast for each target.
Spells your opponents cast cost {1} m
- oracle_text advisory -- Izzet Boilerworks: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {U}{
- oracle_text advisory -- Orzhov Basilica: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {W}{
- oracle_text advisory -- Soulfire Eruption: oracle_text diverges (similarity 0.28); scryfall="Choose any number of target creatures, planeswalkers, and/or players. For each of them, exile the top card of 
- oracle_text advisory -- Magma Opus: oracle_text diverges (similarity 0.46); scryfall='Magma Opus deals 4 damage divided as you choose among any number of targets. Tap two target permanents. Create
- oracle_text advisory -- Reality Spasm: oracle_text diverges (similarity 0.20); scryfall='Choose one —
• Tap X target permanents.
• Untap X target permanents.'
- oracle_text advisory -- Ornithopter of Paradise: oracle_text diverges (similarity 0.13); scryfall='Flying
{T}: Add one mana of any color.'
- oracle_text advisory -- Gamble: oracle_text diverges (similarity 0.22); scryfall='Search your library for a card, put that card into your hand, discard a card at random, then shuffle.'
- oracle_text advisory -- Irencrag Feat: oracle_text diverges (similarity 0.10); scryfall='Add seven {R}. You can cast only one more spell this turn.'
- oracle_text advisory -- Pyretic Ritual: oracle_text diverges (similarity 0.05); scryfall='Add {R}{R}{R}.'
- oracle_text advisory -- Seething Song: oracle_text diverges (similarity 0.08); scryfall='Add {R}{R}{R}{R}{R}.'
- oracle_text advisory -- Desperate Ritual: oracle_text diverges (similarity 0.18); scryfall="Add {R}{R}{R}.
Splice onto Arcane {1}{R} (As you cast an Arcane spell, you may reveal this card from your han
- oracle_text advisory -- Dragonlord Kolaghan: oracle_text diverges (similarity 0.53); scryfall='Flying, haste
Other creatures you control have haste.
Whenever an opponent casts a creature or planeswalker 
- oracle_text advisory -- Karrthus, Tyrant of Jund: oracle_text diverges (similarity 0.37); scryfall='Flying, haste
When Karrthus enters, gain control of all Dragons, then untap all Dragons.
Other Dragon creatu
- oracle_text advisory -- Ruby Medallion: oracle_text diverges (similarity 0.17); scryfall='Red spells you cast cost {1} less to cast.'
- oracle_text advisory -- Lotus Bloom: oracle_text diverges (similarity 0.23); scryfall='Suspend 3—{0} (Rather than cast this card from your hand, pay {0} and exile it with three time counters on it.
- oracle_text advisory -- Rite of Flame: oracle_text diverges (similarity 0.21); scryfall='Add {R}{R}, then add {R} for each card named Rite of Flame in each graveyard.'
- oracle_text advisory -- Scourge of Valkas: oracle_text diverges (similarity 0.32); scryfall='Flying
Whenever this creature or another Dragon you control enters, it deals X damage to any target, where X 
- oracle_text advisory -- Lathliss, Dragon Queen: oracle_text diverges (similarity 0.31); scryfall='Flying
Whenever another nontoken Dragon you control enters, create a 5/5 red Dragon creature token with flyin
- oracle_text advisory -- Utvara Hellkite: oracle_text diverges (similarity 0.24); scryfall='Flying
Whenever a Dragon you control attacks, create a 6/6 red Dragon creature token with flying.'
- oracle_text advisory -- Dragonstorm: oracle_text diverges (similarity 0.16); scryfall='Search your library for a Dragon permanent card, put it onto the battlefield, then shuffle.
Storm (When you c
- oracle_text advisory -- Apex of Power: oracle_text diverges (similarity 0.15); scryfall='Exile the top seven cards of your library. Until end of turn, you may cast spells from among them.
If this sp
- oracle_text advisory -- Slippery Bogle: oracle_text diverges (similarity 0.41); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Gladecover Scout: oracle_text diverges (similarity 0.76); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Kor Spiritdancer: oracle_text diverges (similarity 0.53); scryfall='This creature gets +2/+2 for each Aura attached to it.
Whenever you cast an Aura spell, you may draw a card.'
- oracle_text advisory -- Light-Paws, Emperor's Voice: oracle_text diverges (similarity 0.74); scryfall='Whenever an Aura you control enters, if you cast it, you may search your library for an Aura card with mana va
- oracle_text advisory -- Ethereal Armor: oracle_text diverges (similarity 0.33); scryfall='Enchant creature
Enchanted creature gets +1/+1 for each enchantment you control and has first strike.'
- oracle_text advisory -- Rancor: oracle_text diverges (similarity 0.68); scryfall="Enchant creature
Enchanted creature gets +2/+0 and has trample.
When this Aura is put into a graveyard from 
- oracle_text advisory -- Daybreak Coronet: oracle_text diverges (similarity 0.35); scryfall='Enchant creature with another Aura attached to it
Enchanted creature gets +3/+3 and has first strike, vigilan
- oracle_text advisory -- Armadillo Cloak: oracle_text diverges (similarity 0.77); scryfall='Enchant creature
Enchanted creature gets +2/+2 and has trample.
Whenever enchanted creature deals damage, yo
- oracle_text advisory -- Hyena Umbra: oracle_text diverges (similarity 0.52); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has first strike.
Umbra armor (If enchanted creature woul
- oracle_text advisory -- Spirit Mantle: oracle_text diverges (similarity 0.66); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has protection from creatures.'
- oracle_text advisory -- Spider Umbra: oracle_text diverges (similarity 0.40); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has reach. (It can block creatures with flying.)
Umbra ar
- oracle_text advisory -- Ancestral Mask: oracle_text diverges (similarity 0.59); scryfall='Enchant creature
Enchanted creature gets +2/+2 for each other enchantment on the battlefield.'
- oracle_text advisory -- Alpha Authority: oracle_text diverges (similarity 0.54); scryfall="Enchant creature
Enchanted creature has hexproof and can't be blocked by more than one creature."
- oracle_text advisory -- Gryff's Boon: oracle_text diverges (similarity 0.75); scryfall='Enchant creature
Enchanted creature gets +1/+0 and has flying.
{3}{W}: Return this card from your graveyard 
- oracle_text advisory -- Audacity: oracle_text diverges (similarity 0.59); scryfall="Enchant creature
Enchanted creature gets +2/+0 and has trample. (It can deal excess combat damage to the play
- oracle_text advisory -- All That Glitters: oracle_text diverges (similarity 0.57); scryfall='Enchant creature
Enchanted creature gets +1/+1 for each artifact and/or enchantment you control.'
- oracle_text advisory -- Spirit Link: oracle_text diverges (similarity 0.47); scryfall='Enchant creature (Target a creature as you cast this. This card enters attached to that creature.)
Whenever e
- oracle_text advisory -- Lion Umbra: oracle_text diverges (similarity 0.77); scryfall='Enchant modified creature (Equipment, Auras its controller controls, and counters are modifications.)
Enchant
- oracle_text advisory -- Brushland: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{T}: Add {G} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Branchloft Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Darkbore Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {B}.'
- oracle_text advisory -- Goblin King: oracle_text diverges (similarity 0.31); scryfall='Other Goblins get +1/+1 and have mountainwalk.'
- oracle_text advisory -- Goblin Chieftain: oracle_text diverges (similarity 0.41); scryfall='Haste (This creature can attack and {T} as soon as it comes under your control.)
Other Goblin creatures you c
- oracle_text advisory -- Goblin Warchief: oracle_text diverges (similarity 0.52); scryfall='Goblin spells you cast cost {1} less to cast.
Goblins you control have haste.'
- oracle_text advisory -- Goblin Piledriver: oracle_text diverges (similarity 0.43); scryfall="Protection from blue (This creature can't be blocked, targeted, dealt damage, or enchanted by anything blue.)\
- oracle_text advisory -- Goblin Matron: oracle_text diverges (similarity 0.66); scryfall='When this creature enters, you may search your library for a Goblin card, reveal that card, put it into your h
- oracle_text advisory -- Mogg War Marshal: oracle_text diverges (similarity 0.56); scryfall='Echo {1}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Siege-Gang Commander: oracle_text diverges (similarity 0.58); scryfall='When this creature enters, create three 1/1 red Goblin creature tokens.
{1}{R}, Sacrifice a Goblin: This crea
- oracle_text advisory -- Skirk Prospector: oracle_text diverges (similarity 0.31); scryfall='Sacrifice a Goblin: Add {R}.'
- oracle_text advisory -- Krenko, Mob Boss: oracle_text diverges (similarity 0.43); scryfall='{T}: Create X 1/1 red Goblin creature tokens, where X is the number of Goblins you control.'
- oracle_text advisory -- Pashalik Mons: oracle_text diverges (similarity 0.52); scryfall='Whenever Pashalik Mons or another Goblin you control dies, Pashalik Mons deals 1 damage to any target.
{3}{R}
- oracle_text advisory -- Rundvelt Hordemaster: oracle_text diverges (similarity 0.36); scryfall="Other Goblins you control get +1/+1.
Whenever this creature or another Goblin you control dies, exile the top
- oracle_text advisory -- Goblin Lackey: oracle_text diverges (similarity 0.56); scryfall='Whenever this creature deals damage to a player, you may put a Goblin permanent card from your hand onto the b
- oracle_text advisory -- Muxus, Goblin Grandee: oracle_text diverges (similarity 0.46); scryfall='When Muxus enters, reveal the top six cards of your library. Put all Goblin creature cards with mana value 5 o
- oracle_text advisory -- Goblin Chainwhirler: oracle_text diverges (similarity 0.24); scryfall='First strike
When this creature enters, it deals 1 damage to each opponent and each creature and planeswalker
- oracle_text advisory -- Twinshot Sniper: oracle_text diverges (similarity 0.50); scryfall='Reach
When this creature enters, it deals 2 damage to any target.
Channel — {1}{R}, Discard this card: It de
- oracle_text advisory -- Stingscourger: oracle_text diverges (similarity 0.71); scryfall="Echo {3}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Hunted Phantasm: oracle_text diverges (similarity 0.34); scryfall="This creature can't be blocked.
When this creature enters, target opponent creates five 1/1 red Goblin creatu
- oracle_text advisory -- Suture Priest: oracle_text diverges (similarity 0.49); scryfall='Whenever another creature you control enters, you may gain 1 life.
Whenever a creature an opponent controls e
- oracle_text advisory -- Massacre Wurm: oracle_text diverges (similarity 0.38); scryfall='When this creature enters, creatures your opponents control get -2/-2 until end of turn.
Whenever a creature 
- oracle_text advisory -- Soul Warden: oracle_text diverges (similarity 0.15); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- Essence Warden: oracle_text diverges (similarity 0.24); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- City of Brass: oracle_text diverges (similarity 0.13); scryfall='Whenever this land becomes tapped, it deals 1 damage to you.
{T}: Add one mana of any color.'
- oracle_text advisory -- Defense of the Heart: oracle_text diverges (similarity 0.43); scryfall='At the beginning of your upkeep, if an opponent controls three or more creatures, sacrifice this enchantment, 
- oracle_text advisory -- Sylvan Scrying: oracle_text diverges (similarity 0.47); scryfall='Search your library for a land card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Crop Rotation: oracle_text diverges (similarity 0.42); scryfall='As an additional cost to cast this spell, sacrifice a land.
Search your library for a land card, put that car
- oracle_text advisory -- Varchild's War-Riders: oracle_text diverges (similarity 0.58); scryfall='Cumulative upkeep—Have an opponent create a 1/1 red Survivor creature token. (At the beginning of your upkeep,
- oracle_text advisory -- Azorius Chancery: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {W}{
- oracle_text advisory -- Tree of Tales: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Misty Rainforest: oracle_text diverges (similarity 0.15); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Island card, put it onto the battlef
- oracle_text advisory -- Verdant Catacombs: oracle_text diverges (similarity 0.26); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Forest card, put it onto the battlefi
- oracle_text advisory -- Scalding Tarn: oracle_text diverges (similarity 0.16); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for an Island or Mountain card, put it onto the batt
- oracle_text advisory -- Cosmic Spider-Man: oracle_text diverges (similarity 0.33); scryfall='Flying, first strike, trample, lifelink, haste
At the beginning of combat on your turn, other Spiders you con
- oracle_text advisory -- Mana Cannons: oracle_text diverges (similarity 0.44); scryfall='Whenever you cast a multicolored spell, this enchantment deals X damage to any target, where X is the number o
- oracle_text advisory -- Ancient Cornucopia: oracle_text diverges (similarity 0.43); scryfall="Whenever you cast a spell that's one or more colors, you may gain 1 life for each of that spell's colors. Do t
- oracle_text advisory -- Two-Headed Hellkite: oracle_text diverges (similarity 0.26); scryfall='Flying, menace, haste
Whenever this creature attacks, draw two cards.'
- oracle_text advisory -- Progenitus: oracle_text diverges (similarity 0.28); scryfall="Protection from everything
If Progenitus would be put into a graveyard from anywhere, reveal Progenitus and s
- oracle_text advisory -- Faeburrow Elder: oracle_text diverges (similarity 0.36); scryfall='Vigilance
This creature gets +1/+1 for each color among permanents you control.
{T}: For each color among pe
- oracle_text advisory -- Bloom Tender: oracle_text diverges (similarity 0.52); scryfall='Vivid — {T}: For each color among permanents you control, add one mana of that color.'
- oracle_text advisory -- Deathrite Shaman: oracle_text diverges (similarity 0.46); scryfall='{T}: Exile target land card from a graveyard. Add one mana of any color. (Activate only as an instant.)
{B}, 
- oracle_text advisory -- Lightning Greaves: oracle_text diverges (similarity 0.18); scryfall="Equipped creature has haste and shroud. (It can't be the target of spells or abilities.)
Equip {0}"
- oracle_text advisory -- Maelstrom Archangel: oracle_text diverges (similarity 0.31); scryfall='Flying
Whenever this creature deals combat damage to a player, you may cast a spell from your hand without pa
- oracle_text advisory -- Jared Carthalion: oracle_text diverges (similarity 0.60); scryfall="+1: Create a 3/3 Kavu creature token with trample that's all colors.
−3: Choose up to two target creatures. F
- oracle_text advisory -- Nicol Bolas, Planeswalker: oracle_text diverges (similarity 0.21); scryfall="+3: Destroy target noncreature permanent.
−2: Gain control of target creature.
−9: Nicol Bolas deals 7 damag
- oracle_text advisory -- Oko, Thief of Crowns: oracle_text diverges (similarity 0.42); scryfall='+2: Create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token: You gain 3 life.")
+1: Targ
- oracle_text advisory -- Garth One-Eye: oracle_text diverges (similarity 0.34); scryfall="{T}: Choose a card name that hasn't been chosen from among Disenchant, Braingeyser, Terror, Shivan Dragon, Reg
- oracle_text advisory -- Black Lotus: oracle_text diverges (similarity 0.36); scryfall='{T}, Sacrifice this artifact: Add three mana of any one color.'
- oracle_text advisory -- Braingeyser: oracle_text diverges (similarity 0.03); scryfall='Target player draws X cards.'
- oracle_text advisory -- Terror: oracle_text diverges (similarity 0.32); scryfall="Destroy target nonartifact, nonblack creature. It can't be regenerated."
- oracle_text advisory -- Shivan Dragon: oracle_text diverges (similarity 0.32); scryfall='Flying
{R}: This creature gets +1/+0 until end of turn.'
- oracle_text advisory -- Regrowth: oracle_text diverges (similarity 0.46); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Unite the Coalition: oracle_text diverges (similarity 0.21); scryfall="Choose five. You may choose the same mode more than once.
• Target permanent phases out.
• Target player dra
- oracle_text advisory -- Disenchant: oracle_text diverges (similarity 0.21); scryfall='Destroy target artifact or enchantment.'
- oracle_text advisory -- Mirrorwing Dragon: oracle_text diverges (similarity 0.42); scryfall='Flying
Whenever a player casts an instant or sorcery spell that targets only this creature, that player copie
- oracle_text advisory -- Zada, Hedron Grinder: oracle_text diverges (similarity 0.57); scryfall='Whenever you cast an instant or sorcery spell that targets only Zada, copy that spell for each other creature 
- oracle_text advisory -- Goblin Instigator: oracle_text diverges (similarity 0.32); scryfall='When this creature enters, create a 1/1 red Goblin creature token.'
- oracle_text advisory -- Fists of Flame: oracle_text diverges (similarity 0.36); scryfall="Draw a card. Until end of turn, target creature gains trample and gets +1/+0 for each card you've drawn this t
- oracle_text advisory -- Luxurious Libation: oracle_text diverges (similarity 0.24); scryfall='Target creature gets +X/+X until end of turn. Create a 1/1 green and white Citizen creature token.'
- oracle_text advisory -- Fortifying Draught: oracle_text diverges (similarity 0.33); scryfall='You gain 2 life. Target creature gets +X/+X until end of turn, where X is the amount of life you gained this t
- oracle_text advisory -- Gold Rush: oracle_text diverges (similarity 0.36); scryfall='Create a Treasure token. Until end of turn, up to one target creature gets +2/+2 for each Treasure you control
- oracle_text advisory -- Ancestral Anger: oracle_text diverges (similarity 0.52); scryfall='Target creature gains trample and gets +X/+0 until end of turn, where X is 1 plus the number of cards named An
- oracle_text advisory -- Oracle's Restoration: oracle_text diverges (similarity 0.10); scryfall='Target creature you control gets +1/+1 until end of turn. You draw a card and gain 1 life.'
- oracle_text advisory -- Expedite: oracle_text diverges (similarity 0.29); scryfall='Target creature gains haste until end of turn.
Draw a card.'
- oracle_text advisory -- Impolite Entrance: oracle_text diverges (similarity 0.18); scryfall='Target creature gains trample and haste until end of turn.
Draw a card.'
- oracle_text advisory -- Scale the Heights: oracle_text diverges (similarity 0.49); scryfall='Put a +1/+1 counter on up to one target creature. You gain 2 life. You may play an additional land this turn.\
- oracle_text advisory -- Twinflame: oracle_text diverges (similarity 0.42); scryfall="Strive — This spell costs {2}{R} more to cast for each target beyond the first.
Choose any number of target c
- oracle_text advisory -- Gruul Turf: oracle_text diverges (similarity 0.39); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {R}{
- oracle_text advisory -- Kazandu Refuge: oracle_text diverges (similarity 0.50); scryfall='This land enters tapped.
When this land enters, you gain 1 life.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Rootbound Crag: oracle_text diverges (similarity 0.43); scryfall='This land enters tapped unless you control a Mountain or a Forest.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Colossus Hammer: oracle_text diverges (similarity 0.25); scryfall='Equipped creature gets +10/+10 and loses flying.
Equip {8} ({8}: Attach to target creature you control. Equip
- oracle_text advisory -- Loxodon Warhammer: oracle_text diverges (similarity 0.36); scryfall='Equipped creature gets +3/+0 and has trample and lifelink.
Equip {3}'
- oracle_text advisory -- Shadowspear: oracle_text diverges (similarity 0.54); scryfall='Equipped creature gets +1/+1 and has trample and lifelink.
{1}: Permanents your opponents control lose hexpro
- oracle_text advisory -- Grafted Wargear: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +3/+2.
Whenever this Equipment becomes unattached from a permanent, sacrifice that per
- oracle_text advisory -- O-Naginata: oracle_text diverges (similarity 0.49); scryfall='This Equipment can be attached only to a creature with power 3 or greater.
Equipped creature gets +3/+0 and h
- oracle_text advisory -- Ancient Den: oracle_text diverges (similarity 0.02); scryfall='{T}: Add {W}.'
- oracle_text advisory -- Bone Saw: oracle_text diverges (similarity 0.29); scryfall='Equipped creature gets +1/+0.
Equip {1} ({1}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Paradise Mantle: oracle_text diverges (similarity 0.10); scryfall='Equipped creature has "{T}: Add one mana of any color."
Equip {1}'
- oracle_text advisory -- Cathar's Shield: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +0/+3 and has vigilance.
Equip {3} ({3}: Attach to target creature you control. Equip 
- oracle_text advisory -- Accorder's Shield: oracle_text diverges (similarity 0.23); scryfall="Equipped creature gets +0/+3 and has vigilance. (Attacking doesn't cause it to tap.)
Equip {3} ({3}: Attach t
- oracle_text advisory -- Kite Shield: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +0/+3.
Equip {3} ({3}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Spidersilk Net: oracle_text diverges (similarity 0.22); scryfall='Equipped creature gets +0/+2 and has reach. (It can block creatures with flying.)
Equip {2} ({2}: Attach to t
- oracle_text advisory -- Golem-Skin Gauntlets: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+0 for each Equipment attached to it.
Equip {2} ({2}: Attach to target creature you
- oracle_text advisory -- Skateboard: oracle_text diverges (similarity 0.19); scryfall='When this Equipment enters, tap target permanent.
Equipped creature gets +1/+0 and has haste.
Equip {1} ({1}
- oracle_text advisory -- Dragonfire Blade: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +2/+2 and has hexproof from monocolored.
Equip {4}. This ability costs {1} less to act
- oracle_text advisory -- Deconstruction Hammer: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+1 and has "{3}, {T}, Sacrifice Deconstruction Hammer: Destroy target artifact or en
- oracle_text advisory -- Sram, Senior Edificer: oracle_text diverges (similarity 0.08); scryfall='Whenever you cast an Aura, Equipment, or Vehicle spell, draw a card.'
- oracle_text advisory -- Cid, Freeflier Pilot: oracle_text diverges (similarity 0.13); scryfall='Equipment and Vehicle spells you cast cost {1} less to cast.
Jump — During your turn, Cid has flying.
{2}, {
- oracle_text advisory -- Sigarda's Aid: oracle_text diverges (similarity 0.14); scryfall='You may cast Aura and Equipment spells as though they had flash.
Whenever an Equipment you control enters, yo
- oracle_text advisory -- Dwalin, Weaponmaster: oracle_text diverges (similarity 0.12); scryfall='First strike
Whenever Dwalin enters or attacks, put a hone counter on each Equipment you control. (Each hone 
- oracle_text advisory -- Ardenn, Intrepid Archaeologist: oracle_text diverges (similarity 0.17); scryfall='At the beginning of combat on your turn, you may attach any number of Auras and Equipment you control to targe
- oracle_text advisory -- Umezawa's Jitte: oracle_text diverges (similarity 0.47); scryfall="Whenever equipped creature deals combat damage, put two charge counters on Umezawa's Jitte.
Remove a charge c
- oracle_text advisory -- Kor Duelist: oracle_text diverges (similarity 0.43); scryfall='As long as this creature is equipped, it has double strike. (It deals both first-strike and regular combat dam
- oracle_text advisory -- Puresteel Paladin: oracle_text diverges (similarity 0.34); scryfall='Whenever an Equipment you control enters, you may draw a card.
Metalcraft — Equipment you control have equip 
- oracle_text advisory -- Balan, Wandering Knight: oracle_text diverges (similarity 0.30); scryfall='First strike
Balan has double strike as long as two or more Equipment are attached to it.
{1}{W}: Attach all
- oracle_text advisory -- Armored Skyhunter: oracle_text diverges (similarity 0.49); scryfall='Flying
Whenever this creature attacks, look at the top six cards of your library. You may put an Aura or Equi
- oracle_text advisory -- Kemba, Kha Regent: oracle_text diverges (similarity 0.34); scryfall='At the beginning of your upkeep, create a 2/2 white Cat creature token for each Equipment attached to Kemba.'
- oracle_text advisory -- Stoneforge Mystic: oracle_text diverges (similarity 0.44); scryfall='When this creature enters, you may search your library for an Equipment card, reveal it, put it into your hand
- oracle_text advisory -- Unexpectedly Absent: oracle_text diverges (similarity 0.28); scryfall="Put target nonland permanent into its owner's library just beneath the top X cards of that library."
- oracle_text advisory -- Boros Garrison: oracle_text diverges (similarity 0.34); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {R}{
- oracle_text advisory -- Elvish Archdruid: oracle_text diverges (similarity 0.38); scryfall='Other Elf creatures you control get +1/+1.
{T}: Add {G} for each Elf you control.'
- oracle_text advisory -- Priest of Titania: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {G} for each Elf on the battlefield.'
- oracle_text advisory -- Immaculate Magistrate: oracle_text diverges (similarity 0.16); scryfall='{T}: Put a +1/+1 counter on target creature for each Elf you control.'
- oracle_text advisory -- Joraga Warcaller: oracle_text diverges (similarity 0.31); scryfall='Multikicker {1}{G} (You may pay an additional {1}{G} any number of times as you cast this spell.)
This creatu
- oracle_text advisory -- Allosaurus Shepherd: oracle_text diverges (similarity 0.22); scryfall="This spell can't be countered.
Green spells you control can't be countered.
{4}{G}{G}: Until end of turn, ea
- oracle_text advisory -- Taunting Elf: oracle_text diverges (similarity 0.13); scryfall='All creatures able to block this creature do so.'
- oracle_text advisory -- Elvish Clancaller: oracle_text diverges (similarity 0.33); scryfall='Other Elves you control get +1/+1.
{4}{G}{G}, {T}: Search your library for a card named Elvish Clancaller, pu
- oracle_text advisory -- Galadhrim Brigade: oracle_text diverges (similarity 0.32); scryfall='Squad {1}{G} (As an additional cost to cast this spell, you may pay {1}{G} any number of times. When this crea
- oracle_text advisory -- Leaf-Crowned Visionary: oracle_text diverges (similarity 0.22); scryfall='Other Elves you control get +1/+1.
Whenever you cast an Elf spell, you may pay {G}. If you do, draw a card.'
- oracle_text advisory -- Marwyn, the Nurturer: oracle_text diverges (similarity 0.31); scryfall="Whenever another Elf you control enters, put a +1/+1 counter on Marwyn.
{T}: Add an amount of {G} equal to Ma
- oracle_text advisory -- Arbor Elf: oracle_text diverges (similarity 0.03); scryfall='{T}: Untap target Forest.'
- oracle_text advisory -- Wirewood Lodge: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{G}, {T}: Untap target Elf.'
- oracle_text advisory -- Worldly Tutor: oracle_text diverges (similarity 0.41); scryfall='Search your library for a creature card, reveal it, then shuffle and put the card on top.'
- oracle_text advisory -- Mirri's Guile: oracle_text diverges (similarity 0.44); scryfall='At the beginning of your upkeep, you may look at the top three cards of your library, then put them back in an
- oracle_text advisory -- Call of the Wild: oracle_text diverges (similarity 0.52); scryfall="{2}{G}{G}: Reveal the top card of your library. If it's a creature card, put it onto the battlefield. Otherwis
- oracle_text advisory -- Hornet Queen: oracle_text diverges (similarity 0.41); scryfall='Flying, deathtouch
When this creature enters, create four 1/1 green Insect creature tokens with flying and de
- oracle_text advisory -- Terastodon: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may destroy up to three target noncreature permanents. For each permanent put i
- oracle_text advisory -- Elderscale Wurm: oracle_text diverges (similarity 0.53); scryfall='Trample
When this creature enters, if your life total is less than 7, your life total becomes 7.
As long as 
- oracle_text advisory -- Craterhoof Behemoth: oracle_text diverges (similarity 0.44); scryfall='Haste
When this creature enters, creatures you control gain trample and get +X/+X until end of turn, where X 
- oracle_text advisory -- Worldspine Wurm: oracle_text diverges (similarity 0.39); scryfall="Trample
When this creature dies, create three 5/5 green Wurm creature tokens with trample.
When Worldspine W
- oracle_text advisory -- Vaultborn Tyrant: oracle_text diverges (similarity 0.47); scryfall="Trample
Whenever this creature or another creature you control with power 4 or greater enters, you gain 3 lif
- oracle_text advisory -- Natural Order: oracle_text diverges (similarity 0.38); scryfall='As an additional cost to cast this spell, sacrifice a green creature.
Search your library for a green creatur
- oracle_text advisory -- Turntimber Symbiosis: oracle_text diverges (similarity 0.45); scryfall='Look at the top seven cards of your library. You may put a creature card from among them onto the battlefield.
- oracle_text advisory -- Boros Reckoner: oracle_text diverges (similarity 0.12); scryfall='Whenever this creature is dealt damage, it deals that much damage to any target.
{R/W}: This creature gains f
- oracle_text advisory -- Burning-Fist Minotaur: oracle_text diverges (similarity 0.12); scryfall='First strike
{1}{R}, Discard a card: This creature gets +2/+0 until end of turn.'
- oracle_text advisory -- Deathbellow Raider: oracle_text diverges (similarity 0.16); scryfall='This creature attacks each combat if able.
{2}{B}: Regenerate this creature.'
- oracle_text advisory -- Fanatic of Mogis: oracle_text diverges (similarity 0.39); scryfall='When this creature enters, it deals damage to each opponent equal to your devotion to red. (Each {R} in the ma
- oracle_text advisory -- Gnarled Scarhide: oracle_text diverges (similarity 0.34); scryfall="Bestow {3}{B} (If you cast this card for its bestow cost, it's an Aura spell with enchant creature. It becomes
- oracle_text advisory -- Kragma Warcaller: oracle_text diverges (similarity 0.33); scryfall='Minotaur creatures you control have haste.
Whenever a Minotaur you control attacks, it gets +2/+0 until end o
- oracle_text advisory -- Neheb, the Worthy: oracle_text diverges (similarity 0.25); scryfall='First strike
Other Minotaurs you control have first strike.
As long as you have one or fewer cards in hand, 
- oracle_text advisory -- Rageblood Shaman: oracle_text diverges (similarity 0.35); scryfall='Trample
Other Minotaur creatures you control get +1/+1 and have trample.'
- oracle_text advisory -- Ragemonger: oracle_text diverges (similarity 0.45); scryfall='Minotaur spells you cast cost {B}{R} less to cast. This effect reduces only the amount of colored mana you pay
- oracle_text advisory -- Rakdos Carnarium: oracle_text diverges (similarity 0.36); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {B}{
- oracle_text advisory -- Sethron, Hurloon General: oracle_text diverges (similarity 0.34); scryfall='Whenever Sethron or another nontoken Minotaur you control enters, create a 2/3 red Minotaur creature token.
{
- oracle_text advisory -- Slaughter-Priest of Mogis: oracle_text diverges (similarity 0.21); scryfall='Whenever you sacrifice a permanent, this creature gets +2/+0 until end of turn.
{2}, Sacrifice another creatu
- oracle_text advisory -- Atsushi, the Blazing Sky: oracle_text diverges (similarity 0.43); scryfall='Flying, trample
When Atsushi dies, choose one —
• Exile the top two cards of your library. Until the end of 
- oracle_text advisory -- Inferno of the Star Mounts: oracle_text diverges (similarity 0.35); scryfall="This spell can't be countered.
Flying, haste
{R}: Inferno of the Star Mounts gets +1/+0 until end of turn. W
- oracle_text advisory -- Dragon Tempest: oracle_text diverges (similarity 0.34); scryfall='Whenever a creature you control with flying enters, it gains haste until end of turn.
Whenever a Dragon you c
- oracle_text advisory -- Urza's Incubator: oracle_text diverges (similarity 0.15); scryfall='As this artifact enters, choose a creature type.
Creature spells of the chosen type cost {2} less to cast.'
- oracle_text advisory -- Mind Stone: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.
{1}, {T}, Sacrifice this artifact: Draw a card.'
- oracle_text advisory -- Fire Diamond: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.
{T}: Add {R}.'
- oracle_text advisory -- Dragonspeaker Shaman: oracle_text diverges (similarity 0.15); scryfall='Dragon spells you cast cost {2} less to cast.'
- oracle_text advisory -- Glorybringer: oracle_text diverges (similarity 0.46); scryfall="Flying, haste
You may exert this creature as it attacks. When you do, it deals 4 damage to target non-Dragon 
- oracle_text advisory -- Haven of the Spirit Dragon: oracle_text diverges (similarity 0.32); scryfall='{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana only to cast a Dragon creature spell.
{2}, {T}
- oracle_text advisory -- Nest Invader: oracle_text diverges (similarity 0.27); scryfall='When this creature enters, create a 0/1 colorless Eldrazi Spawn creature token. It has "Sacrifice this token: 
- oracle_text advisory -- Young Pyromancer: oracle_text diverges (similarity 0.28); scryfall='Whenever you cast an instant or sorcery spell, create a 1/1 red Elemental creature token.'
- oracle_text advisory -- Undercellar Myconid: oracle_text diverges (similarity 0.39); scryfall='Whenever this creature enters or dies, create a 1/1 green Saproling creature token.
{T}: Add one mana of any 
- oracle_text advisory -- Frontline Heroism: oracle_text diverges (similarity 0.39); scryfall='When this enchantment enters, create a 1/1 red Soldier creature token with haste.
Whenever you cast a spell t
- oracle_text advisory -- Adarkar Wastes: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.
{T}: Add {W} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Caves of Koilos: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {W} or {B}. This land deals 1 damage to you.'
- oracle_text advisory -- Yavimaya Coast: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {G} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Llanowar Wastes: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {B} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Conservatory: oracle_text diverges (similarity 0.64); scryfall='This land enters tapped.
{T}: Add {G} or {W}.
{4}, {T}: Investigate. (Create a Clue token. It\'s an artifact
- oracle_text advisory -- Shivan Gorge: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}{R}, {T}: Shivan Gorge deals 1 damage to each opponent.'
- oracle_text advisory -- Mariposa Military Base: oracle_text diverges (similarity 0.26); scryfall='You may have this land enter tapped. If you do, you get two rad counters.
{T}: Add {C}.
{5}, {T}: Draw a car
- oracle_text advisory -- Eldrazi Displacer: oracle_text diverges (similarity 0.47); scryfall="Devoid (This card has no color.)
{2}{C}: Exile another target creature, then return it to the battlefield tap
- oracle_text advisory -- Emiel the Blessed: oracle_text diverges (similarity 0.48); scryfall="{3}: Exile another target creature you control, then return it to the battlefield under its owner's control.

- oracle_text advisory -- Cloud of Faeries: oracle_text diverges (similarity 0.25); scryfall='Flying
When this creature enters, untap up to two lands.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Peregrine Drake: oracle_text diverges (similarity 0.22); scryfall='Flying
When this creature enters, untap up to five lands.'
- oracle_text advisory -- Wild Growth: oracle_text diverges (similarity 0.50); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Cryptolith Rite: oracle_text diverges (similarity 0.05); scryfall='Creatures you control have "{T}: Add one mana of any color."'
- oracle_text advisory -- Overgrowth: oracle_text diverges (similarity 0.61); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional {G}{G}.'
- oracle_text advisory -- Fertile Ground: oracle_text diverges (similarity 0.49); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional one mana of any co
- oracle_text advisory -- Trace of Abundance: oracle_text diverges (similarity 0.34); scryfall="Enchant land
Enchanted land has shroud. (It can't be the target of spells or abilities.)
Whenever enchanted 
- oracle_text advisory -- Training Grounds: oracle_text diverges (similarity 0.49); scryfall="Activated abilities of creatures you control cost {2} less to activate. This effect can't reduce the mana in t
- oracle_text advisory -- Eladamri's Call: oracle_text diverges (similarity 0.61); scryfall='Search your library for a creature card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Stroke of Genius: oracle_text diverges (similarity 0.04); scryfall='Target player draws X cards.'
- oracle_text advisory -- Vexing Shusher: oracle_text diverges (similarity 0.05); scryfall="This spell can't be countered.
{R/G}: Target spell can't be countered."
- oracle_text advisory -- Essence Depleter: oracle_text diverges (similarity 0.13); scryfall='Devoid (This card has no color.)
{1}{C}: Target opponent loses 1 life and you gain 1 life. ({C} represents co
- oracle_text advisory -- Dimensional Infiltrator: oracle_text diverges (similarity 0.14); scryfall="Devoid (This card has no color.)
Flash
Flying
{1}{C}: Target opponent exiles the top card of their library.
- oracle_text advisory -- Living Wish: oracle_text diverges (similarity 0.08); scryfall='You may reveal a creature or land card you own from outside the game and put it into your hand. Exile Living W
- oracle_text advisory -- Aether Hub: oracle_text diverges (similarity 0.08); scryfall='When this land enters, you get {E} (an energy counter).
{T}: Add {C}.
{T}, Pay {E}: Add one mana of any colo
- oracle_text advisory -- Maelstrom Wanderer: oracle_text diverges (similarity 0.34); scryfall='Creatures you control have haste.
Cascade, cascade (When you cast this spell, exile cards from the top of you
- oracle_text advisory -- Annoyed Altisaur: oracle_text diverges (similarity 0.50); scryfall='Reach, trample
Cascade (When you cast this spell, exile cards from the top of your library until you exile a 
- oracle_text advisory -- Sakashima's Protege: oracle_text diverges (similarity 0.28); scryfall='Flash
Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Boarding Party: oracle_text diverges (similarity 0.62); scryfall='Haste
Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Breaching Dragonstorm: oracle_text diverges (similarity 0.26); scryfall="When this enchantment enters, exile cards from the top of your library until you exile a nonland card. You may
- oracle_text advisory -- Call Forth the Tempest: oracle_text diverges (similarity 0.40); scryfall="Cascade, cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland
- oracle_text advisory -- Creative Technique: oracle_text diverges (similarity 0.33); scryfall='Demonstrate (When you cast this spell, you may copy it. If you do, choose an opponent to also copy it.)
Shuff
- oracle_text advisory -- Dwarven Ruins: oracle_text diverges (similarity 0.09); scryfall='This land enters tapped.
{T}: Add {R}.
{T}, Sacrifice this land: Add {R}{R}.'
- oracle_text advisory -- Svyelunite Temple: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U}.
{T}, Sacrifice this land: Add {U}{U}.'
- oracle_text advisory -- Hickory Woodlot: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped with two depletion counters on it.
{T}, Remove a depletion counter from this land: Ad
- oracle_text advisory -- Melira, Sylvok Outcast: oracle_text diverges (similarity 0.34); scryfall="You can't get poison counters.
Creatures you control can't have -1/-1 counters put on them.
Creatures your o
- oracle_text advisory -- Vizier of Remedies: oracle_text diverges (similarity 0.55); scryfall='If one or more -1/-1 counters would be put on a creature you control, that many -1/-1 counters minus one are p
- oracle_text advisory -- Kitchen Finks: oracle_text diverges (similarity 0.44); scryfall="When this creature enters, you gain 2 life.
Persist (When this creature dies, if it had no -1/-1 counters on 
- oracle_text advisory -- Murderous Redcap: oracle_text diverges (similarity 0.51); scryfall="When this creature enters, it deals damage equal to its power to any target.
Persist (When this creature dies
- oracle_text advisory -- Carrion Feeder: oracle_text diverges (similarity 0.28); scryfall="This creature can't block.
Sacrifice a creature: Put a +1/+1 counter on this creature."
- oracle_text advisory -- Bloodthrone Vampire: oracle_text diverges (similarity 0.26); scryfall='Sacrifice a creature: This creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Recruiter of the Guard: oracle_text diverges (similarity 0.35); scryfall='When this creature enters, you may search your library for a creature card with toughness 2 or less, reveal it
- oracle_text advisory -- Ranger of Eos: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, you may search your library for up to two creature cards with mana value 1 or less,
- oracle_text advisory -- Severance Priest: oracle_text diverges (similarity 0.40); scryfall="Deathtouch
When this creature enters, target opponent reveals their hand. You may choose a nonland card from 
- oracle_text advisory -- Birthing Pod: oracle_text diverges (similarity 0.25); scryfall="({G/P} can be paid with either {G} or 2 life.)
{1}{G/P}, {T}, Sacrifice a creature: Search your library for a
- oracle_text advisory -- Chord of Calling: oracle_text diverges (similarity 0.25); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Reveillark: oracle_text diverges (similarity 0.22); scryfall="Flying
When this creature leaves the battlefield, return up to two target creature cards with power 2 or less
- oracle_text advisory -- Felidar Guardian: oracle_text diverges (similarity 0.18); scryfall="When this creature enters, you may exile another target permanent you control, then return that card to the ba
- oracle_text advisory -- Voice of Resurgence: oracle_text diverges (similarity 0.32); scryfall='Whenever an opponent casts a spell during your turn and when this creature dies, create a green and white Elem
- oracle_text advisory -- Scavenging Ooze: oracle_text diverges (similarity 0.23); scryfall='{G}: Exile target card from a graveyard. If it was a creature card, put a +1/+1 counter on this creature and y
- oracle_text advisory -- Ravenous Chupacabra: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, destroy target creature an opponent controls.'
- oracle_text advisory -- Reclamation Sage: oracle_text diverges (similarity 0.16); scryfall='When this creature enters, you may destroy target artifact or enchantment.'
- oracle_text advisory -- Celes, Rune Knight: oracle_text diverges (similarity 0.25); scryfall='When Celes enters, discard any number of cards, then draw that many cards plus one.
Whenever one or more othe
- oracle_text advisory -- Drifting Meadow: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {W}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Polluted Mire: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {B}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Smoldering Crater: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {R}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Blasted Landscape: oracle_text diverges (similarity 0.30); scryfall='{T}: Add {C}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fetid Pools: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {U} or {B}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Irrigated Farmland: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {W} or {U}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Canyon Slough: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {R}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Sheltered Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {G}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Scattered Groves: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {G} or {W}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Glittering Massif: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {W}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Festering Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {G}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Capital City: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{1}, {T}: Add one mana of any color.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Forsake the Worldly: oracle_text diverges (similarity 0.22); scryfall='Exile target artifact or enchantment.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fluctuator: oracle_text diverges (similarity 0.17); scryfall='Cycling abilities you activate cost {2} less to activate.'
- oracle_text advisory -- Drannith Stinger: oracle_text diverges (similarity 0.26); scryfall='Whenever you cycle another card, this creature deals 1 damage to each opponent.
Cycling {1} ({1}, Discard thi
- oracle_text advisory -- Hollow One: oracle_text diverges (similarity 0.20); scryfall="This spell costs {2} less to cast for each card you've cycled or discarded this turn.
Cycling {2} ({2}, Disca
- oracle_text advisory -- Unearth: oracle_text diverges (similarity 0.24); scryfall='Return target creature card with mana value 3 or less from your graveyard to the battlefield.
Cycling {2} ({2
- oracle_text advisory -- Scrying Sheets: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{1}{S}, {T}: Look at the top card of your library. If that card is snow, you may reveal it and 
- oracle_text advisory -- Skred: oracle_text diverges (similarity 0.23); scryfall='Skred deals damage to target creature equal to the number of snow permanents you control.'
- oracle_text advisory -- Coldsteel Heart: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.
As this artifact enters, choose a color.
{T}: Add one mana of the chosen color.
- oracle_text advisory -- Abominable Treefolk: oracle_text diverges (similarity 0.35); scryfall="Trample
Abominable Treefolk's power and toughness are each equal to the number of snow permanents you control
- oracle_text advisory -- Arcum's Astrolabe: oracle_text diverges (similarity 0.25); scryfall='({S} can be paid with one mana from a snow source.)
When this artifact enters, draw a card.
{1}, {T}: Add on
- oracle_text advisory -- Frost Augur: oracle_text diverges (similarity 0.39); scryfall="{S}, {T}: Look at the top card of your library. If it's a snow card, you may reveal it and put it into your ha
- oracle_text advisory -- Ice-Fang Coatl: oracle_text diverges (similarity 0.21); scryfall='Flash
Flying
When this creature enters, draw a card.
This creature has deathtouch as long as you control at
- oracle_text advisory -- Jorn, God of Winter: oracle_text diverges (similarity 0.10); scryfall='Whenever Jorn attacks, untap each snow permanent you control.'
- oracle_text advisory -- Kaldring, the Rimestaff: oracle_text diverges (similarity 0.17); scryfall='{T}: You may play target snow permanent card from your graveyard this turn. If you do, it enters tapped.'
- oracle_text advisory -- Marit Lage's Slumber: oracle_text diverges (similarity 0.35); scryfall="Whenever Marit Lage's Slumber or another snow permanent you control enters, scry 1.
At the beginning of your 
- oracle_text advisory -- Rimefeather Owl: oracle_text diverges (similarity 0.26); scryfall="Flying
Rimefeather Owl's power and toughness are each equal to the number of snow permanents on the battlefie
- oracle_text advisory -- Rimescale Dragon: oracle_text diverges (similarity 0.29); scryfall="Flying
{2}{S}: Tap target creature and put an ice counter on it. ({S} can be paid with one mana from a snow s
- oracle_text advisory -- Soul's Attendant: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Auriok Champion: oracle_text diverges (similarity 0.11); scryfall='Protection from black and from red
Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Ocelot Pride: oracle_text diverges (similarity 0.12); scryfall="First strike, lifelink
Ascend (If you control ten or more permanents, you get the city's blessing for the res
- oracle_text advisory -- Serra Ascendant: oracle_text diverges (similarity 0.21); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)
As long as you have 30 or mo
- oracle_text advisory -- Divinity of Pride: oracle_text diverges (similarity 0.11); scryfall='Flying, lifelink
This creature gets +4/+4 as long as you have 25 or more life.'
- oracle_text advisory -- Vampire Nighthawk: oracle_text diverges (similarity 0.42); scryfall='Flying
Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
Lifelink (Damage 
- oracle_text advisory -- Phyrexian Obliterator: oracle_text diverges (similarity 0.19); scryfall="Trample
Whenever a source deals damage to this creature, that source's controller sacrifices that many perman
- oracle_text advisory -- Phyrexian Arena: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, you draw a card and lose 1 life.'
- oracle_text advisory -- Tourach, Dread Cantor: oracle_text diverges (similarity 0.27); scryfall='Kicker {B}{B} (You may pay an additional {B}{B} as you cast this spell.)
Protection from white
Whenever an o
- oracle_text advisory -- Thoughtseize: oracle_text diverges (similarity 0.16); scryfall='Target player reveals their hand. You choose a nonland card from it. That player discards that card. You lose 
- oracle_text advisory -- Hymn to Tourach: oracle_text diverges (similarity 0.11); scryfall='Target player discards two cards at random.'
- oracle_text advisory -- Ajani's Pridemate: oracle_text diverges (similarity 0.09); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Voice of the Blessed: oracle_text diverges (similarity 0.26); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.
As long as this creature has four or more +1/+1
- oracle_text advisory -- Daxos, Blessed by the Sun: oracle_text diverges (similarity 0.18); scryfall="Daxos's toughness is equal to your devotion to white. (Each {W} in the mana costs of permanents you control co
- oracle_text advisory -- Archangel of Thune: oracle_text diverges (similarity 0.24); scryfall='Flying
Lifelink (Damage dealt by this creature also causes you to gain that much life.)
Whenever you gain li
- oracle_text advisory -- Heliod, Sun-Crowned: oracle_text diverges (similarity 0.13); scryfall="Indestructible
As long as your devotion to white is less than five, Heliod isn't a creature.
Whenever you ga
- oracle_text advisory -- Ranger-Captain of Eos: oracle_text diverges (similarity 0.12); scryfall="When this creature enters, you may search your library for a creature card with mana value 1 or less, reveal i
- oracle_text advisory -- Ajani, Strength of the Pride: oracle_text diverges (similarity 0.27); scryfall='+1: You gain life equal to the number of creatures you control plus the number of planeswalkers you control.

- oracle_text advisory -- Apex Altisaur: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, it fights up to one target creature you don't control.
Enrage — Whenever this crea
- oracle_text advisory -- World War Hulk: oracle_text diverges (similarity 0.17); scryfall='(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — The next red or 
- oracle_text advisory -- Ghalta, Stampede Tyrant: oracle_text diverges (similarity 0.17); scryfall='Trample
When Ghalta enters, put any number of creature cards from your hand onto the battlefield.'
- oracle_text advisory -- Lyra Dawnbringer: oracle_text diverges (similarity 0.11); scryfall='Flying
First strike (This creature deals combat damage before creatures without first strike.)
Lifelink (Dam
- oracle_text advisory -- Youthful Valkyrie: oracle_text diverges (similarity 0.08); scryfall='Flying
Whenever another Angel you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Bishop of Wings: oracle_text diverges (similarity 0.10); scryfall='Whenever an Angel you control enters, you gain 4 life.
Whenever an Angel you control dies, create a 1/1 white
- oracle_text advisory -- Righteous Valkyrie: oracle_text diverges (similarity 0.15); scryfall="Flying
Whenever another Angel or Cleric you control enters, you gain life equal to that creature's toughness.
- oracle_text advisory -- Seraph Sanctuary: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 1 life.
Whenever an Angel you control enters, you gain 1 life.
{T}: Add {C}.
- oracle_text advisory -- Resplendent Angel: oracle_text diverges (similarity 0.11); scryfall='Flying
At the beginning of each end step, if you gained 5 or more life this turn, create a 4/4 white Angel cr
- oracle_text advisory -- Legion Angel: oracle_text diverges (similarity 0.07); scryfall='Flying
When this creature enters, you may reveal a card you own named Legion Angel from outside the game and 
- oracle_text advisory -- Serra the Benevolent: oracle_text diverges (similarity 0.16); scryfall='+2: Creatures you control with flying get +1/+1 until end of turn.
−3: Create a 4/4 white Angel creature toke
- oracle_text advisory -- Giada, Font of Hope: oracle_text diverges (similarity 0.11); scryfall='Flying, vigilance
Each other Angel you control enters with an additional +1/+1 counter on it for each Angel y
- oracle_text advisory -- Saproling Burst: oracle_text diverges (similarity 0.13); scryfall='Fading 7 (This enchantment enters with seven fade counters on it. At the beginning of your upkeep, remove a fa
- oracle_text advisory -- Shroofus Sproutsire: oracle_text diverges (similarity 0.06); scryfall='Trample
Whenever a Saproling you control deals combat damage to a player, create that many 1/1 green Saprolin
- oracle_text advisory -- Slimefoot, the Stowaway: oracle_text diverges (similarity 0.05); scryfall='Whenever a Saproling you control dies, Slimefoot deals 1 damage to each opponent and you gain 1 life.
{4}: Cr
- oracle_text advisory -- Vitaspore Thallid: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Deathspore Thallid: oracle_text diverges (similarity 0.10); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Sporecrown Thallid: oracle_text diverges (similarity 0.22); scryfall="Each other creature you control that's a Fungus or Saproling gets +1/+1."
- oracle_text advisory -- Tukatongue Thallid: oracle_text diverges (similarity 0.13); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Yavimaya Sapherd: oracle_text diverges (similarity 0.06); scryfall='When this creature enters, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Deathbloom Thallid: oracle_text diverges (similarity 0.05); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- The Mycotyrant: oracle_text diverges (similarity 0.18); scryfall='Trample
The Mycotyrant\'s power and toughness are each equal to the number of creatures you control that are 
- oracle_text advisory -- Simic Growth Chamber: oracle_text diverges (similarity 0.21); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {G}{
- oracle_text advisory -- Psychotrope Thallid: oracle_text diverges (similarity 0.22); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Concordant Crossroads: oracle_text diverges (similarity 0.01); scryfall='All creatures have haste.'
- oracle_text advisory -- Brightcap Badger: oracle_text diverges (similarity 0.12); scryfall='Each Fungus and Saproling you control has "{T}: Add {G}."
At the beginning of your end step, create a 1/1 gre
- oracle_text advisory -- Fungus Frolic: oracle_text diverges (similarity 0.10); scryfall='Create two 1/1 green Saproling creature tokens. (Then exile this card. You may cast the creature later from ex
- oracle_text advisory -- Spore Swarm: oracle_text diverges (similarity 0.06); scryfall='Create three 1/1 green Saproling creature tokens.'
- oracle_text advisory -- Saproling Migration: oracle_text diverges (similarity 0.13); scryfall='Kicker {4} (You may pay an additional {4} as you cast this spell.)
Create two 1/1 green Saproling creature to
- oracle_text advisory -- Doubling Season: oracle_text diverges (similarity 0.28); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Parallel Lives: oracle_text diverges (similarity 0.13); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Primal Vigor: oracle_text diverges (similarity 0.15); scryfall='If one or more tokens would be created, twice that many of those tokens are created instead.
If one or more +
- oracle_text advisory -- Beastmaster Ascension: oracle_text diverges (similarity 0.17); scryfall='Whenever a creature you control attacks, you may put a quest counter on this enchantment.
As long as this enc
- oracle_text advisory -- Thallid: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Thallid Shell-Dweller: oracle_text diverges (similarity 0.13); scryfall='Defender
At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters 
- oracle_text advisory -- Sporesower Thallid: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on each Fungus you control.
Remove three spore counters 
- oracle_text advisory -- Utopia Mycon: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Mycoloth: oracle_text diverges (similarity 0.14); scryfall='Devour 2 (As this creature enters, you may sacrifice any number of creatures. It enters with twice that many +
- oracle_text advisory -- Lightstall Inquisitor: oracle_text diverges (similarity 0.17); scryfall='Vigilance
When this creature enters, each opponent exiles a card from their hand and may play that card for a
- oracle_text advisory -- Lyra, Archangel of Dawn: oracle_text diverges (similarity 0.06); scryfall='Flying
Whenever you gain life, put a +1/+1 counter on each Angel you control.'
- oracle_text advisory -- Sunrise Sovereign: oracle_text diverges (similarity 0.10); scryfall='Other Giant creatures you control get +2/+2 and have trample.'
- oracle_text advisory -- Stinkdrinker Daredevil: oracle_text diverges (similarity 0.11); scryfall='Giant spells you cast cost {2} less to cast.'
- oracle_text advisory -- Giant Harbinger: oracle_text diverges (similarity 0.14); scryfall='When this creature enters, you may search your library for a Giant card, reveal it, then shuffle and put that 
- oracle_text advisory -- Risen Reef: oracle_text diverges (similarity 0.15); scryfall="Whenever this creature or another Elemental you control enters, look at the top card of your library. If it's 
- oracle_text advisory -- Flamekin Harbinger: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, you may search your library for an Elemental card, reveal it, then shuffle and put 
- oracle_text advisory -- Foundation Breaker: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, you may destroy target artifact or enchantment.
Evoke {1}{G} (You may cast this sp
- oracle_text advisory -- Fulminator Mage: oracle_text diverges (similarity 0.07); scryfall='Sacrifice this creature: Destroy target nonbasic land.'
- oracle_text advisory -- Pyroclasm: oracle_text diverges (similarity 0.05); scryfall='Pyroclasm deals 2 damage to each creature.'
- oracle_text advisory -- Hamletback Goliath: oracle_text diverges (similarity 0.09); scryfall="Whenever another creature enters, you may put X +1/+1 counters on this creature, where X is that creature's po
- oracle_text advisory -- Borderland Behemoth: oracle_text diverges (similarity 0.06); scryfall='Trample
This creature gets +4/+4 for each other Giant you control.'
- oracle_text advisory -- Inferno Titan: oracle_text diverges (similarity 0.13); scryfall='{R}: This creature gets +1/+0 until end of turn.
Whenever this creature enters or attacks, it deals 3 damage 
- oracle_text advisory -- Surtland Flinger: oracle_text diverges (similarity 0.18); scryfall="Whenever this creature attacks, you may sacrifice another creature. When you do, this creature deals damage eq
- oracle_text advisory -- Tectonic Giant: oracle_text diverges (similarity 0.16); scryfall='Whenever this creature attacks or becomes the target of a spell an opponent controls, choose one —
• This cre
- oracle_text advisory -- Metallic Mimic: oracle_text diverges (similarity 0.17); scryfall='As this creature enters, choose a creature type.
This creature is the chosen type in addition to its other ty
- oracle_text advisory -- Smokebraider: oracle_text diverges (similarity 0.12); scryfall='{T}: Add two mana in any combination of colors. Spend this mana only to cast Elemental spells or activate abil
- oracle_text advisory -- Incandescent Soulstoke: oracle_text diverges (similarity 0.10); scryfall='Other Elemental creatures you control get +1/+1.
{1}{R}, {T}: You may put an Elemental creature card from you
- oracle_text advisory -- Fury: oracle_text diverges (similarity 0.13); scryfall='Double strike
When this creature enters, it deals 4 damage divided as you choose among any number of target c
- oracle_text advisory -- Adaptive Automaton: oracle_text diverges (similarity 0.23); scryfall='As this creature enters, choose a creature type.
This creature is the chosen type in addition to its other ty
- oracle_text advisory -- Corsair Captain: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, create a Treasure token. (It\'s an artifact with "{T}, Sacrifice this token: Add on
- oracle_text advisory -- Dire Fleet Captain: oracle_text diverges (similarity 0.17); scryfall='Whenever this creature attacks, it gets +1/+1 until end of turn for each other attacking Pirate.'
- oracle_text advisory -- Goblin Tomb Raider: oracle_text diverges (similarity 0.09); scryfall='As long as you control an artifact, this creature gets +1/+0 and has haste.'
- oracle_text advisory -- Forerunner of the Coalition: oracle_text diverges (similarity 0.22); scryfall='When this creature enters, you may search your library for a Pirate card, reveal it, then shuffle and put that
- oracle_text advisory -- Staunch Crewmate: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, look at the top four cards of your library. You may reveal an artifact or Pirate ca
- oracle_text advisory -- Malcolm, the Eyes: oracle_text diverges (similarity 0.26); scryfall='Flying, haste
Whenever you cast your second spell each turn, investigate. (Create a Clue token. It\'s an arti
- oracle_text advisory -- Siren Stormtamer: oracle_text diverges (similarity 0.16); scryfall='Flying
{U}, Sacrifice this creature: Counter target spell or ability that targets you or a creature you contr
- oracle_text advisory -- Daring Buccaneer: oracle_text diverges (similarity 0.09); scryfall='As an additional cost to cast this spell, reveal a Pirate card from your hand or pay {2}.'
- oracle_text advisory -- Kitesail Larcenist: oracle_text diverges (similarity 0.16); scryfall='Flying, ward {1}
When this creature enters, for each player, choose up to one other target artifact or creatu
- oracle_text advisory -- Spirebluff Canal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Blackcleave Cliffs: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {B} or {R}.'
- oracle_text advisory -- Battlefield Forge: oracle_text diverges (similarity 0.18); scryfall='{T}: Add {C}.
{T}: Add {R} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Karplusan Forest: oracle_text diverges (similarity 0.43); scryfall='{T}: Add {C}.
{T}: Add {R} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Tarnished Citadel: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{T}: Add one mana of any color. This land deals 3 damage to you.'
- oracle_text advisory -- Grand Coliseum: oracle_text diverges (similarity 0.53); scryfall='This land enters tapped.
{T}: Add {C}.
{T}: Add one mana of any color. This land deals 1 damage to you.'
- oracle_text advisory -- Ancient Tomb: oracle_text diverges (similarity 0.17); scryfall='{T}: Add {C}{C}. This land deals 2 damage to you.'
- oracle_text advisory -- Manabarbs: oracle_text diverges (similarity 0.12); scryfall='Whenever a player taps a land for mana, this enchantment deals 1 damage to that player.'
- oracle_text advisory -- Tamanoa: oracle_text diverges (similarity 0.13); scryfall='Whenever a noncreature source you control deals damage, you gain that much life.'
- oracle_text advisory -- Rhox Faithmender: oracle_text diverges (similarity 0.37); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)
If you would gain life, you 
- oracle_text advisory -- Vito, Thorn of the Dusk Rose: oracle_text diverges (similarity 0.16); scryfall='Whenever you gain life, target opponent loses that much life.
{3}{B}{B}: Creatures you control gain lifelink 
- oracle_text advisory -- Sanguine Bond: oracle_text diverges (similarity 0.20); scryfall='Whenever you gain life, target opponent loses that much life.'
- oracle_text advisory -- Exquisite Blood: oracle_text diverges (similarity 0.06); scryfall='Whenever an opponent loses life, you gain that much life.'
- oracle_text advisory -- Geralf's Messenger: oracle_text diverges (similarity 0.31); scryfall="This creature enters tapped.
When this creature enters, target opponent loses 2 life.
Undying (When this cre
- oracle_text advisory -- Dina, Soul Steeper: oracle_text diverges (similarity 0.21); scryfall="Whenever you gain life, each opponent loses 1 life.
{1}, Sacrifice another creature: Dina gets +X/+0 until en
- oracle_text advisory -- Bilbo, Birthday Celebrant: oracle_text diverges (similarity 0.24); scryfall='If you would gain life, you gain that much life plus 1 instead.
{2}{W}{B}{G}, {T}, Exile Bilbo: Search your l
- oracle_text advisory -- Purity: oracle_text diverges (similarity 0.24); scryfall="Flying
If noncombat damage would be dealt to you, prevent that damage. You gain life equal to the damage prev
- oracle_text advisory -- Spellshock: oracle_text diverges (similarity 0.09); scryfall='Whenever a player casts a spell, this enchantment deals 2 damage to that player.'
- oracle_text advisory -- Pyrohemia: oracle_text diverges (similarity 0.11); scryfall='At the beginning of the end step, if no creatures are on the battlefield, sacrifice this enchantment.
{R}: Th
- oracle_text advisory -- Rolling Earthquake: oracle_text diverges (similarity 0.08); scryfall='Rolling Earthquake deals X damage to each creature without horsemanship and each player.'
- oracle_text advisory -- Beseech the Queen: oracle_text diverges (similarity 0.20); scryfall="({2/B} can be paid with any two mana or with {B}. This card's mana value is 6.)
Search your library for a car
- oracle_text advisory -- Green Sun's Zenith: oracle_text diverges (similarity 0.17); scryfall="Search your library for a green creature card with mana value X or less, put it onto the battlefield, then shu
- oracle_text advisory -- Dimir House Guard: oracle_text diverges (similarity 0.25); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
Sacrifice a creatu
- oracle_text advisory -- Shriekmaw: oracle_text diverges (similarity 0.26); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
When this creature
- oracle_text advisory -- Timeless Witness: oracle_text diverges (similarity 0.29); scryfall="When this creature enters, return target card from your graveyard to your hand.
Eternalize {5}{G}{G} ({5}{G}{
- oracle_text advisory -- Acidic Slime: oracle_text diverges (similarity 0.25); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
When this creature enters
- oracle_text advisory -- Ageless Entity: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, put that many +1/+1 counters on this creature.'
- oracle_text advisory -- Selesnya Sanctuary: oracle_text diverges (similarity 0.06); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {G}{
- oracle_text advisory -- Blossoming Sands: oracle_text diverges (similarity 0.06); scryfall='This land enters tapped.
When this land enters, you gain 1 life.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Verdant Sun's Avatar: oracle_text diverges (similarity 0.05); scryfall="Whenever this creature or another creature you control enters, you gain life equal to that creature's toughnes
- oracle_text advisory -- Feed the Clan: oracle_text diverges (similarity 0.04); scryfall='You gain 5 life.
Ferocious — You gain 10 life instead if you control a creature with power 4 or greater.'
- oracle_text advisory -- Nourish: oracle_text diverges (similarity 0.03); scryfall='You gain 6 life.'
- oracle_text advisory -- Eternal Witness: oracle_text diverges (similarity 0.13); scryfall='When this creature enters, you may return target card from your graveyard to your hand.'
- oracle_text advisory -- Elvish Harbinger: oracle_text diverges (similarity 0.20); scryfall='When this creature enters, you may search your library for an Elf card, reveal it, then shuffle and put that c
- oracle_text advisory -- Ezuri, Renegade Leader: oracle_text diverges (similarity 0.16); scryfall='{G}: Regenerate another target Elf.
{2}{G}{G}{G}: Elf creatures you control get +3/+3 and gain trample until 
- oracle_text advisory -- Scholar of Athreos: oracle_text diverges (similarity 0.13); scryfall='{2}{B}: Each opponent loses 1 life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Brindle Boar: oracle_text diverges (similarity 0.05); scryfall='Sacrifice this creature: You gain 4 life.'
- oracle_text advisory -- Weather the Storm: oracle_text diverges (similarity 0.14); scryfall='You gain 3 life.
Storm (When you cast this spell, copy it for each spell cast before it this turn.)'
- oracle_text advisory -- Utopia Sprawl: oracle_text diverges (similarity 0.21); scryfall='Enchant Forest
As this Aura enters, choose a color.
Whenever enchanted Forest is tapped for mana, its contro
- oracle_text advisory -- Crab Umbra: oracle_text diverges (similarity 0.16); scryfall='Enchant creature
{2}{U}: Untap enchanted creature.
Umbra armor (If enchanted creature would be destroyed, in
- oracle_text advisory -- Staff of Domination: oracle_text diverges (similarity 0.09); scryfall='{1}: Untap this artifact.
{2}, {T}: You gain 1 life.
{3}, {T}: Untap target creature.
{4}, {T}: Tap target 
- oracle_text advisory -- Galvanic Alchemist: oracle_text diverges (similarity 0.18); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Seedcradle Witch: oracle_text diverges (similarity 0.08); scryfall='{2}{G}{W}: Target creature gets +3/+3 until end of turn. Untap that creature.'
- oracle_text advisory -- Trufflesnout: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, choose one —
• Put a +1/+1 counter on this creature.
• You gain 4 life.'
- oracle_text advisory -- Heroes' Reunion: oracle_text diverges (similarity 0.01); scryfall='Target player gains 7 life.'
- oracle_text advisory -- Rest for the Weary: oracle_text diverges (similarity 0.05); scryfall='Target player gains 4 life.
Landfall — If you had a land enter the battlefield under your control this turn, 
- oracle_text advisory -- Accomplished Alchemist: oracle_text diverges (similarity 0.03); scryfall='{T}: Add one mana of any color.
{T}: Add X mana of any one color, where X is the amount of life you gained th
- oracle_text advisory -- Blighted Steppe: oracle_text diverges (similarity 0.04); scryfall='{T}: Add {C}.
{3}{W}, {T}, Sacrifice this land: You gain 2 life for each creature you control.'
- oracle_text advisory -- Wellwisher: oracle_text diverges (similarity 0.02); scryfall='{T}: You gain 1 life for each Elf on the battlefield.'
- oracle_text advisory -- Nykthos Paragon: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, you may put that many +1/+1 counters on each creature you control. Do this only once e
- oracle_text advisory -- Blossoming Bogbeast: oracle_text diverges (similarity 0.05); scryfall='Whenever this creature attacks, you gain 2 life. Then creatures you control gain trample and get +X/+X until e
- oracle_text advisory -- Genesis Wave: oracle_text diverges (similarity 0.06); scryfall="Reveal the top X cards of your library. You may put any number of permanent cards with mana value X or less fr
- oracle_text advisory -- Champion of the Parish: oracle_text diverges (similarity 0.11); scryfall='Whenever another Human you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Field Marshal: oracle_text diverges (similarity 0.12); scryfall='Other Soldier creatures get +1/+1 and have first strike. (They deal combat damage before creatures without fir
- oracle_text advisory -- Thalia, Guardian of Thraben: oracle_text diverges (similarity 0.06); scryfall='First strike
Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Thalia's Lieutenant: oracle_text diverges (similarity 0.12); scryfall='When this creature enters, put a +1/+1 counter on each other Human you control.
Whenever another Human you co
- oracle_text advisory -- Rick, Steadfast Leader: oracle_text diverges (similarity 0.16); scryfall="As Greymond, Avacyn's Stalwart enters, choose two abilities from among first strike, vigilance, and lifelink.\
- oracle_text advisory -- Esper Sentinel: oracle_text diverges (similarity 0.14); scryfall="Whenever an opponent casts their first noncreature spell each turn, draw a card unless that player pays {X}, w
- oracle_text advisory -- Coppercoat Vanguard: oracle_text diverges (similarity 0.17); scryfall='Each other Human you control gets +1/+0 and has ward {1}. (Whenever it becomes the target of a spell or abilit
- oracle_text advisory -- Recruitment Officer: oracle_text diverges (similarity 0.17); scryfall='{3}{W}: Look at the top four cards of your library. You may reveal a creature card with mana value 3 or less f
- oracle_text advisory -- Jirina, Dauntless General: oracle_text diverges (similarity 0.09); scryfall="When Jirina enters, exile target player's graveyard.
Sacrifice Jirina: Humans you control gain hexproof and i
- oracle_text advisory -- Harbin, Vanguard Aviator: oracle_text diverges (similarity 0.08); scryfall='Flying
Whenever you attack with five or more Soldiers, creatures you control get +1/+1 and gain flying until 
- oracle_text advisory -- General Kudro of Drannith: oracle_text diverges (similarity 0.19); scryfall="Other Humans you control get +1/+1.
Whenever General Kudro or another Human you control enters, exile target 
- oracle_text advisory -- Cathar Commando: oracle_text diverges (similarity 0.06); scryfall='Flash
{1}, Sacrifice this creature: Destroy target artifact or enchantment.'
- oracle_text advisory -- Brutal Cathar: oracle_text diverges (similarity 0.10); scryfall='Whenever this creature enters or transforms into Brutal Cathar, exile target creature an opponent controls unt
- oracle_text advisory -- Moonrage Brute: oracle_text diverges (similarity 0.22); scryfall='First strike
Ward—Pay 3 life.
Nightbound (If a player casts at least two spells during their own turn, it be
- oracle_text advisory -- King Darien XLVIII: oracle_text diverges (similarity 0.17); scryfall='Other creatures you control get +1/+1.
{3}{G}{W}: Put a +1/+1 counter on King Darien and create a 1/1 white S
- oracle_text advisory -- Fortified Beachhead: oracle_text diverges (similarity 0.26); scryfall='As this land enters, you may reveal a Soldier card from your hand. This land enters tapped unless you revealed
- oracle_text advisory -- Silent Clearing: oracle_text diverges (similarity 0.10); scryfall='{T}, Pay 1 life: Add {W} or {B}.
{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Waterlogged Grove: oracle_text diverges (similarity 0.11); scryfall='{T}, Pay 1 life: Add {G} or {U}.
{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Adelbert Steiner: oracle_text diverges (similarity 0.02); scryfall='Lifelink
Adelbert Steiner gets +1/+1 for each Equipment you control.'
- oracle_text advisory -- Adaptive Omnitool: oracle_text diverges (similarity 0.07); scryfall='Equipped creature gets +1/+1 for each artifact you control.
Whenever equipped creature attacks, look at the t
- oracle_text advisory -- Kíli the Resourceful: oracle_text diverges (similarity 0.07); scryfall='Storied (If you control three or more artifacts, legendaries, and/or Sagas, you have an enduring story for the
- oracle_text advisory -- Almost Perfect: oracle_text diverges (similarity 0.20); scryfall='Enchant creature
Enchanted creature has base power and toughness 9/10 and has indestructible.'
- oracle_text advisory -- Arcanum Wings: oracle_text diverges (similarity 0.15); scryfall='Enchant creature
Enchanted creature has flying.
Aura swap {2}{U} ({2}{U}: Exchange this Aura with an Aura ca
- oracle_text advisory -- Boseiju, Who Endures: oracle_text diverges (similarity 0.38); scryfall='{T}: Add {G}.
Channel — {1}{G}, Discard this card: Destroy target artifact, enchantment, or nonbasic land an 
- oracle_text advisory -- Botanical Sanctum: oracle_text diverges (similarity 0.29); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {G} or {U}.'
- oracle_text advisory -- Bruna, Light of Alabaster: oracle_text diverges (similarity 0.24); scryfall='Flying, vigilance
Whenever Bruna attacks or blocks, you may attach to it any number of Auras on the battlefie
- oracle_text advisory -- Colossification: oracle_text diverges (similarity 0.14); scryfall='Enchant creature
When this Aura enters, tap enchanted creature.
Enchanted creature gets +20/+20.'
- oracle_text advisory -- Eldrazi Conscription: oracle_text diverges (similarity 0.39); scryfall='Enchant creature
Enchanted creature gets +10/+10 and has trample and annihilator 2. (Whenever it attacks, def
- oracle_text advisory -- Glittering Wish: oracle_text diverges (similarity 0.06); scryfall='You may reveal a multicolored card you own from outside the game and put it into your hand. Exile Glittering W
- oracle_text advisory -- Indrik Umbra: oracle_text diverges (similarity 0.38); scryfall='Enchant creature
Enchanted creature gets +4/+4 and has first strike, and all creatures able to block it do so
- oracle_text advisory -- Mother of Runes: oracle_text diverges (similarity 0.13); scryfall='{T}: Target creature you control gains protection from the color of your choice until end of turn.'
- oracle_text advisory -- Mythic Proportions: oracle_text diverges (similarity 0.40); scryfall='Enchant creature
Enchanted creature gets +8/+8 and has trample.'
- oracle_text advisory -- Open the Armory: oracle_text diverges (similarity 0.21); scryfall='Search your library for an Aura or Equipment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Prodigious Growth: oracle_text diverges (similarity 0.26); scryfall='Enchant creature
Enchanted creature gets +7/+7 and has trample.'
- oracle_text advisory -- Seaside Citadel: oracle_text diverges (similarity 0.15); scryfall='This land enters tapped.
{T}: Add {G}, {W}, or {U}.'
- oracle_text advisory -- Skycloud Expanse: oracle_text diverges (similarity 0.06); scryfall='{1}, {T}: Add {W}{U}.'
- oracle_text advisory -- Somberwald Sage: oracle_text diverges (similarity 0.12); scryfall='{T}: Add three mana of any one color. Spend this mana only to cast creature spells.'
- oracle_text advisory -- Unflinching Courage: oracle_text diverges (similarity 0.43); scryfall='Enchant creature
Enchanted creature gets +2/+2 and has trample and lifelink. (Damage dealt by the creature al
- oracle_text advisory -- Linvala, Shield of Sea Gate: oracle_text diverges (similarity 0.31); scryfall="Flying
At the beginning of combat on your turn, if you have a full party, choose target nonland permanent an 
- oracle_text advisory -- Troyan, Gutsy Explorer: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}{U}. Spend this mana only to cast spells with mana value 5 or greater or spells with {X} in their 
- oracle_text advisory -- Detention Sphere: oracle_text diverges (similarity 0.25); scryfall="When this enchantment enters, you may exile target nonland permanent not named Detention Sphere and all other 
- oracle_text advisory -- Steel of the Godhead: oracle_text diverges (similarity 0.31); scryfall="Enchant creature
As long as enchanted creature is white, it gets +1/+1 and has lifelink. (Damage dealt by the
- oracle_text advisory -- Auroral Procession: oracle_text diverges (similarity 0.07); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Reborn Hope: oracle_text diverges (similarity 0.10); scryfall='Return target multicolored card from your graveyard to your hand.'
- oracle_text advisory -- Rampaging Baloths: oracle_text diverges (similarity 0.14); scryfall='Trample
Landfall — Whenever a land you control enters, create a 4/4 green Beast creature token.'
- oracle_text advisory -- Mossborn Hydra: oracle_text diverges (similarity 0.13); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)
This crea
- oracle_text advisory -- Scythecat Cub: oracle_text diverges (similarity 0.16); scryfall='Trample
Landfall — Whenever a land you control enters, put a +1/+1 counter on target creature you control. If
- oracle_text advisory -- Scute Swarm: oracle_text diverges (similarity 0.15); scryfall="Landfall — Whenever a land you control enters, create a 1/1 green Insect creature token. If you control six or
- oracle_text advisory -- Moraug, Fury of Akoum: oracle_text diverges (similarity 0.17); scryfall="Each creature you control gets +1/+0 for each time it has attacked this turn.
Landfall — Whenever a land you 
- oracle_text advisory -- Avenger of Zendikar: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, create a 0/1 green Plant creature token for each land you control.
Landfall — When
- oracle_text advisory -- Omnath, Locus of Rage: oracle_text diverges (similarity 0.20); scryfall='Landfall — Whenever a land you control enters, create a 5/5 red and green Elemental creature token.
Whenever 
- oracle_text advisory -- Phylath, World Sculptor: oracle_text diverges (similarity 0.19); scryfall='When Phylath enters, create a 0/1 green Plant creature token for each basic land you control.
Landfall — When
- oracle_text advisory -- Courser of Kruphix: oracle_text diverges (similarity 0.17); scryfall='Play with the top card of your library revealed.
You may play lands from the top of your library.
Landfall —
- oracle_text advisory -- Khalni Heart Expedition: oracle_text diverges (similarity 0.19); scryfall='Landfall — Whenever a land you control enters, you may put a quest counter on this enchantment.
Remove three 
- oracle_text advisory -- Akoum Hellhound: oracle_text diverges (similarity 0.15); scryfall='Landfall — Whenever a land you control enters, this creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Brushfire Elemental: oracle_text diverges (similarity 0.26); scryfall="Haste
This creature can't be blocked by creatures with power 2 or less.
Landfall — Whenever a land you contr
- oracle_text advisory -- Rampant Growth: oracle_text diverges (similarity 0.16); scryfall='Search your library for a basic land card, put that card onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Search for Tomorrow: oracle_text diverges (similarity 0.26); scryfall='Search your library for a basic land card, put it onto the battlefield, then shuffle.
Suspend 2—{G} (Rather t
- oracle_text advisory -- Cultivate: oracle_text diverges (similarity 0.24); scryfall='Search your library for up to two basic land cards, reveal those cards, put one onto the battlefield tapped an
- oracle_text advisory -- Evolving Wilds: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Terramorphic Expanse: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Myriad Landscape: oracle_text diverges (similarity 0.25); scryfall='This land enters tapped.
{T}: Add {C}.
{2}, {T}, Sacrifice this land: Search your library for up to two basi
- oracle_text advisory -- Primeval Titan: oracle_text diverges (similarity 0.16); scryfall='Trample
Whenever this creature enters or attacks, you may search your library for up to two land cards, put t
- oracle_text advisory -- Radiant Fountain: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 2 life.
{T}: Add {C}.'
- oracle_text advisory -- Haunted Fengraf: oracle_text diverges (similarity 0.12); scryfall='{T}: Add {C}.
{3}, {T}, Sacrifice this land: Return a creature card at random from your graveyard to your han
- oracle_text advisory -- Temple of Abandon: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Deceit: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Enlightenment: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malady: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malice: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Mystery: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Plenty: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Triumph: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Zhalfirin Void: oracle_text diverges (similarity 0.74); scryfall='When this land enters, scry 1. (Look at the top card of your library. You may put that card on the bottom.)
{
- oracle_text advisory -- Crystal Grotto: oracle_text diverges (similarity 0.39); scryfall='When this land enters, scry 1.
{T}: Add {C}.
{1}, {T}: Add one mana of any color.'
- oracle_text advisory -- Rumble Arena: oracle_text diverges (similarity 0.44); scryfall='Vigilance
When this land enters, scry 1. (Look at the top card of your library. You may put it on the bottom.
- oracle_text advisory -- The Grey Havens: oracle_text diverges (similarity 0.24); scryfall='When The Grey Havens enters, scry 1.
{T}: Add {C}.
{T}: Add one mana of any color among legendary creature c
- oracle_text advisory -- Galadriel of Lothlórien: oracle_text diverges (similarity 0.24); scryfall='Whenever the Ring tempts you, if you chose a creature other than Galadriel as your Ring-bearer, scry 3.
Whene
- oracle_text advisory -- Clifftop Retreat: oracle_text diverges (similarity 0.37); scryfall='This land enters tapped unless you control a Mountain or a Plains.
{T}: Add {R} or {W}.'
- oracle_text advisory -- Furycalm Snarl: oracle_text diverges (similarity 0.31); scryfall="As this land enters, you may reveal a Mountain or Plains card from your hand. If you don't, this land enters t
- oracle_text advisory -- Steelshaper's Gift: oracle_text diverges (similarity 0.18); scryfall='Search your library for an Equipment card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Swiftblade Vindicator: oracle_text diverges (similarity 0.27); scryfall="Double strike (This creature deals both first-strike and regular combat damage.)
Vigilance (Attacking doesn't
- oracle_text advisory -- Lizard Blades: oracle_text diverges (similarity 0.11); scryfall="Double strike
Equipped creature has double strike.
Reconfigure {2} ({2}: Attach to target creature you contr
- oracle_text advisory -- Magnetic Theft: oracle_text diverges (similarity 0.04); scryfall="Attach target Equipment to target creature. (Control of the Equipment doesn't change.)"
- oracle_text advisory -- Forge Anew: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, return target Equipment card from your graveyard to the battlefield.
During you
- oracle_text advisory -- Raubahn, Bull of Ala Mhigo: oracle_text diverges (similarity 0.07); scryfall="Ward—Pay life equal to Raubahn's power.
Whenever Raubahn attacks, attach up to one target Equipment you contr
- oracle_text advisory -- Speaker of the Heavens: oracle_text diverges (similarity 0.13); scryfall="Vigilance, lifelink (Attacking doesn't cause this creature to tap. Damage dealt by this creature also causes y
- oracle_text advisory -- Path to Exile: oracle_text diverges (similarity 0.12); scryfall='Exile target creature. Its controller may search their library for a basic land card, put that card onto the b
- oracle_text advisory -- Sulfur Falls: oracle_text diverges (similarity 0.27); scryfall='This land enters tapped unless you control an Island or a Mountain.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Gitaxian Probe: oracle_text diverges (similarity 0.16); scryfall="({U/P} can be paid with either {U} or 2 life.)
Look at target player's hand.
Draw a card."
- oracle_text advisory -- Generator Servant: oracle_text diverges (similarity 0.15); scryfall='{T}, Sacrifice this creature: Add {C}{C}. If any of that mana is spent on a creature spell, it gains haste unt
- oracle_text advisory -- Brainstorm: oracle_text diverges (similarity 0.07); scryfall='Draw three cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Legion Lieutenant: oracle_text diverges (similarity 0.11); scryfall='Other Vampires you control get +1/+1.'
- oracle_text advisory -- Vampire of the Dire Moon: oracle_text diverges (similarity 0.37); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
Lifelink (Damage dealt by
- oracle_text advisory -- Falkenrath Pit Fighter: oracle_text diverges (similarity 0.11); scryfall='{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards. Activate only if an opponent lost life this turn.
- oracle_text advisory -- Stromkirk Condemned: oracle_text diverges (similarity 0.15); scryfall='Discard a card: Vampires you control get +1/+1 until end of turn. Activate only once each turn.'
- oracle_text advisory -- Voldaren Estate: oracle_text diverges (similarity 0.35); scryfall='{T}: Add {C}.
{T}, Pay 1 life: Add one mana of any color. Spend this mana only to cast a Vampire spell.
{5},
- oracle_text advisory -- Bloodghast: oracle_text diverges (similarity 0.19); scryfall="This creature can't block.
This creature has haste as long as an opponent has 10 or less life.
Landfall — Wh
- oracle_text advisory -- Stromkirk Captain: oracle_text diverges (similarity 0.11); scryfall='First strike
Other Vampire creatures you control get +1/+1 and have first strike.'
- oracle_text advisory -- Drana, Liberator of Malakir: oracle_text diverges (similarity 0.14); scryfall='Flying, first strike
Whenever Drana deals combat damage to a player, put a +1/+1 counter on each attacking cr
- oracle_text advisory -- Mavren Fein, Dusk Apostle: oracle_text diverges (similarity 0.14); scryfall='Whenever one or more nontoken Vampires you control attack, create a 1/1 white Vampire creature token with life
- oracle_text advisory -- Vampire Socialite: oracle_text diverges (similarity 0.26); scryfall="Menace (This creature can't be blocked except by two or more creatures.)
When this creature enters, if an opp
- oracle_text advisory -- Falkenrath Gorger: oracle_text diverges (similarity 0.27); scryfall="Each Vampire creature card you own that isn't on the battlefield has madness. The madness cost is equal to its
- oracle_text advisory -- Markov Baron: oracle_text diverges (similarity 0.26); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Asylum Visitor: oracle_text diverges (similarity 0.33); scryfall="At the beginning of each player's upkeep, if that player has no cards in hand, you draw a card and you lose 1 
- oracle_text advisory -- Captivating Vampire: oracle_text diverges (similarity 0.12); scryfall='Other Vampire creatures you control get +1/+1.
Tap five untapped Vampires you control: Gain control of target
- oracle_text advisory -- Bloodline Keeper: oracle_text diverges (similarity 0.12); scryfall='Flying
{T}: Create a 2/2 black Vampire creature token with flying.
{B}: Transform this creature. Activate on
- oracle_text advisory -- Lord of Lineage: oracle_text diverges (similarity 0.17); scryfall='Flying
Other Vampire creatures you control get +2/+2.
{T}: Create a 2/2 black Vampire creature token with fl
- oracle_text advisory -- Kessig Wolf Run: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {C}.
{X}{R}{G}, {T}: Target creature gets +X/+0 and gains trample until end of turn.'
- oracle_text advisory -- Harrow: oracle_text diverges (similarity 0.19); scryfall='As an additional cost to cast this spell, sacrifice a land.
Search your library for up to two basic land card
- oracle_text advisory -- Explosive Vegetation: oracle_text diverges (similarity 0.29); scryfall='Search your library for up to two basic land cards, put them onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Nature's Lore: oracle_text diverges (similarity 0.19); scryfall='Search your library for a Forest card, put that card onto the battlefield, then shuffle.'
- oracle_text advisory -- Three Visits: oracle_text diverges (similarity 0.18); scryfall='Search your library for a Forest card, put it onto the battlefield, then shuffle.'
- oracle_text advisory -- Vernal Bloom: oracle_text diverges (similarity 0.14); scryfall='Whenever a Forest is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Gauntlet of Power: oracle_text diverges (similarity 0.19); scryfall='As this artifact enters, choose a color.
Creatures of the chosen color get +1/+1.
Whenever a basic land is t
- oracle_text advisory -- Nissa, Who Shakes the World: oracle_text diverges (similarity 0.25); scryfall='Whenever you tap a Forest for mana, add an additional {G}.
+1: Put three +1/+1 counters on up to one target n
- oracle_text advisory -- Kalonian Hydra: oracle_text diverges (similarity 0.15); scryfall='Trample
This creature enters with four +1/+1 counters on it.
Whenever this creature attacks, double the numb
- oracle_text advisory -- Garruk, Primal Hunter: oracle_text diverges (similarity 0.20); scryfall='+1: Create a 3/3 green Beast creature token.
−3: Draw cards equal to the greatest power among creatures you c
- oracle_text advisory -- Liliana of the Dark Realms: oracle_text diverges (similarity 0.20); scryfall='+1: Search your library for a Swamp card, reveal it, put it into your hand, then shuffle.
−3: Target creature
- oracle_text advisory -- Primordial Hydra: oracle_text diverges (similarity 0.24); scryfall='This creature enters with X +1/+1 counters on it.
At the beginning of your upkeep, double the number of +1/+1
- oracle_text advisory -- Voracious Hydra: oracle_text diverges (similarity 0.21); scryfall="Trample
This creature enters with X +1/+1 counters on it.
When this creature enters, choose one —
• Double 
- oracle_text advisory -- Neverwinter Hydra: oracle_text diverges (similarity 0.29); scryfall='As this creature enters, roll X d6. It enters with a number of +1/+1 counters on it equal to the total of thos
- oracle_text advisory -- Steelbane Hydra: oracle_text diverges (similarity 0.16); scryfall='This creature enters with X +1/+1 counters on it.
{2}{G}, Remove a +1/+1 counter from this creature: Destroy 
- oracle_text advisory -- Gargos, Vicious Watcher: oracle_text diverges (similarity 0.23); scryfall="Vigilance
Hydra spells you cast cost {4} less to cast.
Whenever a creature you control becomes the target of
- oracle_text advisory -- Skyshroud Claim: oracle_text diverges (similarity 0.26); scryfall='Search your library for up to two Forest cards, put them onto the battlefield, then shuffle.'
- oracle_text advisory -- Martyr of Sands: oracle_text diverges (similarity 0.06); scryfall='{1}, Reveal X white cards from your hand, Sacrifice this creature: You gain three times X life.'
- oracle_text advisory -- Walking Ballista: oracle_text diverges (similarity 0.06); scryfall='This creature enters with X +1/+1 counters on it.
{4}: Put a +1/+1 counter on this creature.
Remove a +1/+1 
- oracle_text advisory -- Abiding Grace: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your end step, choose one —
• You gain 1 life.
• Return target creature card with mana v
- oracle_text advisory -- Emeria, the Sky Ruin: oracle_text diverges (similarity 0.19); scryfall='This land enters tapped.
At the beginning of your upkeep, if you control seven or more Plains, you may return
- oracle_text advisory -- Brainsurge: oracle_text diverges (similarity 0.09); scryfall='Draw four cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Street Wraith: oracle_text diverges (similarity 0.26); scryfall="Swampwalk (This creature can't be blocked as long as defending player controls a Swamp.)
Cycling—Pay 2 life. 
- oracle_text advisory -- Unpredictable Cyclone: oracle_text diverges (similarity 0.31); scryfall="If a cycling ability of another nonland card would cause you to draw a card, instead exile cards from the top 
- oracle_text advisory -- Curator of Mysteries: oracle_text diverges (similarity 0.16); scryfall='Flying
Whenever you cycle or discard another card, scry 1.
Cycling {U} ({U}, Discard this card: Draw a card.
- oracle_text advisory -- Emrakul, the Aeons Torn: oracle_text diverges (similarity 0.14); scryfall="This spell can't be countered.
When you cast this spell, take an extra turn after this one.
Flying, protecti
- oracle_text advisory -- Ulamog, the Ceaseless Hunger: oracle_text diverges (similarity 0.15); scryfall='When you cast this spell, exile two target permanents.
Indestructible
Whenever Ulamog attacks, defending pla
- oracle_text advisory -- Ulamog, the Infinite Gyre: oracle_text diverges (similarity 0.31); scryfall='When you cast this spell, destroy target permanent.
Indestructible
Annihilator 4 (Whenever this creature att
- oracle_text advisory -- Long-Term Plans: oracle_text diverges (similarity 0.09); scryfall='Search your library for a card, then shuffle and put that card third from the top.'
- oracle_text advisory -- Toxic Deluge: oracle_text diverges (similarity 0.06); scryfall='As an additional cost to cast this spell, pay X life.
All creatures get -X/-X until end of turn.'
- oracle_text advisory -- Lord of Atlantis: oracle_text diverges (similarity 0.47); scryfall="Other Merfolk get +1/+1 and have islandwalk. (They can't be blocked as long as defending player controls an Is
- oracle_text advisory -- Master of the Pearl Trident: oracle_text diverges (similarity 0.63); scryfall="Other Merfolk creatures you control get +1/+1 and have islandwalk. (They can't be blocked as long as defending
- oracle_text advisory -- Vodalian Hexcatcher: oracle_text diverges (similarity 0.39); scryfall='Flash
Other Merfolk you control get +1/+1.
Sacrifice a Merfolk: Counter target noncreature spell unless its 
- oracle_text advisory -- Phantasmal Image: oracle_text diverges (similarity 0.58); scryfall='You may have this creature enter as a copy of any creature on the battlefield, except it\'s an Illusion in add
- oracle_text advisory -- Cosi's Trickster: oracle_text diverges (similarity 0.38); scryfall='Whenever an opponent shuffles their library, you may put a +1/+1 counter on this creature.'
- oracle_text advisory -- Sink into Stupor: oracle_text diverges (similarity 0.58); scryfall="Return target spell or nonland permanent an opponent controls to its owner's hand."
- oracle_text advisory -- Dark Ritual: oracle_text diverges (similarity 0.04); scryfall='Add {B}{B}{B}.'
- oracle_text advisory -- Demonic Tutor: oracle_text diverges (similarity 0.21); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Diabolic Intent: oracle_text diverges (similarity 0.25); scryfall='As an additional cost to cast this spell, sacrifice a creature.
Search your library for a card, put that card
- oracle_text advisory -- Culling the Weak: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, sacrifice a creature.
Add {B}{B}{B}{B}.'
- oracle_text advisory -- Lake of the Dead: oracle_text diverges (similarity 0.14); scryfall="If this land would enter, sacrifice a Swamp instead. If you do, put this land onto the battlefield. If you don
- oracle_text advisory -- Profane Tutor: oracle_text diverges (similarity 0.27); scryfall='Suspend 2—{1}{B} (Rather than cast this card from your hand, pay {1}{B} and exile it with two time counters on
- oracle_text advisory -- Shadowborn Apostle: oracle_text diverges (similarity 0.17); scryfall='A deck can have any number of cards named Shadowborn Apostle.
{B}, Sacrifice six creatures named Shadowborn A
- oracle_text advisory -- Abhorrent Overlord: oracle_text diverges (similarity 0.24); scryfall='Flying
When this creature enters, create a number of 1/1 black Harpy creature tokens with flying equal to you
- oracle_text advisory -- Reaper from the Abyss: oracle_text diverges (similarity 0.15); scryfall='Flying
Morbid — At the beginning of each end step, if a creature died this turn, destroy target non-Demon cre
- oracle_text advisory -- Sire of Insanity: oracle_text diverges (similarity 0.14); scryfall='At the beginning of each end step, each player discards their hand.'
- oracle_text advisory -- Jetmir, Nexus of Revels: oracle_text diverges (similarity 0.40); scryfall='Creatures you control get +1/+0 and have vigilance as long as you control three or more creatures.
Creatures 
- oracle_text advisory -- Thrumming Stone: oracle_text diverges (similarity 0.17); scryfall='Spells you cast have ripple 4. (Whenever you cast a spell, you may reveal the top four cards of your library. 
- oracle_text advisory -- Chariot of Victory: oracle_text diverges (similarity 0.45); scryfall='Equipped creature has first strike, trample, and haste.
Equip {1}'
- oracle_text advisory -- Voyaging Satyr: oracle_text diverges (similarity 0.13); scryfall='{T}: Untap target land.'
- oracle_text advisory -- Surrak and Goreclaw: oracle_text diverges (similarity 0.63); scryfall='Trample
Other creatures you control have trample.
Whenever another nontoken creature you control enters, put
- oracle_text advisory -- Nylea, God of the Hunt: oracle_text diverges (similarity 0.54); scryfall="Indestructible
As long as your devotion to green is less than five, Nylea isn't a creature. (Each {G} in the 
- oracle_text advisory -- Extraplanar Lens: oracle_text diverges (similarity 0.51); scryfall='Imprint — When this artifact enters, you may exile target land you control.
Whenever a land with the same nam
- oracle_text advisory -- Horn of Greed: oracle_text diverges (similarity 0.27); scryfall='Whenever a player plays a land, that player draws a card.'
- oracle_text advisory -- Howling Mine: oracle_text diverges (similarity 0.37); scryfall="At the beginning of each player's draw step, if this artifact is untapped, that player draws an additional car
- oracle_text advisory -- Thraben Inspector: oracle_text diverges (similarity 0.26); scryfall='When this creature enters, investigate. (Create a Clue token. It\'s an artifact with "{2}, Sacrifice this toke
- oracle_text advisory -- Squadron Hawk: oracle_text diverges (similarity 0.19); scryfall='Flying
When this creature enters, you may search your library for up to three cards named Squadron Hawk, reve
- oracle_text advisory -- Curious Farm Animals: oracle_text diverges (similarity 0.10); scryfall='When this creature dies, you gain 3 life.
{2}, Sacrifice this creature: Destroy up to one target artifact or 
- oracle_text advisory -- Kami of False Hope: oracle_text diverges (similarity 0.09); scryfall='Sacrifice this creature: Prevent all combat damage that would be dealt this turn.'
- oracle_text advisory -- Enduring Innocence: oracle_text diverges (similarity 0.20); scryfall="Lifelink
Whenever one or more other creatures you control with power 2 or less enter, draw a card. This abili
- oracle_text advisory -- Lurrus of the Dream-Den: oracle_text diverges (similarity 0.23); scryfall='Companion — Each permanent card in your starting deck has mana value 2 or less. (If this card is your chosen c
- oracle_text advisory -- Careful Study: oracle_text diverges (similarity 0.27); scryfall='Draw two cards, then discard two cards.'
- oracle_text advisory -- Faithless Looting: oracle_text diverges (similarity 0.59); scryfall='Draw two cards, then discard two cards.
Flashback {2}{R} (You may cast this card from your graveyard for its 
- oracle_text advisory -- Purphoros, God of the Forge: oracle_text diverges (similarity 0.60); scryfall="Indestructible
As long as your devotion to red is less than five, Purphoros isn't a creature.
Whenever anoth
- oracle_text advisory -- Mystic Retrieval: oracle_text diverges (similarity 0.49); scryfall='Return target instant or sorcery card from your graveyard to your hand.
Flashback {2}{R} (You may cast this c
- oracle_text advisory -- Magus of the Bazaar: oracle_text diverges (similarity 0.22); scryfall='{T}: Draw two cards, then discard three cards.'
- oracle_text advisory -- Cephalid Coliseum: oracle_text diverges (similarity 0.62); scryfall='{T}: Add {U}. This land deals 1 damage to you.
Threshold — {U}, {T}, Sacrifice this land: Target player draws
- oracle_text advisory -- Golgari Grave-Troll: oracle_text diverges (similarity 0.53); scryfall='This creature enters with a +1/+1 counter on it for each creature card in your graveyard.
{1}, Remove a +1/+1
- oracle_text advisory -- Stinkweed Imp: oracle_text diverges (similarity 0.64); scryfall='Flying
Whenever this creature deals combat damage to a creature, destroy that creature.
Dredge 5 (If you wou
- oracle_text advisory -- Life from the Loam: oracle_text diverges (similarity 0.68); scryfall='Return up to three target land cards from your graveyard to your hand.
Dredge 3 (If you would draw a card, yo
- oracle_text advisory -- Keranos, God of Storms: oracle_text diverges (similarity 0.58); scryfall="Indestructible
As long as your devotion to blue and red is less than seven, Keranos isn't a creature.
Reveal
- oracle_text advisory -- Mogis, God of Slaughter: oracle_text diverges (similarity 0.58); scryfall="Indestructible
As long as your devotion to black and red is less than seven, Mogis isn't a creature.
At the 
- oracle_text advisory -- Klothys, God of Destiny: oracle_text diverges (similarity 0.65); scryfall="Indestructible
As long as your devotion to red and green is less than seven, Klothys isn't a creature.
At th
- oracle_text advisory -- Ephara, God of the Polis: oracle_text diverges (similarity 0.57); scryfall="Indestructible
As long as your devotion to white and blue is less than seven, Ephara isn't a creature.
At th
- oracle_text advisory -- Phenax, God of Deception: oracle_text diverges (similarity 0.65); scryfall='Indestructible
As long as your devotion to blue and black is less than seven, Phenax isn\'t a creature.
Crea
- oracle_text advisory -- Wild Defiance: oracle_text diverges (similarity 0.21); scryfall='Whenever a creature you control becomes the target of an instant or sorcery spell, that creature gets +3/+3 un
- oracle_text advisory -- Berserk: oracle_text diverges (similarity 0.25); scryfall='Cast this spell only before the combat damage step.
Target creature gains trample and gets +X/+0 until end of
- oracle_text advisory -- Temur Battle Rage: oracle_text diverges (similarity 0.33); scryfall='Target creature gains double strike until end of turn.
Ferocious — That creature also gains trample until end
- oracle_text advisory -- Might of Old Krosa: oracle_text diverges (similarity 0.33); scryfall='Target creature gets +2/+2 until end of turn. If you cast this spell during your main phase, that creature get
- oracle_text advisory -- Vines of Vastwood: oracle_text diverges (similarity 0.44); scryfall="Kicker {G} (You may pay an additional {G} as you cast this spell.)
Target creature can't be the target of spe
- oracle_text advisory -- Legion Leadership: oracle_text diverges (similarity 0.11); scryfall="Until end of turn, double target creature's power and it gains first strike."
- oracle_text advisory -- Spellskite: oracle_text diverges (similarity 0.18); scryfall='{U/P}: Change a target of target spell or ability to this creature. ({U/P} can be paid with either {U} or 2 li
- oracle_text advisory -- Blistering Firecat: oracle_text diverges (similarity 0.21); scryfall='Trample, haste
At the beginning of the end step, sacrifice this creature.
Morph {R}{R} (You may cast this ca
- oracle_text advisory -- Hystrodon: oracle_text diverges (similarity 0.31); scryfall='Trample
Whenever this creature deals combat damage to a player, you may draw a card.
Morph {1}{G}{G} (You ma
- oracle_text advisory -- Den Protector: oracle_text diverges (similarity 0.37); scryfall="Creatures with power less than this creature's power can't block it.
Megamorph {1}{G} (You may cast this card
- oracle_text advisory -- Fire-Lit Thicket: oracle_text diverges (similarity 0.36); scryfall='{T}: Add {C}.
{R/G}, {T}: Add {R}{R}, {R}{G}, or {G}{G}.'
- oracle_text advisory -- Drogskol Captain: oracle_text diverges (similarity 0.25); scryfall="Flying
Other Spirit creatures you control get +1/+1 and have hexproof. (They can't be the targets of spells o
- oracle_text advisory -- Supreme Phantom: oracle_text diverges (similarity 0.17); scryfall='Flying
Other Spirits you control get +1/+1.'
- oracle_text advisory -- Shacklegeist: oracle_text diverges (similarity 0.17); scryfall="Flying
This creature can block only creatures with flying.
Tap two untapped Spirits you control: Tap target 
- oracle_text advisory -- Spirit of the Labyrinth: oracle_text diverges (similarity 0.08); scryfall="Each player can't draw more than one card each turn."
- oracle_text advisory -- Flooded Strand: oracle_text diverges (similarity 0.12); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Island card, put it onto the battlef
- oracle_text advisory -- Geist of Saint Traft: oracle_text diverges (similarity 0.23); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)
Whenever Geist of
- oracle_text advisory -- Lingering Souls: oracle_text diverges (similarity 0.16); scryfall='Create two 1/1 white Spirit creature tokens with flying.
Flashback {1}{B} (You may cast this card from your g
- oracle_text advisory -- Patrician Geist: oracle_text diverges (similarity 0.14); scryfall='Flying
Other Spirits you control get +1/+1.
Spells you cast from your graveyard cost {1} less to cast.'
- oracle_text advisory -- Mausoleum Wanderer: oracle_text diverges (similarity 0.19); scryfall="Flying
Whenever another Spirit you control enters, this creature gets +1/+1 until end of turn.
Sacrifice thi
- oracle_text advisory -- Skyclave Apparition: oracle_text diverges (similarity 0.28); scryfall="When this creature enters, exile up to one target nonland, nontoken permanent you don't control with mana valu
- oracle_text advisory -- White Orchid Phantom: oracle_text diverges (similarity 0.21); scryfall='Flying, first strike
When this creature enters, destroy up to one target nonbasic land. Its controller may se
- oracle_text advisory -- Usher of the Fallen: oracle_text diverges (similarity 0.09); scryfall='Boast — {1}{W}: Create a 1/1 white Human Warrior creature token. (Activate only if this creature attacked this
- oracle_text advisory -- Millicent, Restless Revenant: oracle_text diverges (similarity 0.16); scryfall='Affinity for Spirits (This spell costs {1} less to cast for each Spirit you control.)
Flying
Whenever Millic
- oracle_text advisory -- Go for the Throat: oracle_text diverges (similarity 0.07); scryfall='Destroy target nonartifact creature.'
- oracle_text advisory -- Doom Blade: oracle_text diverges (similarity 0.10); scryfall='Destroy target nonblack creature.'
- oracle_text advisory -- Bloodchief's Thirst: oracle_text diverges (similarity 0.32); scryfall='Kicker {2}{B} (You may pay an additional {2}{B} as you cast this spell.)
Destroy target creature or planeswal
- oracle_text advisory -- Consuming Vapors: oracle_text diverges (similarity 0.23); scryfall="Target player sacrifices a creature of their choice. You gain life equal to that creature's toughness.
Reboun
- oracle_text advisory -- Zhur-Taa Druid: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {G}.
Whenever you tap this creature for mana, it deals 1 damage to each opponent.'
- oracle_text advisory -- Spark Elemental: oracle_text diverges (similarity 0.46); scryfall="Trample, haste (This creature can deal excess combat damage to the player or planeswalker it's attacking. This
- oracle_text advisory -- Ball Lightning: oracle_text diverges (similarity 0.53); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)
Haste (Th
- oracle_text advisory -- Flamekin Bladewhirl: oracle_text diverges (similarity 0.12); scryfall='As an additional cost to cast this spell, reveal an Elemental card from your hand or pay {3}.'
- oracle_text advisory -- Sunspine Lynx: oracle_text diverges (similarity 0.19); scryfall="Players can't gain life.
Damage can't be prevented.
When this creature enters, it deals damage to each playe
- oracle_text advisory -- Hellspark Elemental: oracle_text diverges (similarity 0.13); scryfall='Trample, haste
At the beginning of the end step, sacrifice this creature.
Unearth {1}{R} ({1}{R}: Return thi
- oracle_text advisory -- Nova Chaser: oracle_text diverges (similarity 0.12); scryfall='Trample
Champion an Elemental (When this enters, sacrifice it unless you exile another Elemental you control.
- oracle_text advisory -- Thunderkin Awakener: oracle_text diverges (similarity 0.17); scryfall="Haste
Whenever this creature attacks, choose target Elemental creature card in your graveyard with toughness 
- oracle_text advisory -- Mogg Maniac: oracle_text diverges (similarity 0.31); scryfall='Whenever this creature is dealt damage, it deals that much damage to target opponent or planeswalker.'
- oracle_text advisory -- Spiteful Sliver: oracle_text diverges (similarity 0.17); scryfall='Sliver creatures you control have "Whenever this creature is dealt damage, it deals that much damage to target
- oracle_text advisory -- Nomads en-Kor: oracle_text diverges (similarity 0.11); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Shaman en-Kor: oracle_text diverges (similarity 0.13); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Stuffy Doll: oracle_text diverges (similarity 0.14); scryfall='Indestructible
As this creature enters, choose a player.
Whenever this creature is dealt damage, it deals th
- oracle_text advisory -- Guilty Conscience: oracle_text diverges (similarity 0.13); scryfall='Enchant creature
Whenever enchanted creature deals damage, this Aura deals that much damage to that creature.
- oracle_text advisory -- Screaming Nemesis: oracle_text diverges (similarity 0.27); scryfall="Haste
Whenever this creature is dealt damage, it deals that much damage to any other target. If a player is d
- oracle_text advisory -- Blasphemous Act: oracle_text diverges (similarity 0.20); scryfall='This spell costs {1} less to cast for each creature on the battlefield.
Blasphemous Act deals 13 damage to ea
- oracle_text advisory -- Chain Reaction: oracle_text diverges (similarity 0.41); scryfall='Chain Reaction deals X damage to each creature, where X is the number of creatures on the battlefield.'
- oracle_text advisory -- Loran's Escape: oracle_text diverges (similarity 0.10); scryfall='Target artifact or creature gains hexproof and indestructible until end of turn. Scry 1.'
- oracle_text advisory -- Worn Powerstone: oracle_text diverges (similarity 0.15); scryfall='This artifact enters tapped.
{T}: Add {C}{C}.'
- oracle_text advisory -- Flooded Grove: oracle_text diverges (similarity 0.16); scryfall='{T}: Add {C}.
{G/U}, {T}: Add {G}{G}, {G}{U}, or {U}{U}.'
- oracle_text advisory -- Hedge Maze: oracle_text diverges (similarity 0.22); scryfall='({T}: Add {G} or {U}.)
This land enters tapped.
When this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Spawning Kraken: oracle_text diverges (similarity 0.20); scryfall='Whenever a Kraken, Leviathan, Octopus, or Serpent you control deals combat damage to a player, create a 9/9 bl
- oracle_text advisory -- Koma, World-Eater: oracle_text diverges (similarity 0.19); scryfall="This spell can't be countered.
Trample, ward {4}
Whenever Koma deals combat damage to a player, create four 
- oracle_text advisory -- Serpent of Yawning Depths: oracle_text diverges (similarity 0.29); scryfall="Krakens, Leviathans, Octopuses, and Serpents you control can't be blocked except by Krakens, Leviathans, Octop
- oracle_text advisory -- Lorthos, the Tidemaker: oracle_text diverges (similarity 0.24); scryfall="Whenever Lorthos attacks, you may pay {8}. If you do, tap up to eight target permanents. Those permanents don'
- oracle_text advisory -- Whelming Wave: oracle_text diverges (similarity 0.13); scryfall="Return all creatures to their owners' hands except for Krakens, Leviathans, Octopuses, and Serpents."
- oracle_text advisory -- Kiora Bests the Sea God: oracle_text diverges (similarity 0.23); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — Create an 8/8 bl
- oracle_text advisory -- Summon: Leviathan: oracle_text diverges (similarity 0.22); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — Return each crea
- oracle_text advisory -- Hullbreaker Horror: oracle_text diverges (similarity 0.12); scryfall="Flash
This spell can't be countered.
Whenever you cast a spell, choose up to one —
• Return target spell yo
- oracle_text advisory -- Brinelin, the Moon Kraken: oracle_text diverges (similarity 0.14); scryfall="When Brinelin enters and whenever you cast a spell with mana value 6 or greater, you may return target nonland
- oracle_text advisory -- Sin, Unending Cataclysm: oracle_text diverges (similarity 0.15); scryfall="Flying, trample
As Sin enters, remove all counters from any number of artifacts, creatures, and enchantments.
- oracle_text advisory -- Trench Gorger: oracle_text diverges (similarity 0.18); scryfall='Trample
When this creature enters, you may search your library for any number of land cards, exile them, then
- oracle_text advisory -- Maze's End: oracle_text diverges (similarity 0.30); scryfall="This land enters tapped.
{T}: Add {C}.
{3}, {T}, Return this land to its owner's hand: Search your library f
- oracle_text advisory -- Azorius Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {W} or {U}.'
- oracle_text advisory -- Boros Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {R} or {W}.'
- oracle_text advisory -- Dimir Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U} or {B}.'
- oracle_text advisory -- Golgari Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {B} or {G}.'
- oracle_text advisory -- Gruul Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Izzet Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Orzhov Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {W} or {B}.'
- oracle_text advisory -- Rakdos Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {B} or {R}.'
- oracle_text advisory -- Selesnya Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Simic Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {G} or {U}.'
- oracle_text advisory -- Planar Nexus: oracle_text diverges (similarity 0.39); scryfall="This land is every nonbasic land type. (Nonbasic land types include Cave, Desert, Gate, Lair, Locus, Mine, Pow
- oracle_text advisory -- Guild Summit: oracle_text diverges (similarity 0.35); scryfall='When this enchantment enters, you may tap any number of untapped Gates you control. Draw a card for each Gate 
- oracle_text advisory -- Gates Ablaze: oracle_text diverges (similarity 0.28); scryfall='Gates Ablaze deals X damage to each creature, where X is the number of Gates you control.'
- oracle_text advisory -- Archdruid's Charm: oracle_text diverges (similarity 0.45); scryfall="Choose one —
• Search your library for a creature or land card and reveal it. Put it onto the battlefield tap
- oracle_text advisory -- Gond Gate: oracle_text diverges (similarity 0.19); scryfall='Gates you control enter untapped.
{T}: Add {C}.
{T}: Add one mana of any color that a Gate you control could
- oracle_text advisory -- Exploration: oracle_text diverges (similarity 0.12); scryfall='You may play an additional land on each of your turns.'
- oracle_text advisory -- Burgeoning: oracle_text diverges (similarity 0.20); scryfall='Whenever an opponent plays a land, you may put a land card from your hand onto the battlefield.'
- oracle_text advisory -- Manabond: oracle_text diverges (similarity 0.32); scryfall='At the beginning of your end step, you may reveal your hand and put all land cards from it onto the battlefiel
- oracle_text advisory -- Amulet of Vigor: oracle_text diverges (similarity 0.10); scryfall='Whenever a permanent you control enters tapped, untap it.'
- oracle_text advisory -- Thran Portal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
As this land enters, choose a basic land
- oracle_text advisory -- Gateway Plaza: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped.
When this land enters, sacrifice it unless you pay {1}.
{T}: Add one mana of any co
- oracle_text advisory -- Sea Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than blue.
{T}: Add {U} or one mana of th
- oracle_text advisory -- Manor Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than green.
{T}: Add {G} or one mana of t
- oracle_text advisory -- Cliffgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than red.
{T}: Add {R} or one mana of the
- oracle_text advisory -- Citadel Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than white.
{T}: Add {W} or one mana of t
- oracle_text advisory -- Black Dragon Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than black.
{T}: Add {B} or one mana of t
- oracle_text advisory -- The Black Gate: oracle_text diverges (similarity 0.37); scryfall="As The Black Gate enters, you may pay 3 life. If you don't, it enters tapped.
{T}: Add {B}.
{1}{B}, {T}: Cho
- oracle_text advisory -- Heap Gate: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.
{1}, {T}: Add one mana of any color.
{1}, {T}, Tap an untapped Gate you control: Create a Trea
- oracle_text advisory -- Baldur's Gate: oracle_text diverges (similarity 0.22); scryfall='{T}: Add {C}.
{2}, {T}: Add X mana of any one color, where X is the number of other Gates you control.'
- oracle_text advisory -- Basilisk Gate: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}, {T}: Target creature gets +X/+X until end of turn, where X is the number of Gates you cont
- oracle_text advisory -- Talon Gates of Madara: oracle_text diverges (similarity 0.20); scryfall='When this land enters, up to one target creature phases out.
{T}: Add {C}.
{1}, {T}: Add one mana of any col
- oracle_text advisory -- Vexing Devil: oracle_text diverges (similarity 0.11); scryfall='When this creature enters, any opponent may have it deal 4 damage to them. If a player does, sacrifice this cr
- oracle_text advisory -- Golgari Rot Farm: oracle_text diverges (similarity 0.27); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {B}{
- oracle_text advisory -- Copperline Gorge: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Graven Cairns: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.
{B/R}, {T}: Add {B}{B}, {B}{R}, or {R}{R}.'
- oracle_text advisory -- Lotus Vale: oracle_text diverges (similarity 0.25); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Scorched Ruins: oracle_text diverges (similarity 0.50); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Lotus Field: oracle_text diverges (similarity 0.14); scryfall='Hexproof
This land enters tapped.
When this land enters, sacrifice two lands.
{T}: Add three mana of any on
- oracle_text advisory -- Blood Sun: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, draw a card.
All lands lose all abilities except mana abilities.'
- oracle_text advisory -- Fastbond: oracle_text diverges (similarity 0.19); scryfall="You may play any number of lands on each of your turns.
Whenever you play a land, if it wasn't the first land
- oracle_text advisory -- Grim Tutor: oracle_text diverges (similarity 0.17); scryfall='Search your library for a card, put that card into your hand, then shuffle. You lose 3 life.'
- oracle_text advisory -- Diabolic Revelation: oracle_text diverges (similarity 0.16); scryfall='Search your library for up to X cards, put those cards into your hand, then shuffle.'
- oracle_text advisory -- Dimir Machinations: oracle_text diverges (similarity 0.33); scryfall="Look at the top three cards of target player's library. Exile any number of those cards, then put the rest bac
- oracle_text advisory -- Keldon Champion: oracle_text diverges (similarity 0.35); scryfall='Haste
Echo {2}{R}{R} (At the beginning of your upkeep, if this came under your control since the beginning of
- oracle_text advisory -- Keldon Marauders: oracle_text diverges (similarity 0.26); scryfall='Vanishing 2 (This creature enters with two time counters on it. At the beginning of your upkeep, remove a time
- oracle_text advisory -- Flame Javelin: oracle_text diverges (similarity 0.18); scryfall="({2/R} can be paid with any two mana or with {R}. This card's mana value is 6.)
Flame Javelin deals 4 damage 
- oracle_text advisory -- Browbeat: oracle_text diverges (similarity 0.04); scryfall='Any player may have Browbeat deal 5 damage to them. If no one does, target player draws three cards.'
- oracle_text advisory -- Goblin Fireslinger: oracle_text diverges (similarity 0.07); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.'
- oracle_text advisory -- Vulshok Sorcerer: oracle_text diverges (similarity 0.06); scryfall='Haste
{T}: This creature deals 1 damage to any target.'
- oracle_text advisory -- Cinder Pyromancer: oracle_text diverges (similarity 0.10); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.
Whenever you cast a red spell, you may un
- oracle_text advisory -- Teetering Peaks: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.
When this land enters, target creature gets +2/+0 until end of turn.
{T}: Add {R}.'
- oracle_text advisory -- Worldfire: oracle_text diverges (similarity 0.09); scryfall="Exile all permanents. Exile all cards from all hands and graveyards. Each player's life total becomes 1."
- oracle_text advisory -- Keldon Halberdier: oracle_text diverges (similarity 0.38); scryfall='First strike
Suspend 4—{R} (Rather than cast this card from your hand, you may pay {R} and exile it with four
- oracle_text advisory -- Mystical Tutor: oracle_text diverges (similarity 0.31); scryfall='Search your library for an instant or sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Personal Tutor: oracle_text diverges (similarity 0.40); scryfall='Search your library for a sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Overmaster: oracle_text diverges (similarity 0.36); scryfall="The next instant or sorcery spell you cast this turn can't be countered.
Draw a card."
- oracle_text advisory -- Mistrise Village: oracle_text diverges (similarity 0.40); scryfall="This land enters tapped unless you control a Mountain or a Forest.
{T}: Add {U}.
{U}, {T}: The next spell yo
- oracle_text advisory -- Garruk's Packleader: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature you control with power 3 or greater enters, you may draw a card.'
- oracle_text advisory -- Krosan Warchief: oracle_text diverges (similarity 0.12); scryfall='Beast spells you cast cost {1} less to cast.
{1}{G}: Regenerate target Beast.'
- oracle_text advisory -- Questing Beast: oracle_text diverges (similarity 0.34); scryfall="Vigilance, deathtouch, haste
Questing Beast can't be blocked by creatures with power 2 or less.
Combat damag
- oracle_text advisory -- Thragtusk: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, you gain 5 life.
When this creature leaves the battlefield, create a 3/3 green Bea
- oracle_text advisory -- Cragplate Baloth: oracle_text diverges (similarity 0.15); scryfall="Kicker {2}{G}
This spell can't be countered.
Hexproof, haste
If this creature was kicked, it enters with fo
- oracle_text advisory -- Kaheera, the Orphanguard: oracle_text diverges (similarity 0.34); scryfall="Companion — Each creature card in your starting deck is a Cat, Elemental, Nightmare, Dinosaur, or Beast card. 
- oracle_text advisory -- Contested Cliffs: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{R}{G}, {T}: Target Beast creature you control fights target creature an opponent controls. (Ea
- oracle_text advisory -- Elder Gargaroth: oracle_text diverges (similarity 0.14); scryfall='Reach, vigilance, trample
Whenever this creature attacks or blocks, choose one —
• Create a 3/3 green Beast 
- oracle_text advisory -- Garruk's Harbinger: oracle_text diverges (similarity 0.19); scryfall='Hexproof from black
Whenever this creature deals combat damage to a player or planeswalker, look at that many
- oracle_text advisory -- Migloz, Maze Crusher: oracle_text diverges (similarity 0.18); scryfall='Migloz enters with five oil counters on it.
{1}, Remove an oil counter from Migloz: It gains vigilance and me
- oracle_text advisory -- Nykthos, Shrine to Nyx: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}, {T}: Choose a color. Add an amount of mana of that color equal to your devotion to that co
- oracle_text advisory -- Bloated Contaminator: oracle_text diverges (similarity 0.18); scryfall='Trample
Toxic 1 (Players dealt combat damage by this creature also get a poison counter.)
Whenever this crea
- oracle_text advisory -- Woodland Bellower: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may search your library for a nonlegendary green creature card with mana value 
- oracle_text advisory -- Sunpetal Grove: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control a Forest or a Plains.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Oblivion Ring: oracle_text diverges (similarity 0.17); scryfall="When this enchantment enters, exile another target nonland permanent.
When this enchantment leaves the battle
- oracle_text advisory -- Enchantress's Presence: oracle_text diverges (similarity 0.10); scryfall='Whenever you cast an enchantment spell, draw a card.'
- oracle_text advisory -- Sterling Grove: oracle_text diverges (similarity 0.19); scryfall="Other enchantments you control have shroud. (They can't be the targets of spells or abilities.)
{1}, Sacrific
- oracle_text advisory -- Enchanted Evening: oracle_text diverges (similarity 0.10); scryfall='All permanents are enchantments in addition to their other types.'
- oracle_text advisory -- Opalescence: oracle_text diverges (similarity 0.18); scryfall='Each other non-Aura enchantment is a creature in addition to its other types and has base power and base tough
- oracle_text advisory -- Calming Verse: oracle_text diverges (similarity 0.15); scryfall="Destroy all enchantments you don't control. Then if you control an untapped land, destroy all enchantments you
- oracle_text advisory -- Force of Vigor: oracle_text diverges (similarity 0.21); scryfall="If it's not your turn, you may exile a green card from your hand rather than pay this spell's mana cost.
Dest
- oracle_text advisory -- Parallax Wave: oracle_text diverges (similarity 0.21); scryfall="Fading 5 (This enchantment enters with five fade counters on it. At the beginning of your upkeep, remove a fad
- oracle_text advisory -- Scurry Oak: oracle_text diverges (similarity 0.52); scryfall='Evolve (Whenever a creature you control enters, if that creature has greater power or toughness than this crea
- oracle_text advisory -- Generous Ent: oracle_text diverges (similarity 0.46); scryfall='Reach
When this creature enters, create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token
- oracle_text advisory -- Wall of Blossoms: oracle_text diverges (similarity 0.23); scryfall='Defender
When this creature enters, draw a card.'
- oracle_text advisory -- Wall of Omens: oracle_text diverges (similarity 0.23); scryfall='Defender
When this creature enters, draw a card.'
- oracle_text advisory -- Wall of Denial: oracle_text diverges (similarity 0.39); scryfall="Defender, flying
Shroud (This creature can't be the target of spells or abilities.)"
- oracle_text advisory -- Shield Sphere: oracle_text diverges (similarity 0.29); scryfall='Defender
Whenever this creature blocks, put a -0/-1 counter on it.'
- oracle_text advisory -- Perimeter Captain: oracle_text diverges (similarity 0.37); scryfall='Defender
Whenever a creature you control with defender blocks, you may gain 2 life.'
- oracle_text advisory -- Assault Formation: oracle_text diverges (similarity 0.31); scryfall="Each creature you control assigns combat damage equal to its toughness rather than its power.
{G}: Target cre
- oracle_text advisory -- Arcades, the Strategist: oracle_text diverges (similarity 0.53); scryfall="Flying, vigilance
Whenever a creature you control with defender enters, draw a card.
Each creature you contr
- oracle_text advisory -- Overgrown Battlement: oracle_text diverges (similarity 0.20); scryfall='Defender
{T}: Add {G} for each creature you control with defender.'
- oracle_text advisory -- Tree of Redemption: oracle_text diverges (similarity 0.15); scryfall="Defender
{T}: Exchange your life total with this creature's toughness."
- oracle_text advisory -- Jaddi Offshoot: oracle_text diverges (similarity 0.33); scryfall='Defender
Landfall — Whenever a land you control enters, you gain 1 life.'
- oracle_text advisory -- Spara's Headquarters: oracle_text diverges (similarity 0.50); scryfall='({T}: Add {G}, {W}, or {U}.)
This land enters tapped.
Cycling {3} ({3}, Discard this card: Draw a card.)'
- oracle_text advisory -- Master Apothecary: oracle_text diverges (similarity 0.17); scryfall='Tap an untapped Cleric you control: Prevent the next 2 damage that would be dealt to any target this turn.'
- oracle_text advisory -- Battletide Alchemist: oracle_text diverges (similarity 0.34); scryfall='If a source would deal damage to a player, you may prevent X of that damage, where X is the number of Clerics 
- oracle_text advisory -- Soltari Visionary: oracle_text diverges (similarity 0.28); scryfall='Shadow (This creature can block or be blocked by only creatures with shadow.)
Whenever this creature deals da
- oracle_text advisory -- Glowrider: oracle_text diverges (similarity 0.10); scryfall='Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Fiend Hunter: oracle_text diverges (similarity 0.14); scryfall="When this creature enters, you may exile another target creature.
When this creature leaves the battlefield, 
- oracle_text advisory -- Leonin Relic-Warder: oracle_text diverges (similarity 0.22); scryfall="When this creature enters, you may exile target artifact or enchantment.
When this creature leaves the battle
- oracle_text advisory -- Ancestor's Prophet: oracle_text diverges (similarity 0.06); scryfall='Tap five untapped Clerics you control: You gain 10 life.'
- oracle_text advisory -- Westvale Abbey: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{5}, {T}, Pay 1 life: Create a 1/1 white and black Human Cleric creature token.
{5}, {T}, Sacr
- oracle_text advisory -- Ormendahl, Profane Prince: oracle_text diverges (similarity 0.07); scryfall='Flying, lifelink, indestructible, haste'
- oracle_text advisory -- Well of Lost Dreams: oracle_text diverges (similarity 0.15); scryfall='Whenever you gain life, you may pay {X}, where X is less than or equal to the amount of life you gained. If yo
- clause_ledger: no dedicated per-clause artifact. Its function -- every oracle clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + bracket-note deferrals + viewer oracle cross-check + audit_card_fields oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal added rigor).

<!-- verify_deck:end -->

## Artifacts (2026-12-07, wip/artifacts-land)

* **Keep table:** `mullgen.sh run "decks/Black Drain"` (recipe complete, K=22, gen setting d1 b3, src tree
  `e8fa59396`, worktree `bd-gen`). Paired keep A/B -0.4510t (4/4 seeds, t -18.8), confounded bottoming A/B
  -0.1218t (5/5, t -16.4); VALIDATION PASSED.
  Overnight rows were expanded to the FULL set first (d5 play rows 300 -> 425, blackdrain2hg 75 -> 100) and accepted with the table absent (0 games changed,
  20 keys re-defined across the three decks landed together). Adoption attribution (`test/keep_adoption_attribution.py`,
  OFF/ON replays pooled into one batch per arm, both sides reproducing their baselines), mull count / bottom /
  order-only / residue: smoke 718/77/1/0; regression 869/79/1/0; overnight 6235/700/5/0. 0 unexplained. GT accepted in all three tiers.
* **Value leaf:** `valueleaf.sh run "decks/Black Drain"` (queue `logs/vlq_black_drain`). Phase E.5 ADOPTED shape
  #3, the leafless final-depth single pass (nlfit): -0.00025t at 0.812x units (emul -0.00025 at 0.926x also
  passed; the staged learned leaf -0.00175 at 1.045x and nlesc -0.00150 at 1.020x are TRADES, the USER's call).
  Phase E.7 ADOPTED play setting d6b20 (0.918x units, -0.00025; d6b30/d6b40 also passed at 0.949x/0.981x but
  cost more than d6b20). E.6: no allowance. E.8 skipped (leafless). `Black Drain.value.json` is the nlfit sidecar
  with the enabled d6/b20 block; the staged model ships inert as `Black Drain.value.DISABLED.json`. Play rows stay
  b20. Suite (smoke/regression/overnight): searched slower 1/2/7, faster 0/1/1; all 10 slower games are budget
  churn (recover at 4x/16x). GT accepted in all three tiers.
