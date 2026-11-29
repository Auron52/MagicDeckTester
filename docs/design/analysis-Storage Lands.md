# Analysis ledger -- Storage Lands

Deck: `decks/Storage Lands/Storage Lands.cod` (60 cards, R/G). Started 2026-11-28.
Worktree: `.claude/worktrees/storage-lands`, branch `wip/storage-lands`, based on origin
`c24ed0f05` (`HEAD:src` a45c79657).

Plan (as read from the list): ramp on storage lands (Dwarven Hold, Mercadian Bazaar, Hollow Trees,
Rushwood Grove), depletion lands (Sandstone Needle, Hickory Woodlot), Gemstone Mine, Tinder Farm,
Lotus Bloom, rituals (Seething Song, Irencrag Feat) and extra land drops (Exploration,
Burgeoning); finish with Crackle with Power (5X face), Fall of the Titans (X to up to two targets,
surge) or Emrakul, the Aeons Torn (15 mana; extra turn on cast; 15 flying). Maze of Ith and
Drop of Honey are defensive cards; in the goldfish they are near-dead (see Stage 1 notes).

Sideboard: no wish effect, so `sideboard.reachable: false` (correctly unscanned).

## Stage 1 -- coverage (2026-11-28)

Missing (6): Rushwood Grove, Hollow Trees, Drop of Honey, Maze of Ith, Fall of the Titans,
Tinder Farm. Every other card `full` (Emrakul, Burgeoning, Exploration, Crackle, Lotus Bloom,
Irencrag Feat, Seething Song, Dwarven Hold, Mercadian Bazaar, Sandstone Needle, Hickory Woodlot,
Gemstone Mine, Stomping Ground, Forest). No fetchlands (fetch-hold review not required).

| card | proposed tier | notes |
|---|---|---|
| Rushwood Grove | 1 | green Mercadian Bazaar (`storage_land`, `storage_charge_mode: tap`, produces G) |
| Hollow Trees | 1 | green Dwarven Hold (`storage_land`, `storage_charge_mode: upkeep_if_tapped`, produces G) |
| Tinder Farm | 1-2 | enters tapped; {T}: G; {T}, sac: {R}{W} -- check for an existing sac-for-two land param |
| Fall of the Titans | 2-3 | {X}{X}{R} instant, X damage to each of up to two targets; SURGE {X}{R} (no surge in the engine yet) |
| Drop of Honey | 3 | {G} enchantment: upkeep destroy the least-power creature (either side; ties = your choice); sacrifice it when no creatures are on the battlefield. Opponent spawns exist in 8/10 games; it can also kill our own Emrakul. |
| Maze of Ith | 1-2 | land, no mana; "untap target attacking creature, prevent its combat damage" -- the passive opponent never attacks, so the only legal targets are our own attackers, and using it is strictly dominated |

## Stage 2 -- implementation (2026-11-28, Stage-2 integrator)

Oracle text and `mana_cost` for all six came from Scryfall (`logs/storage-lands/scryfall/`), pasted verbatim.

| card | tier | template + params | engine | viewer |
|---|---|---|---|---|
| Rushwood Grove | 1 | basic_land; `produces` [G], `enters_tapped`, `storage_land`, `storage_charge_mode: tap` | none: the storage path is colour-generic (every burst site reads `produces` through EffectiveProducesFor / PermanentManaYield; the only red-keyed storage line is WorldfireProvider's, not this deck's) | A: the storage hold decision (as Mercadian Bazaar) |
| Hollow Trees | 1 | basic_land; `produces` [G], `enters_tapped`, `storage_land`, `storage_charge_mode: upkeep_if_tapped` | none (as above) | A: the pre-draw `storage_hold` decision (as Dwarven Hold) |
| Tinder Farm | 2 | basic_land; `produces` [G], `enters_tapped`, `sac_for_mana_amount` 2, `sac_for_mana_color` **"RW"** (new: a MULTI-LETTER pin = one mana of each letter) | `AddColorToPool` splits a multi-letter pin over its letters; `CreditFixedColorSac` credits -1 {G} (the replaced tap) +1 {R} +1 {W}; the subset colour widening and the human pre-tap faces take every letter. One-letter / empty pins unchanged | A: the crack is the Dwarven Ruins SacForMana plan action |
| Maze of Ith | 1 | custom, no params (a land with no mana ability, like a fetchland without the fetch) | none | none (ability omitted, see deferral D2) |
| Drop of Honey | 3 | custom enchantment; `upkeep_destroy_least_power_creature`, `sacrifice_when_no_creatures` (both new) | `PerformUpkeepDestroyLeastPower` (both upkeeps, after the Overlord sacrifice) over every creature, ours included, by CombatPowerOf, identical tied spawns folded, the death through OnCreatureDies (Emrakul's graveyard shuffle fires); `DropOfHoneyStateCheck` after the destroy, at the end of every resolution (EffectHandler::Resolve and apply_one's drains + its instant/sorcery tail), and at the untap step before spawns; deck stamp `GameState::deck_has_least_power_destroy` (+0 bytes) | A: a tie between DISTINCT creatures is the Reaper board click (`g_play_loyalty_chooser`) |
| Fall of the Titans | 3 | direct_damage; `damage` 0, `targeting` any, `surge_cost` "{X}{R}", `x_damage_max_targets` 2 (both new); keyword `Surge` (new inert tag) | SURGE: `EffectiveSpellCostImpl` takes the surge cost as the alternate base once `spells_cast_this_turn > 0`; `CastXPips` / `CastBaseCost` at every {X} cost site (enumerator, apply_one, executor CastSpellFromHand, SeqWalkFixedOrder, the order lower bound); the enumerator also emits surge-priced variants (`Action::surge_pending`) before any cast when another non-land card is in hand; `SubsetHasUnenabledSurge` keeps one only beside another hand cast ranked strictly earlier; Generic `CastOrderRank` 21 for a surge card. UP TO TWO: `IsXCountTargetSpell` / `XCountTargetCap` put a fixed-N X burn on the Crackle declared-count path (2HG's second head first; executor stack entry, rollout resolver, human target chooser with N as the ceiling, the viewer's `crackle` count sub) | A: X = plan variant (`chosen_x`, every X in human play); targets = the Crackle `target` decision, up to two |

Shared-code fix found on the way (human play only): main.cpp's Crackle target legal set read 2HG's second head
(`CRACKLE_OPP_FACE2`, -3) as a battlefield index (`s.battlefield[-3]`); it is now offered as "Opponent (second head)".

2c-bis (second main): none of the six is second-main relevant (surge is enabled by any earlier spell, not by combat;
no combat resource).

Unit tests: `test/unit/test_storage_lands.cpp` -- green storage burst + idle charge, Tinder Farm pin / crack / the
Helix line, Drop of Honey's upkeep order (spawns first, our Emrakul last, then the shuffle and the sacrifice), its
executor-vs-rollout lockstep, its empty-board sacrifice (both worlds) and the burn-kill check, surge cost semantics,
Fall alone at the printed cost, the Seething Song -> surge line (rollout and executor), and the 2HG second head.

### Stage 2b -- unit failures, X sizing, gates (2026-11-28, second Stage-2 agent)

- **Routing test failed (`Storage Lands routed to Generic`): a STALE OBJECT, not a routing bug.** The first build
  started compiling `DecisionProviders.cpp` (~6 min) before the routing edit was saved; the object finished later
  than the source mtime, so ninja kept it (`strings DecisionProviders.cpp.o | grep -c StorageLands` = 0). Touching
  the edited sources and rebuilding fixed it; the CLI probe now prints `provider=StorageLands`. Lesson: never edit
  a source while its TU is compiling.
- **Drop of Honey kills our Emrakul but the graveyard did not shuffle: a TEST defect.** The engine path is right
  (PerformUpkeepDestroyLeastPower -> OnCreatureDies -> FireGraveyardEntryTriggers, the same helper in both upkeeps);
  the trigger is gated on `GameState::deck_has_gy_shuffle`, which StampDeckTraits arms from Emrakul in a real game
  and a hand-built test state must arm by hand. The test now sets it, and the lockstep test gained an Emrakul-alone
  twin (executor upkeep vs rollout next-turn: both shuffle, both sacrifice Drop).
- **Seething Song -> surge Fall gave X = 4, not 2: X = 4 is CORRECT.** Three Mountains pay the Song's {2}{R}, which
  floats {R}x5; surge {X}{R} spends one on the pip and four on X. The enumerator reaches it because
  `HinataRitualNetBonus` credits a FIXED-burst ritual's net (5 - 3 = 2) with or without Hinata (only an untap
  ritual is Hinata-gated): max X = (3 + 2 - 1) / 1 = 4. Test expectation fixed; it now checks every offered X is
  paid and dealt.
- **X sizing with a ritual in hand (the handoff's "not credited" finding was wrong; the real hole was the
  reverse).** "Ritual, then the bigger X" WAS findable, both inside one plan and in a re-solve after the ritual
  resolved (the float is in AvailableManaPool). What was NOT findable: the payoff WITHOUT the ritual (or with only
  some of the rituals). The credit sizes X as if every ritual is cast, and Generic XCandidates offers the single
  max, so e.g. six Mountains + Song + Crackle offered only Song + Crackle X=2, never Crackle X=1 keeping the Song;
  Fall at its printed cost beside a Song likewise. Fixed in the shared enumerator (TurnSolver CollectActions,
  `LesserRitualCredits`): one more `emit_x` pass per lesser achievable credit (distinct subset sums of the in-hand
  rituals' nets, empty subset included), adding only new X values; the provider still restricts each pass. No
  ritual netting mana in hand -> no extra pass (byte-identical). Decks it can move: those holding an {X}
  DirectDamage spell AND a ritual -- **Hinata** (Crackle with Power + Irencrag Feat / Reality Spasm with Hinata)
  and **Storage Lands**. Galadriel runs Crackle without a ritual (unaffected). No other deck runs an {X}
  DirectDamage card (the pool's only two are Crackle and Fall). Not addressed (pre-existing, provider-owned): the
  Generic max-X prune still sizes X against the whole pool, so "ritual + another spell + a smaller X" is offered
  only when it happens to equal a ladder value (MTG_UNPRUNED's XSpell gate opens the full range).
- Gates: full unit run 4364/4364 pass; offline field audit rc 0 (hard fields match; the six cards' oracle
  divergence is the bracket notes); coverage 20/20 `full`, missing []; viewer audit `--no-sweep` rc 0;
  `provider_audit.py --check` rc 1 on the PRE-EXISTING Landfall / Selesnya_Lifegain RED FLAG (primary checkout
  gives the same rc 1); Storage Lands is "NOT AUDITED" there until its Stage 4 profile exists (routing pinned by
  the unit test + the probe). `audit_card_costs.py --throttle 1.0` rc 0: "744 compared, all match" (Drop of
  Honey / Fall of the Titans among them; the four lands are costless). Field snapshot: `--update` was run twice;
  both times Scryfall 429'd ~237 of 956 cards late in the run (the second time including Rushwood Grove, Hollow
  Trees, Tinder Farm), which keep their existing entries. All six deck cards were fetched by the FIRST run and are
  in the committed snapshot (e4306f55e); the offline diff compared all of them (hard fields match), and their
  mana_cost / types were also checked by hand against `logs/storage-lands/scryfall/`. Not refreshed: the ~237
  other (already-snapshotted) cards -- a refresh, not a new-card gap.

### Provider (Stage 4a)

`StorageLandsProvider : DeckProvider`, an EMPTY derivation (play-neutral). Before it the deck rode **Generic**
(probed with the pre-change binary: `provider=Generic`). Signature `storage_lands`, routed FIRST in
`DetectDecisionProvider`: Drop of Honey's two params OR Fall's `surge_cost` / `x_damage_max_targets` OR a
multi-letter sac pin (Tinder Farm) OR a GREEN storage land (Rushwood Grove / Hollow Trees) -- four cards, none of
them carried by any other deck (the red storage lands are shared with Dragonstorm / Worldfire and are not terms).
`Certificate()`: NotAssessed (what a proof must bound is in the class). Pinned in `test_pirates_provider.cpp`'s
routing table.

### PROVISIONAL deferrals (USER sign-off owed; taken provisionally, nothing blocks on them)

- **D1 -- storage "remove ANY NUMBER" is all-or-nothing (Rushwood Grove, Hollow Trees; also the existing Mercadian
  Bazaar / Dwarven Hold).** The engine's storage tap releases EVERY counter (ManaPayment.cpp: the per-spell partial
  burst was removed for executor/planner fidelity, docs/design/dragonstorm-plan-execution-fidelity-bug.md); the only
  way to bank counters is to leave the land untapped. "Burst 2 of 5 now, keep 3 for next turn" is NOT offered. For a
  deck built on storage lands this is a real line, not an inert one, and fixing it is shared-engine work that would
  move Dragonstorm / Worldfire play. NOTE: the existing Bazaar / Dwarven Hold bracket notes still describe a PARTIAL
  burst; they are stale (the code bursts all) -- not edited here, flagged for whoever owns those cards.
- **D2 -- Maze of Ith's ability omitted (sound fold).** It targets only an ATTACKING creature; the goldfish opponent
  never attacks, so every target is one of our attackers, and it prevents that creature's combat damage. Untapping
  buys nothing here (Emrakul has no tap ability; nothing attacks into it). Strictly dominated in this list.
- **D3 -- Drop of Honey's distinct-tie pick is a fixed rule, not a searched axis.** Opponent's creature first, then
  the newest. Unreachable in this pool (spawns are N/N, Emrakul is 15/15); a deck where it can fire must make it a
  searched pin first.
- **D4 -- Fall of the Titans' second target in a one-head game is face-only.** In 2HG the second head is modelled
  (2X to the team pool). In a one-head game the autonomous search does not offer hitting an opponent creature as
  the second target (goldfish creatures never block; it matters only through Drop of Honey's empty-board sacrifice).
  Human play can pick it (the Crackle target decision, up to two).
- **D5 -- surge "or a teammate":** no teammate exists in this simulator (2HG here = two opposing heads), so "you"
  is the whole condition. Inert.

## Stage 4 -- baseline profile (2026-11-28)

`analyze_deck.py --no-rebuild` -> `Storage Lands.profile.json` (card scores + static keep defaults; no keep table).
Cost diagnostic COST_NEUTRAL; discard analysis STATUS_QUO_OK (400 d3 evidence games). `min_playable` stays 0 --
the skill's "multi-colour decks need >= 1" note is stale (every shipped deck, siblings included, ships 0) and the keep
policy is the USER's.

Timing probe (128 games, seed 77001, 32 threads, Release): d5 b20 avg 6.85 t, 15/128 unwon, wall 41 s -- the whole
wall is ONE game (gi=7, seed 77008, 41.0 s, 1.74M units at budget 20: a Stage 5 item); d3 b10 avg 6.88 t, 22 s.

## Stage 4-bis / 5j -- regression-suite membership (2026-11-28)

Key `storagelands` (+ `storagelands2hg`), all three tiers, pre-keep-table ENTRY set copied from Worldfire / Elves:
smoke d0 1000, d3 10 b10, d5 40 b20, 2hg d5 20 b20; regression d0 1000, d3 15 b10, d5 2x60 b20, 2hg d5 30 b20, backstop
d3+d5 30061 x1 b0; overnight d0 4x2000, d3 25 b10, d5 4x300 b20, backstop d3+d5 30301 x1 b0.

Backstop screen (28 blocks 30001..30541 step 20, 3 games, d3+d5, b0, abandon 2M units, 32 workers): budget-0 play is
DEGENERATE here -- 130 of 168 games over 5 s, 46 abandoned at the cap. Only 30061 and 30301 have a gi0 under 5 s at
both depths (Worldfire / Maze's End precedent: one-game rows).

## Stage 5 -- verification (2026-11-28)

- **Smoke (full tier)**: only Hinata moved (the X-burn ritual-subset completeness fix). Searched: d3 gi22 and d5 gi84
  same score, play differs. d0 (greedy, lighter bar): gi494 T6 -> loss (greedy now takes a non-ritual X=1 Crackle a turn
  early), gi130 reorder same T7, aggregate 6.7400 -> 6.7380. Accepted 9c2121a55 (other sessions' notes restored).
- **Cost gate**: PASS, 3643 ms/game (worst searched case storagelands_regression_d5_b20) = 0.65x Hinata.
- **5c slow game** (seed 77008 gi7, 1.74M units, deterministic): a mull-to-5 hand (Maze, Emrakul, Needle, Lotus
  Bloom, Exploration) that banks storage counters and hard-casts Emrakul for 15 on T7 (win in the extra turn). A
  legitimate line; the cost is the per-turn tap/bank branching over storage lands, already priced by the cost gate.
- **5c unwon games at d5**: gi10 (77011) and gi25 (77026) stay unwon at b200 (10x). gi10 read: mull to 6, drew three
  Maze of Ith (no mana here) and two Crackles; X=1 T4 + X=2 T8 leaves the opponent at 5. Not starvation -- a flood draw.

## 5c2 -- horizon-honest tie-break (2026-11-29)

`leaf_tiebreak_check.py` (12000 paired games at play settings, one pooled batch, post-fix binary): net -1596 turns
(half A -763, half B -833), 1461 better / 291 worse, binding 14.6%. VERDICT: keep the default (ON). Storage Lands banks
counters for a burst payoff, the archetype this lever is known to misprice, but the metric says it helps here.

## 5h -- viewer decision surface (2026-11-29)

`audit_viewer_decisions.py` (sweep seeds 50501, 18 games + targeted escalation): no HARD MISS, no SELF-GUARD failure.
- First run reported Tinder Farm / Lotus Bloom `sac_for_mana_amount` as a board-activation HARD MISS. That was the
  audit, not the viewer: self-sac mana sources carry no `activate` chip BY USER RULING 2026-09-04 ("You can just
  sacrifice it when we need to"; src/main.cpp `self_sac_mana`), and the deck has no other activation to mask it.
  The audit now mirrors main.cpp's predicate (`_board_activation_exempt`).
- Burgeoning `dig`: VERIFIED by the targeted search (gi 11).
- Emrakul `legend_keep`: UNVERIFIED (two copies never on the battlefield together). The type is the generic legend
  rule chooser (DECISIONS.md, every legend since Boars I5b), with unit coverage in test_boars_i5b / bloodsun_step7 /
  sea_sin_dies / shadowborn_int9; Emrakul carries no param of its own. Disclosed in 6a.

## 5i -- discard bucket policy (DRAFT, reported to the USER; not implemented until approved)

Evidence (Stage 4, 400 d3 games): 12 cleanup sheds (0.03/game, all at hand 8); status quo optimal 11/12, mean regret
0.083 -- a tiny surface. Proposed buckets (quota-first, board netted, one index returned, via
CleanupDiscardRankingWithOrder; flag `MTG_STORAGELANDS_BUCKET_DISCARD` default on after approval):
1. **Payoffs** (quota 2): Crackle with Power > Fall of the Titans > Emrakul. Emrakul is distance-ranked: kept only
   while board + hand mana (storage counters included) can reach 15 within two turns; a second Emrakul is overflow.
2. **Accelerants** (quota 2): Seething Song, Irencrag Feat, Lotus Bloom (a Bloom in hand at cleanup is rare --
   suspend is free).
3. **Lands, net of board**: keep the land drops still owed (2, +1 per Exploration/Burgeoning on board). Rank:
   storage lands (Dwarven Hold, Sandstone Needle, Mercadian Bazaar, Rushwood Grove, Hollow Trees -- the earlier one
   lands, the more it banks) > Gemstone Mine > Tinder Farm > Stomping Ground > Hickory Woodlot > Forest > Maze of Ith
   (makes no mana here: the first land shed).
4. **Engines**: Exploration / Burgeoning kept while at least 2 lands sit in hand, else overflow.
5. **Drop of Honey**: the first spell shed (it only kills opponent spawns, which Emrakul's annihilator also clears,
   and can kill our own Emrakul).
Overflow shed order: Maze of Ith, Drop of Honey, extra Emrakul, surplus basics, idle engines, then the lowest of the
rest.

## Claude-play sweep

commit: baff22d12 (wip/storage-lands HEAD at sweep launch); driver: Claude (6 Opus agents, 3 games each);
seeds: 50501 (`--seed 50501+g --game-index g`); games: 18 (g = 0..17, disjoint from the suite); notes
`logs/storage-lands/sweep/agent0..5.md`. Runs passed `--storage-hold-prompt --firebreathe-prompt` (as the viewer does;
without them no `storage_hold` decision is asked -- expected).

| g | ai | claude | note |
|---|---|---|---|
| 0 | 6 | 6 | flag F2 |
| 1 | 6 | 6 | |
| 2 | 6 | 5 | budget miss (d5 b1000 finds T5) |
| 3 | 6 | 6 | cosmetic drop-reason text |
| 4 | 7 | 6 | budget miss (b100/b500 find T6); F3 makes it expensive |
| 5 | 8 | 7 | horizon miss (d7 b2000 finds T7); flag F4 |
| 6 | 7 | 6 | flag F3 -- T6 kill unfindable at ANY budget |
| 7 | 6 | 5 | budget miss (b0 finds T5); flag F1 |
| 8 | 6 | 5 | budget miss (b0 finds T5) |
| 9 | 5 | 5 | |
| 10 | 6 | 6 | |
| 11 | -- | -- | no damage source drawn by T8 (neither can win) |
| 12 | 6 | 6 | |
| 13 | 6 | 6 | |
| 14 | 7 | 7 | flag F3 (Fall X=23 offered, 25 payable) |
| 15 | 6 | 6 | flag F2 |
| 16 | 5 | 5 | |
| 17 | 5 | 5 | flag F1 |

Real flags (all sent to one fix agent, 2026-11-29):
- **F1** Irencrag Feat cap: after the cap is spent casts are still offered (only Dragonstorm's provider refused); plans
  listing Irencrag before two more casts are offered and execute in the listed order, silently losing a spell. The
  executor never casts illegally. Rules-legality gap, all decks with `max_casts_after` (Hinata).
- **F2** Emrakul's protection from colored spells not modelled: Fall / Crackle target frames offer Emrakul (human play
  only; autonomous play is face-only).
- **F3** X sizing ignores sac-for-mana lands (Tinder Farm): the single-X ladder's top X is one-per-crack short; a kill
  needing the crack mana is unfindable at any budget (COMPLETENESS).
- **F4** payer bursts Hollow Trees (3 counters) for a 2-{G} cost instead of Hickory Woodlot's exact GG.

Dismissed: lone surge-priced Fall (a Lotus Bloom cast off suspend that upkeep makes surge live); self not offered as a
Crackle target (dominated; cosmetic inconsistency with Fall). Cosmetic: drop-reason text shows X pips twice; Tinder
label "{RW}x2"; autonomous `--log-dir` JSON never records SUSPEND and has no exile zone (logging gap only).

5h observation: decision types seen -- mulligan, bottom, main_phase (pass offered at every root), storage_hold,
target (Crackle up to X targets; Fall up to two), land_entry (Stomping Ground), dig (Burgeoning). Auto-resolved:
Lotus Bloom's sacrifice colour (existing viewer TODO in its cards.json note) and Lotus Bloom's "may cast" off suspend
(declining never helps). No HARD MISS observed.

Fixes (2026-11-29, fix agent; each defect reproduced on the pre-fix binary and gone on the new one):
- F1 -> `10e620349` (spent cap offers no cast; a listed/searched order that casts past the cap is never offered) and
  `e9dafd4aa` (a 2nd Irencrag Feat has the 1st's cast rank, so the subset gates never counted it "after"; census find).
- F2 -> `ed9239ceb` Emrakul protection from colored spells (CR 702.16b) in target enumeration. Not modelled: colored
  Aura/pump targeting it and non-targeting colored prevention (no deck holding Emrakul reaches either).
- F3 -> `a3adfd8c4` X sizing credits every subset of sac-for-mana cracks (g6 T6: Crackle X=4 + Tinder crack now offered,
  wins T6 played out; g14: Fall X=25 offered). Autonomous re-verify of g6 (`--seed 50507 --game-index 6`, d5): b1000
  wins T6 (was unfindable at any budget), b20 still T7 -- a budget miss now, not a completeness hole.
- F4 -> `0a2fdf958` whole-turn prepay holds charged storage lands first (`MTG_PREPAY_STORAGE_HOLD`, default ON; g5:
  Woodlot pays, Hollow Trees keeps 3 counters).
Census (pooled, seed 77001; d0 400 / d3 30 / play 40 games per deck): Storage Lands d0 8.465->8.445, d3 6.767->6.567,
play 6.80->6.525 (12 faster, 1 slower: gi20 7->8, recovers at d8 b0 T7); Worldfire / Hinata single-game moves;
Dragonstorm identical. Unit 4370/4370.
Residual (not a play defect): the search still applies some plans whose cast the cap then refuses (census: Dragonstorm
251, Worldfire 32, Hinata 16) -- wasted search only, both search and executor refuse; plan built on a different state
than it is applied to (staged/continuation path suspected). Recorded, not chased.

flags: 0 unresolved (F1-F4 fixed; tier GT re-accept pending)

## Approved deferrals

(none yet)

## LIVE STATUS / RESUME (2026-11-29, after the sweep fixes)

Done: sweep fixes F1-F4 committed (10e620349, a3adfd8c4, ed9239ceb, 0a2fdf958, e9dafd4aa; unit 4370/4370); smoke +
regression GT re-accepted 0bf396108 (searched 0 slower / 32 faster); overnight --deck=storagelands accepted 7f7b6bf97
(11 new keys; Hinata/Worldfire/Dragonstorm/Extra Turns overnight GT left to the periodic overnight run); g6 T6 kill
re-verified autonomously (b1000); harness h_avg fix c43ddb247.

Running: leaf_tiebreak_check.py (heavy lock; log build/scratch/storage-lands/tiebreak.log); 5h audit_viewer_decisions.py
(lane; build/scratch/storage-lands/viewer_audit.log).

Next: verify_deck.py --write-ledger; push_queue join -> rebase -> rebuild+unit+smoke under hold -> land (byte-compare the
primary's untracked decks/Storage Lands/Storage Lands.cod first); CI watch; Stage 6 report.

Open USER questions (surfaced, not blocking): D1 storage all-or-nothing burst (partial burst = shared engine work,
moves Dragonstorm/Worldfire); D2-D5 sign-off; stale Bazaar/Hold bracket notes claiming a partial burst; 5i discard
bucket policy approval (draft above).
