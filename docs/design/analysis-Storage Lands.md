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

**USER rulings 2026-11-29 (verbatim):**
- D1: "For Storage-land bursting, it might be nice to allow partial bursting just for wasted mana and only 1 storage
  land. We should optimize which storage lands get tapped if we haven't already, because we want to tap the ones that
  waste the least charging. i.e. If we have one with 1 counter and don't need just that counter, we should charge that
  one. On the flip side, if we don't need 4 mana then we should try to hold the one with 4 counters." -> being built
  (agent, `wip/storage-lands-burst`, brief logs/storage-lands/burst-brief.md).
- D2-D5: "That mostly seems good. The targets for Fall of the Titans don't need to be restricted except by heuristic
  prunes. Realistically we always go face with it and can hit either the other player (in 2HG) or an opponent creature
  otherwise." -> D2, D3, D5 APPROVED; D4 REVISED: engine enumerates every legal target set, the provider prunes
  (same agent).
- Stale Bazaar / Dwarven Hold notes: "Well I guess we will be adding partial bursting in some form, so maybe we can
  leave or just tweak it?" -> tweaked to the new model by the same agent.
- 5i discard draft: shown to the USER 2026-11-29 (Sandstone Needle moved out of the storage group -- it is a
  depletion land). USER: "For the discard heuristic we should probably drop bloom if it is later. The deck wants a
  number of lands so we should keep at least enough for next turn, but probably more if space allows. I would say that
  keeping only one payoff is a good idea if we are lacking in space." and "Actually Storage Lands have a similar rule.
  If it is late and we are nearing the win, they should be dropped before other lands." / "They are good early and not
  so strong late." -> APPROVED AS AMENDED; being built (agent, `wip/storage-lands-policy`, brief
  logs/storage-lands/policy-brief.md).
- D3 / Drop of Honey: "Drop of Honey is almost prunable in this deck, but perhaps not quite when it comes to Emrakul
  locking the opponent. That said, it is kind of dicey even in that case. We can play around with it and perhaps make
  some rare rules where we would play it. Maybe when the opponent only has a small number of creatures, we aren't spend
  the mana for anything else and it is relatively early. (so that we wouldn't risk killing Emrakul)" -> same agent:
  default = budget-staged ORDER (Drop outside the conditions admitted last; inert at unlimited budget), hard prune
  behind a flag for the A/B. USER answer (2026-11-29): "I would probably hard prune it if it doesn't match the
  situation I outlined. In goldfishing the opponent's creatures don't do much, so they only matter if they can be wiped
  out quickly before Emrakul lands." -> the HARD PRUNE ships as the default (USER-sanctioned lossy provider prune).
- Drop of Honey thresholds (2026-12-05), on "switch to _LOOSE (3 opposing creatures / cleared by turn 6)?": "Alright
  that seems fine if it measures well." -> held-out A/B (seeds 85001/86001, build/scratch/sl_loose_ho) decides; the
  default flips to LOOSE if it is net <= 0 there.
  RESULT (2026-12-05, binary df71fc451, paired LOOSE - shipped, no-win = 9): d5 b20 250+250 games -1/+1 (net 0);
  2HG 100+100 +1/-1 (net 0); d3 b10 150+150 +2/0 (s85001 gi84 6->7, gi88 4->5); d0 2000+2000 +11/+11 (7-11 slower
  vs 2-4 faster per set; NB the two d0 sets overlap on 1000 games, seed+gi). Net > 0, so it did not measure well: the
  USER's 2 / turn 5 stands, and the LOOSE and STRICT arms are DELETED (Delete, don't lever).
- Drop of Honey payer (2026-12-05), on "only an idle renewable {G} source, or any source (_ANYSRC)?": "I would not
  waste storage land mana on it in most cases. But yes, a land that we can afford to tap." -> the shipped idle
  renewable {G} rule CONFIRMED; _ANYSRC deleted.
- Discard (2026-12-05), after seeing the full rule: "Tinder Farm should be prioritized over 1-mana lands unless we don't
  have enough land drops my the penultimate turn. The reason is because it produces more mana in a burst. Your rules
  for discard otherwise look reasonable. Also note that Burgeoning should go before Exploration." -> Tinder Farm ranks
  right after Sandstone Needle; AGENT READING of the exception (told to the USER): it enters tapped, so when it is late
  and the hand holds no land beyond next turn's drops it could only be the final-turn drop, and it falls after the last
  mana land. Burgeoning is kept before Exploration (Exploration shed first, kept or idle). Readings (a)-(c) accepted;
  the USER notes "late is partially determined by board state" (open: which board signals).
- Fix A and "late" (2026-12-05): "Sure, let's delete Fix A. Late from board state should primarily imply total mana
  availability vs required to cast our Crackle/Emrakul. If we have a number of turns to go it might be worth keeping
  things that take more time to develop." -> Fix A deleted (flags, ranker hook, test). "Late" is now TurnsToPayoff: the
  turns after next until the projected mana (board bursts, battery growth, land drops from hand, ritual nets, arriving
  Blooms) reaches the cheapest payoff kill (Emrakul 15; Crackle 3X+2 at the killing X). Per card: a Lotus Bloom is kept
  while >= 3 turns to go, a storage land keeps its early rank while >= 3, Tinder Farm drops only when the payoff is
  castable next turn. The turn-number predicate and its _LATE5 arm are deleted.
- Worldfire storage amount (2026-12-05): "For Worldfire I would be tempted to just prune that, but keeping extra counters
  is better than using all of them on a turn where we cannot go off." -> WorldfireProvider::StorageActivationAmount:
  All when this turn's mana ceiling (the Rift Bolt suspend gate's over-count) reaches Worldfire's nine, PlanExact
  otherwise.

- **D1 -- storage "remove ANY NUMBER": RESOLVED by the USER 2026-11-29** (*"allow partial bursting just for wasted
  mana and only 1 storage land ... tap the ones that waste the least charging"*). Built on wip/storage-lands-burst
  (`MTG_STORAGE_PARTIAL_BURST`, default ON): a storage tap still credits and floats every counter (planner, executor,
  payability bounds and X ladders unchanged -- the fidelity defect of the old per-spell cut cannot recur); at the mana
  boundary that empties the pool (CrossManaBoundary + the draw-step empties, both worlds) the unspent float of a
  storage land's colour, up to what it burst this phase, goes back onto ONE storage land, unless the library moved this
  phase (no clairvoyance). Selection: see the USER's selection order below (both charge modes forgo exactly one counter per turn
  tapped for mana under the engine's end-of-turn charge model). Bazaar / Hold / Grove / Hollow Trees notes rewritten.
  **SELECTION ORDER -- USER ruling 2026-11-29 ~08:00 UTC** (settles the 4 / 2 / 1 fork; supersedes "least banked
  spent"), VERBATIM: *"Hmm... Good point. I guess it is correct to keep as many as well can storing for the turn. In
  that situation you mentioned tapping the 4 leaves us with 1, 3, 2 for next turn vs 5 0 0 by tapping both. Hence
  tapping fewer storage lands is preferable. However, if we had 4, 3, 2, 1 I would tap the 3 because you want to tap
  as few as possible on a subsequent turn. That means that having a 5-mana producing land would be preferable. So, the
  top priority is required colours, followed by tapping as few as possible, followed by retaining higher storage
  counter count."* Read as: (1) colour-exact payments only; (2) FEWEST storage lands tapped; (3) most counters retained
  into next turn (after the refund and the untapped lands' charges), ties to the CONCENTRATED next-turn vector (counts
  sorted descending, lexicographically larger wins); (4) fewer counters removed. {4,2,1} need 3 -> the 4 alone (1,3,2
  next turn); {4,3,2,1} need 3 -> the 3 (5,0,3,2). Both payers (prepay STORAGE_FIT rungs, per-cast StorageFitAfter)
  score through ONE struct, `StorageSelectKey` (SpellEffects.h); both examples are unit tests.
- **D2 -- Maze of Ith's ability omitted (sound fold).** It targets only an ATTACKING creature; the goldfish opponent
  never attacks, so every target is one of our attackers, and it prevents that creature's combat damage. Untapping
  buys nothing here (Emrakul has no tap ability; nothing attacks into it). Strictly dominated in this list.
- **D3 -- Drop of Honey's distinct-tie pick is a fixed rule, not a searched axis.** Opponent's creature first, then
  the newest. Unreachable in this pool (spawns are N/N, Emrakul is 15/15); a deck where it can fire must make it a
  searched pin first.
- **D4 -- Fall of the Titans' targets: RESOLVED by the USER 2026-11-29** (*"don't need to be restricted except by
  heuristic prunes. Realistically we always go face with it and can hit either the other player (in 2HG) or an opponent
  creature otherwise."*). The engine enumerates every legal set of up to two targets (XBurnTargetSets: opponent, 2HG
  second head, self, every targetable creature / planeswalker; Emrakul excluded by protection) as a fixed-burn pin;
  StorageLandsProvider::PruneXBurnTargetSets keeps face + second head (2HG) or face / face + one opponent creature
  (one head). `MTG_XBURN_TARGET_SETS` (default ON). Human play keeps the count picker + chooser (any targets).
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

Round 2 (confirmation sweep, 2026-11-29): commit 31cc462b9 (post-fix); seeds 50601 (`--seed 50601+g --game-index g`);
games 9 (3 Opus agents); notes `logs/storage-lands/sweep2/agent0..2.md`.

| g | ai | claude | note |
|---|---|---|---|
| 0 | 6 | 5 | budget miss (b1000 / b0 find T5) |
| 1 | 5 | 6 | Claude misplay (spent Fall X=1); flag B |
| 2 | 6 | 5 | budget miss (b200 / b1000 / b0 find T5) |
| 3 | 4 | 4 | flag A |
| 4 | 6 | 6 | |
| 5 | 6 | 6 | |
| 6 | 7 | 8 | search's T7 rides known shuffle clairvoyance (Emrakul reshuffle) |
| 7 | -- | -- | no damage spell by T8 (neither wins); flag B |
| 8 | 5 | 5 | |

F1-F4 all held in every game (cap, Emrakul never a target, top X = true payable max incl. surge and Tinder crack,
storage held on exact-pay lines).
- **A** (g3, pre-existing on the pre-fix binary too): the root menu holds no plan with BOTH Irencrag Feat and Crackle
  when Irencrag is funded by Seething Song's red (Song, Song, Irencrag, Crackle X=3 payable, top offered X=2); the
  line is reachable by a re-solve after the Songs. Sibling (g8): Crackle X=1 -> Irencrag -> Crackle X=3.
- **B** (g1, g7): when the bill exceeds non-storage capacity, the payer's fallback solve bursts storage lands (and then
  sacs Lotus Bloom) while basics sit untapped -- mana floats, counters are lost; an exact payment existed. Identical
  with `MTG_PREPAY_STORAGE_HOLD=0`, so not the F4 rung. Rules-legal, dominated.
Cosmetic/doc: storage_hold reply's JSON note says "reply 1" via --choices but the answer goes on --storage-hold
(claude-play.md documents only the firebreathe side channel); Crackle target frame caps max_targets at the non-self
target count (only dominated self-including combinations lost).

Round-2 fixes (fix agent, brief `logs/storage-lands/fix2-brief.md`, handoff `logs/storage-lands/fix2-handoff.md`):
- A -> `2155f6bd7`: both subset walks' Irencrag follower count (TurnSolver Solve's consider + EnumeratePlans) used
  `RestrictorCastsOf()`, which counts every non-suspend action, so the Tinder Farm crack (SacForMana, ranked after the
  Feat) read as "the one spell after Irencrag" and {Song, Irencrag, Crackle, crack} was refused. Engine counting defect,
  not the max-X prune (same on MTG_UNPRUNED=1). Now `SpellCastsOf()` (a mana ability is not casting a spell). g3 T3
  root offers "Song, Song, Irencrag, Crackle X=3 + crack" (15 face); g8 T5 gains "Irencrag, Crackle X=4 + crack".
  The g8 sibling "Crackle X=1 -> Irencrag -> Crackle X=3" stays unrepresentable (both Crackles rank after the Feat)
  and is dominated (one bigger Crackle after the Feat: same damage, less mana).
- B -> `405ceec1a`: (1) whole-turn prepay `MTG_PREPAY_STORAGE_FIT` (default ON): after the all-storage hold fails,
  release storage lands a SUBSET at a time, fewest counters first (holds only; original rungs + unrestricted solve
  follow). (2) per-cast payer `MTG_PAY_STORAGE_FIT` (default ON, `StorageFitAfter`): after an outermost payment that
  burst storage and floated, re-pay on scratch with each subset (<= 6 banked sources) held; keep the least banked
  mana spent net of float the rest of the line takes, only if total mana / life / energy do not drop and the line
  stays payable. g7 Drop+Emrakul 2 -> 7 counters left, nothing floats; Emrakul alone 5 -> 8; g1 plan 19 {R}{R}
  floats -> exact; plan 31 {R} -> exact. Mana payment = standing greedy exemption; every candidate is a legal payment
  of the same bill (CR 601.2g-h, the player's choice of sources).
Unit 4374/4374. Census (pooled, seed 78001; d0 1000 / d3 150 / play 200 per deck; base 31cc462b9 vs 405ceec1a; avg
over wins): Storage Lands d0 7.1696 -> 7.1549 (16 faster / 5 slower, wins 289 -> 297), d3 6.3688 -> 6.3121 (7 / 1),
play 6.3280 -> 6.2688 (10 / 0); Hinata, Worldfire identical; Dragonstorm d0 one game (wins 976 -> 977), searched
identical. Slower searched: storagelands d3 gi69 6 -> 7 (reproduces single-game at d3 b10) -- RECOVERS at d8 b0 (T6 on both binaries): budget miss, not a lost line.
GT after the round-2 fixes: smoke + regression accepted 150144a4d (searched: smoke 1 slower = storagelands2hg gi11
6->7 churn at 4x / 0 faster; regression 1 slower = storagelands gi42 6->7, persists to 16x, T6 at d8 b0 and d5 b0 / 6
faster); overnight --deck=storagelands accepted 71ded9234 (9 slower: 8 churn, d5_s5005 gi113 6->8 T6 at d8 b0 / 39
faster; every d0 row faster). Other sessions' header notes restored; check_gt_logs clean.


flags: 0 unresolved (A `2155f6bd7`, B `405ceec1a`)

## Approved deferrals

(none yet)

## LIVE STATUS / RESUME (2026-11-29 ~07:30 UTC, orchestrator checkpoint before 4th compaction)

Done: round-1 F1-F4 + round-2 A/B (2155f6bd7, 405ceec1a); tiers accepted (smoke+reg, overnight storagelands);
verify_deck PASS; USER rulings recorded (D1-D5, 5i discard, Drop of Honey hard prune). Rebased onto
origin/phase-1-2-deck-analyzer at 07:05 (clean, 32 commits; refs check OK, check_gt_logs clean).

IN FLIGHT -- I HOLD THE PUSH-QUEUE LEASE (head since 07:04): `push_queue.py hold -- bash
build/scratch/storage-lands/landval.sh` (build + mtg-test + smoke + check_gt_logs; logs landbuild/landunit/landsmoke.log
in build/scratch/storage-lands/). Its build waited on heavy.lock behind the agents' jobs. On finish: if smoke
passes -> `push_queue.py land`; gh run watch --interval 60 (bg). If smoke shows diffs (upstream Blood Sun play +
ours), classify (d8 b0 per slower searched game) and accept smoke with a one-line note (back up GT, restore
dropped notes, check_gt_logs) -- or `requeue` if it won't fit the 1-2 h lease. Then the viewer: copy the primary's
CRLF `decks/Storage Lands/Storage Lands.cod` to logs/storage-lands/orig-Storage-Lands.cod, move it aside,
fast-forward the primary (`git -C /workspaces/MagicDeckTester pull --rebase`), rebuild it, restart the viewer only if
needed (commit refs first; MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups). TELL THE USER the
deck is playable in the viewer (they asked).

Agents (each its own worktree from d2409c02f/29561f695; NEVER rebuild in their worktrees):
- budget misses: .claude/worktrees/sl-budget, wip/storage-lands-budget, brief logs/storage-lands/budget-brief.md
  (handoff -> budget-handoff.md).
- partial burst + Fall targets (2nd agent, from burst-handoff.md): .claude/worktrees/sl-burst,
  wip/storage-lands-burst (0a02001fe Task 1, 892e93188 WIP Task 2; unbuilt yet); handoff2 -> burst-handoff2.md.
- provider policy (discard buckets + Drop of Honey hard prune): .claude/worktrees/sl-policy,
  wip/storage-lands-policy, brief policy-brief.md (+ SendMessage'd USER hard-prune ruling); handoff -> policy-handoff.md.
On each report: review commits, rebase onto the landed branch, then pooled smoke+regression, classify, accept, next
landing batch (one join for all three if timing allows). Then the mulligan profile, then the value leaf (serial,
alone on the box).

OPEN USER QUESTION: burst selection fork -- 4/2/1 counters, need 3: agent taps the 4 alone (keeps 1 after the
refund; 6 counters into next turn) vs the USER's literal "hold the one with 4" (tap 2+1; 5 counters). Default = the
agent's (least waste); flip is one scoring spot.

Open USER questions (surfaced, not blocking): D1 storage all-or-nothing burst (partial burst = shared engine work,
moves Dragonstorm/Worldfire); D2-D5 sign-off; stale Bazaar/Hold bracket notes claiming a partial burst; 5i discard
bucket policy approval (draft above).

## RESUME 2026-12-04 -- partial burst + selection + Fall targets (branch wip/storage-lands-burst-resume)

Cherry-picked onto origin 86685e82e: 9144d435a (partial burst + least-waste selection, D1), 0f35bd7f1 (Fall of the
Titans target sets, D4; ledger conflict resolved keeping origin's USER-ruling block and the branch's resolved D1),
e1ede5085 (USER selection order, StorageSelectKey). First compile since 0a02001fe.

- **Build fix (70d0f3321).** On this base `sizeof(Permanent)` grew 336 -> 344 (oil_counters / time_counters had taken
  the pad bytes the paused branch used). `storage_phase_base` (int16) stays in the hole after oil_counters; the
  phase's library-size record moved to `GameState::storage_base_lib` (one byte in the hole after
  deck_spell_major_color; it was identical on every permanent anyway). Sizes unchanged (336 / 1800).
- **Unit.** All partial-burst tests pass, including BOTH USER selection examples in both payers: {4,2,1} need 3 ->
  the 4 alone (next turn 1,3,2), and {4,3,2,1} need 3 -> the 3 (per-cast payer AND whole-turn prepay, rollout ==
  executor). The pre-D4 2HG Fall test expected the declared-count model (`crackle_targets == 1`); updated to the pin
  model (face + second head, 2X).
- **SEARCHED vs HEURISTIC verdict.** (1) The burst AMOUNT is not a choice the engine makes: a storage tap still floats
  every counter, and at the mana boundary the unspent float of that colour goes back on ONE storage land (USER: "only
  1 storage land"), gated on the library not having moved. That is a sound dominance fold (the same mana is spent this
  phase; counters that would be lost are kept), identical in both worlds -- no in-window greedy. (2) WHICH storage lands
  pay is decided by the MANA PAYER (StorageFitAfter per cast, BatchPrepayMainCasts' subset rungs), ordered by the
  USER's StorageSelectKey -- the standing mana-payment exemption, not a search-window pick; the search still branches on
  whether a storage land is spent at all (plan choice; the payer holds storage whenever the bill is payable without).
  (3) Fall's target set: engine enumerates, StorageLandsProvider prunes (provider ORDER/PRUNE) -- but see the defect.
- **DEFECT (open): Fall of the Titans' target sets do not reach the plan list.** `EnumerateMainPlans` /
  `EnumerateMainPlansExhaustive` return ONE target set per X (the first / most damaging: face in one head, face +
  second head in 2HG), even with MTG_UNPRUNED=1 and with the Generic provider -- so the USER's "face + an opponent
  creature" line (D4) is not findable. CollectActions' expansion runs (the surviving pin carries crackle_targets -1),
  so a later candidate/plan fold drops the other sets; not located yet. Test "fall of the titans: face + an opponent
  creature, rollout and executor agree" FAILS on it (left failing on purpose).

- **Unit (full suite, rebuilt at 1062f1362's tree).** 4574 / 4575 pass; the one failure is the Fall face+creature test
  above.
- **Census 2026-12-04 (d5 b20 + d3 + d0 rows of storagelands / dragonstorm / worldfire, one pooled batch per arm, 2
  threads each, base = origin 86685e82e, new = 70d0f3321; scratch build/scratch/sl-burst/).** Searched rows:
  storagelands smoke d5 6.2250 -> 6.2250 (1 faster, 1 slower), regression d5 s2002 6.6333 -> 6.6333, s3003 6.5500 ->
  6.5333, 2HG smoke 5.6000 -> 5.6000, 2HG regression 5.9333 -> 5.9000, smoke d3 5.7000 -> 5.8000 (gi 1 6 -> 7),
  regression d3 6.5333 -> 6.5333; s30061 rows unchanged. Dragonstorm and Worldfire (both run storage lands) move
  per-game digests on several rows with EVERY searched average unchanged; d0 rows +-0.001. Slower searched games, both
  at --depth 8 --budget-ms 0: seed 1002 gi 1 (smoke d5 AND d3) base 6 / new 6; seed 3008 gi 5 (regression d5 s3003)
  base 5 / new 5 -- both recover. d0 (greedy playout, not searched): storagelands regression d0 gi 850 turns a T7 win
  into a loss -- the refund correctly keeps one Mercadian Bazaar counter, and the depth-0 playout then casts Crackle
  X=1 on T6 (opp 7 -> 2) instead of X=2 on T7; the d0 row's aggregate still improves (8.4850 -> 8.4840).

- **FIXED b525d1e66: Fall of the Titans' target sets.** The collapse was the plan SIGNATURE (both builders: the
  `kSigM` writer and the per-card string key), which named the cast without its target set, so the autonomous dedup
  kept the first-enumerated set per X. `#XB<pin>` now keys every XBurnPinnable cast. The face + opponent-creature test
  passes; two {X}-burn tests that assumed every Fall plan hits the face now expect `face hits x X`.
- **b525d1e66 also folded the partial-burst record into the sim / dedup / plan-cache keys -- SUPERSEDED: the refund
  is being deleted (USER D1 re-ruling below), and the record and those folds go with it.**

### USER D1 RE-RULING 2026-12-04 (verbatim) -- the boundary refund is OUT

> "Unspent storage mana: that is kind of weird and not how it works in real games. You need to choose the amount and
> that should just be based on what you need to cast. In this deck that is easy to do as part of one plan."

> "In Dragonstorm you would just bring out all of it assuming that you either win or need a lot of mana."

> "I'm particularly thinking about apex of power for dragonstorm. I guess we could hold it if we are just casting
> dragonstorm itself, though in that case I would probably just hold back a ritual instead. Actually I guess you
> wouldn't for the storm, so that is a consideration, but just using all of the storage mana is fine for dragonstorm.
> The spell almost always wins and apex always uses a lot of extra mana."

Coordinator's brief from these: delete the refund path completely (no default-off lever); a storage activation removes
EXACTLY the counters the plan's casts need (the plan's payment knows the phase's total); the selection order (required
colours > fewest storage lands > most counters kept) still picks WHICH lands. The amount is a per-deck PROVIDER hook
with an explicit default: Storage Lands = exact amount; Dragonstorm = burst all. Worldfire (3 Mercadian Bazaar + 4
Saprazzan Skerry): burst-all if its combo behaves like Dragonstorm's, else burst-all as default flagged for the USER.
STATUS (2026-12-04, third agent): BUILT -- see "D1 exact amount" below.

### D1 exact amount (2026-12-04) -- the refund deleted, the amount is a per-deck provider rule

- **Deleted, no lever left:** `MTG_STORAGE_PARTIAL_BURST` / `StoragePartialBurstOn`, `StorageRefundWastedFloat`,
  `StorageRebase` (CrossManaBoundary, GameEngine::DrawStep, the rollout's draw-step empty), `StorageKeyBurst`,
  `Permanent::storage_phase_base`, `GameState::storage_base_lib`, their sim / dedup / plan-cache key folds
  (BuildSimKeyBase x2, FoldPhysicalCards), the Dominance.h size notes, the refund unit tests. Also the backtracker's
  `MTG_STORAGE_BACKTRACK_FULL_BURST=0` per-spell partial (the defect class the full burst fixed; the amount is now the
  provider rule below).
- **The hook:** `DecisionProvider::StorageActivationAmount(state)` -> `StorageAmount::{All, PlanExact}`; explicit default
  `All` (every counter, the engine's behaviour before). StorageLandsProvider -> `PlanExact`; DragonstormProvider ->
  `All` (USER quotes in the code); WorldfireProvider -> `All` (agent default, USER question below).
- **PlanExact's amount (StorageTrimToBill, ManaPayment.cpp):** the payment that activates a storage land settles the
  amount once it has paid -- the floating units of the land's colour that neither this payment nor the rest of the
  applying line (the line hold, g_line_unpaid_cost, bound from the plan's own casts by both apply worlds and every
  payability walk) can spend stay on the land. Several casts of one plan share one activation; nothing is left
  floating. Conservative: the float keeps the rest's whole mana value and every pip of the rest the colour can pay.
  Called at the end of the outermost per-cast payment (TapForCostSharedCore) and at the end of the whole-turn prepay
  (BatchPrepayMainCasts; keep = the batch + the rest beyond it) -- the two payers both worlds share. Largest
  activation first, so the counters kept stay concentrated.
- **Selection (both payers, both amounts):** StorageSelectKey unchanged (fewest storage lands, most counters retained,
  concentrated next turn, fewer removed); StorageFitAfter scores each candidate as its activations settle (a scratch
  trim under PlanExact) and retries a two-storage-land payment even with nothing floating; the prepay's STORAGE_FIT
  subset order keeps the surplus on the released lands under PlanExact, none under All. NOTE: the order now applies
  under All too (it was gated on the deleted flag), so Dragonstorm's / Worldfire's choice of WHICH storage land pays
  moves (fewest lands first) -- see the census.
- **Completeness note (the USER's ruling, stated so it is visible):** under PlanExact a land the line taps keeps the
  counters the line does not spend, and being tapped it cannot make them this turn -- so "burst more now in case a
  mid-line draw needs it" is not a line any budget finds. The USER's ruling: the re-solve after a draw picks its own
  amount at its own activation. Storage Lands has no mid-turn draw spell, so this binds nowhere in practice.
- **Known limit:** the line hold carries the line's casts (and suspends / Lake / blink pips) but not every battlefield
  activation's mana; a PlanExact deck whose line pays a mana-costed activation from storage float would strand it.
  Storage Lands' activations cost no mana (Maze of Ith, Lotus Bloom, Tinder Farm, Gemstone Mine).

#### Results (2026-12-05, branch head after 8a61e14af)
- **Build + units:** compiles clean; storage/Fall set 133/133; full `mtg-test` 4581/4581 (unit_par, 2 cores). One test
  premise fixed: the 2HG exact test now uses Hold 6 alone, because the enumerator offers only the largest payable X
  (Hold 6 + Mountain gave X=3, spending everything). Fall face+creature passes with the provider prune ON and OFF.
- **Census** (one pooled batch, 32 jobs / 7680 games, base = origin 86685e82e, `build/scratch/sl-burst/{base,new3}`):

  | rows | base | new | faster / slower |
  |---|---|---|---|
  | Worldfire (all 10 rows) | = | = | 0 / 0, digests identical |
  | Dragonstorm d5/d3 (8 rows) | = | = | 0 / 0 (d5 s2002/s3003 digests moved: the selection order under All) |
  | Dragonstorm smoke d0 | 4.9490 | 4.9500 | 0 / 1 (gi 70, 5 -> 6; depth-0 runner, not searched) |
  | storagelands smoke d5 | 6.2250 | 6.2500 | 1 / 2 (gi 1, 32: 6 -> 7) |
  | storagelands reg d5 s2002 / s3003 | 6.6333 / 6.5500 | = / = | 0/0, 1/1 (gi 49: 6 -> 8) |
  | storagelands 2HG smoke / reg d5 | 5.6000 / 5.9333 | 5.6000 / 5.9000 | 0/0, 1/0 |
  | storagelands smoke d3 / reg d3 | 5.7000 / 6.5333 | 5.8000 / = | 0/1 (gi 1, 6 -> 7), 0/0 |
  | storagelands d0 smoke / reg | 8.5230 / 8.4850 | 8.5200 / 8.4830 | 2/0, 2/0 |
  | backstops (b0) | = | = | 0 / 0 |

  Searched Storage Lands rows net +1 turn over 235 games (3 faster, 4 slower incl. d3); d0 rows -5 turns.
- **d8 b0, every slower searched game, both arms:** seed 1002 gi 1 (6/6), seed 1033 gi 32 (6/6), seed 3052 gi 49
  (6/6). All recover. Seed 1002 gi 1 at d5 b20 diverges from T1 (Gemstone Mine before Bazaar), a budget-bound search
  difference, then casts Song + Crackle a turn early on T5 without the kill.
- **ref_bench** (`--deck Storage_Lands --threads 2`): human 6.100 / search 6.100, the same single shortfall (s6 gi 5,
  addressed on another branch); unchanged from the baseline.

<!-- verify_deck:begin (generated -- do not edit inside) -->
## Last verification (2026-11-29)

`verify_deck.py decks/Storage Lands/Storage Lands.cod --write-ledger` -> **PASS**

| Gate | Status | Blocking | Summary |
|---|---|---|---|
| coverage | PASS | yes | all 20 cards full (missing=0, partial=0) |
| card_costs | PASS | yes | all mana costs match Scryfall (cost/cmc only) |
| card_fields | PASS | yes | 951 cards match snapshot (cost/PT/types/keywords); 20 allowlisted divergence(s) |
| clause_ledger | SKIP | no | covered by coverage+bracket-notes+oracle-diff |
| regression_tiers | PASS | yes | in all 3 suite tiers with GT (storagelands) |
| viewer | PASS | yes | self-guard + surface sweep clean |
| viewer_wiring | PASS | yes | 4 type(s) wired (emitter + GUI): dig, land_entry, legend_keep, target |
| mismatch | PASS | yes | no nonconv/fd-diverge across seeds [7001, 8001] x 60 games (both arms completed) |
| play_invariants | PASS | yes | 8 game(s)/220 decisions: determinism+integrity+progress hold |
| claude_sweep | PASS | yes | Claude-play sweep recorded, 0 unresolved flags |
| suite | PASS | yes | suite gate: Storage Lands is regression key `storagelands` |
| provider_policy | PASS | yes | every expected provider policy is implemented (or none applies) |

### Pending user sign-off (block the gate until fixed OR approved below)
_none_ -- every blocking gate is green or already signed off.

### Stage 6a disclosure (deferrals + not-yet-built checks)
- coverage deferral -- Rushwood Grove: STORAGE-COUNTER BATTERY, the GREEN twin of Mercadian Bazaar (storage_land, storage_charge_mode:tap, produces G; never sacrificed). Same engine path as Bazaar, which is colour-generic: every burst site reads the land's `produces` (EffectiveProducesFor / PermanentManaYield), so this is a VARIABLE {G} source. CHARGE: '{T}: Put a storage counter' is modelled as +1 counter at the END of any turn the land is left UNTAPPED (weakly dominant: an idle Grove never wants to sit uncharged), reproducing the literal accumulation and earliest useful burst (turn played + 2) exactly. BURST: a tap releases ALL its counters as {G} (ManaPayment's storage branch); mana the turn does not spend floats until the phase ends. SIMPLIFICATION (shared with Bazaar / Dwarven Hold, PROVISIONAL deferral): 'remove ANY NUMBER' is modelled as all-or-nothing -- the search can hold the land (bank every counter) or burst it all, never burst some and bank the rest. Bank-the-rest is a real line for a storage deck and is listed in the Storage Lands ledger for the USER.
- coverage deferral -- Emrakul, the Aeons Torn: Can't be countered: cant_be_countered (inert against the passive opponent; its reader is the self-targeted Remand, which may target Emrakul and draws, Emrakul resolving anyway). Cast trigger: cast_trigger_extra_turns 1 -- pushed above the spell at EVERY cast (EffectHandler::PushCastTriggers for hand casts and PushFreeCast's free casts -- cascade, Unpredictable Cyclone -- and the rollout's inline twin in apply_one), so it resolves first, and two casts give two extra turns. An extra turn is a full turn of ours (untap clears summoning sickness, so an Emrakul cast this turn attacks in it; upkeep; draw; a new land drop; mains; combat; end; cleanup); the passive opponent takes no turn before it (no notional upkeep or draw, no scheduled spawn). EXTRA TURNS DO NOT COUNT TOWARD THE TURN COUNT (USER ruling 2026-10-26): GameState::turn_number is the ROUND, so the reported win turn and every search comparison are in rounds; an extra turn costs no search ply (depth counts rounds), so it is always searched inside the window. Flying inert (no blockers). Annihilator 6: the annihilator param -- at declare attackers the defending player sacrifices six permanents, oldest first (the opponent's choice, a fixed rule); LIVE, because the goldfish opponent's scheduled spawns (8 of 10 games) are the Ulamogs' preferred targets. Protection from spells that are one or more colors: protection_from_colored_spells -- a COLORED SPELL can't target Emrakul (CR 702.16b; SpellTargetBlockedByProtection): the {X} count-target burn order (Crackle with Power, Fall of the Titans -- shared by the search, the rollout, the executor and the viewer menu) and the fixed any-target burn pins skip it. Abilities are not spells and still target it (the Ulamog triggers are colorless abilities anyway; Drop of Honey's upkeep trigger is an enchantment's ability and does not target). Remand targets the SPELL on the stack, where a permanent's protection does not function. Damage prevention from colored spells (CR 702.16e) is implied, not separately modelled: in every list holding Emrakul (Cyclone, Storage Lands) a colored spell can only damage it through a target. NOT modelled (no Emrakul deck reaches them): a colored Aura spell or own-creature pump trick targeting it (CreatureTargetableByAuraSpell / the trick target pickers do not read the param), and enchant / block / equip protection (Emrakul has protection from spells only, so those do not apply). Graveyard trigger: put_into_graveyard_shuffles_graveyard -- a TRIGGER (not Progenitus's replacement): Emrakul reaches the graveyard first, then its owner shuffles the WHOLE graveyard, Emrakul included, into the library (search-salted shuffle), after the whole event that moved it (the cleanup discard, a legend-rule batch); fired from the shared discard hook and every creature death (legend rule, Ulamog the Infinite Gyre's destroy, sacrifice). Exile is not a graveyard (Ulamog the Ceaseless Hunger's exile does not trigger it). Legend rule modelled (keep the oldest: the copies differ only in summoning sickness, and the doomed one fires the same graveyard shuffle).
- coverage deferral -- Hollow Trees: STORAGE-COUNTER BATTERY, the GREEN twin of Dwarven Hold (storage_land, storage_charge_mode:upkeep_if_tapped, produces G; never sacrificed). Same engine path as Dwarven Hold, which is colour-generic (every burst site reads `produces`). CHARGE: modelled as +1 counter at the END of any turn the land is left UNTAPPED -- this weakly-dominant 'charge while idle' rule reproduces the literal 'hold tapped -> +1 at upkeep' accumulation exactly (same count per turn, same earliest useful burst: turn played + 2) without modelling the hold-tapped board state; the human-play pre-draw hold decision (storage_hold, upkeep_if_tapped) is the Dwarven Hold one. BURST: a tap releases ALL its counters as {G}; unspent mana floats until the phase ends. SIMPLIFICATION (shared with Dwarven Hold / Bazaar, PROVISIONAL deferral): 'remove ANY NUMBER' is all-or-nothing (hold the land, or burst every counter) -- burst-some-bank-the-rest is not offered; see the Storage Lands ledger.
- coverage deferral -- Drop of Honey: UPKEEP DESTROY (upkeep_destroy_least_power_creature; PerformUpkeepDestroyLeastPower, BOTH worlds' upkeep after the Overlord sacrifice): over EVERY creature on the battlefield, ours included (it can destroy our own Emrakul; Emrakul's graveyard shuffle then fires through OnCreatureDies). Power is the combat power (CombatPowerOf). Indestructible: not destroyed, the trigger does nothing. 'Can't be regenerated': no regeneration exists in the engine (inert). TIES: identical tied creatures (same controller, name, power, toughness, no counters -- the N/N opponent spawns) are folded (a sound identity fold). A tie between DISTINCT creatures is the controller's choice: human play gets the board click (the loyalty/target chooser, as Reaper from the Abyss); autonomous play takes the opponent's creature first, then the newest. That pick never fires in the Storage Lands pool (spawns are N/N and our only creature is Emrakul, 15/15) -- disclosed; a deck where it can fire must make it a searched axis (the Plan::demon_trigger_choice shape). STATE TRIGGER (sacrifice_when_no_creatures; DropOfHoneyStateCheck): checked after every spell resolution (both worlds), after the upkeep destroy, and at the untap step before opponent spawns arrive -- so it is sacrificed on entering an empty board and before a creature cast later in the same phase could keep it.
- coverage deferral -- Burgeoning: One trigger per copy per opponent land PLAYED (a fetch's search is not a play), on the passive opponent's turn: the card turns the 50-card opponent land model on (ledger decision 6), so the trigger frequency is that model's (at most one land per opponent turn, only while it holds one -- disclosed). WHICH land (each distinct name in hand, crossed with its searched as-enters choice: a colour, Gateway Plaza's pay-or-sacrifice) or NONE is SEARCHED where the line crosses into the opponent's turn (the crossing-land pin); beyond the horizon the first land is the playout default. The land is OURS on their turn: enters-tapped, Gond Gate, Amulet of Vigor (no mana float off our main phase), Gateway Plaza and Guild Summit's draw all apply to us. Not a land drop.
- coverage deferral -- Hickory Woodlot: The GREEN Peat Bog / Sandstone Needle -- byte-identical parameters to the committed Peat Bog entry with the colour letter changed, so every clause rides machinery this repo already ships: enters_tapped + enters_tapped_with_depletion 2 are applied at the land drop (LandPlay.cpp, which stamps a Counter::Type::Depletion of that size), the tap adds TWO mana of one colour via produces_amount 2, DecrementDepletionOnTap (ManaPayment.cpp) removes one counter per tap, and the self-sacrifice at zero is the same path Peat Bog takes. DomAxis::DepletionCounter already prices the remaining counters (MoreDominates), so two Woodlots at different counts are distinguished rather than folded. FULLY MODELLED -- no deferral. In a Fungus list this is a two-mana land that enters tapped and dies after two taps: it accelerates a {4}{G} Saproling Burst or a {3}{G}{G} Mycoloth by a turn at the cost of a permanent land drop, which is exactly the trade the screen is being run to price.
- coverage deferral -- Maze of Ith: A LAND WITH NO MANA ABILITY: modelled as a plain land drop (template custom, no `produces`), like a fetchland without its fetch -- it counts as a land for land drops (Exploration / Burgeoning) and is never a mana source. Its one ability is OMITTED as a SOUND FOLD, not a lossy prune (PROVISIONAL deferral, USER sign-off owed): it can only target an ATTACKING creature; the goldfish opponent never attacks, so every legal target is one of OUR attackers, and using it prevents all of that creature's combat damage. Untapping it buys nothing in this list (its only creature, Emrakul, has no tap ability and the opponent never attacks into a blocker), so activating it is strictly dominated by not activating it. A deck with a tap-ability creature (a dork that attacks, then untaps to make mana in main 2) would need it modelled.
- coverage deferral -- Crackle with Power: Modelled as an {X} DirectDamage with x_damage_multiplier 5 and three {X} pips (cost = 3X + {R}{R}). The win-relevant case is targeting the opponent's face for 5X; 'up to X targets' matters for Hinata's per-target cost reduction AND, in 2HG (opponent_heads 2, core/GameSetup.h), for the SECOND opposing head: CrackleExtraTargetOrder offers it first, so a declared count >= 1 deals 5X to both heads of the shared team pool (lethal at X=3 vs 30). In a 1-head game extra targets never add face damage, so the single-target face model is exact there.
- coverage deferral -- Dwarven Hold: STORAGE-COUNTER BATTERY (storage_land, storage_charge_mode:upkeep_if_tapped; NOT a depletion land -- never sacrificed). CHARGE: modelled as +1 storage counter at the END of any turn the land is left UNTAPPED (idle -- not burst; it enters tapped so its play turn banks nothing). This weakly-dominant 'charge while idle' rule reproduces the LITERAL 'hold tapped -> +1 at upkeep' accumulation EXACTLY -- same counter count per turn and same earliest useful burst (turn played + 2), verified off-by-one -- without modelling the hold-tapped board state or an untap-step branch. BURST: an untapped charged storage land is a VARIABLE red mana source (per-permanent yield = Permanent.storage_counters, threaded through BuildPool/BuildAvailableMana/greedy tap/backtracker). A single tap performs a PARTIAL burst: it removes only the payment's remaining shortfall worth of counters (adding that many {R}) and the REST PERSIST on the land for a later turn ('burst some now, bank the rest'); ManaSourceRank taps storage LAST so the shortfall is minimal. How much to burst is a real SEARCH decision -- it falls out of which plan the search commits to (a cheap play bursts a few, the big Dragonstorm/Apex turn bursts many), and the reserve holds the battery untapped whenever the cost is payable without it. Lockstep executor (GameEngine)/rollout (TurnSolver)/planner; every storage path is gated on storage_land so non-storage decks are byte-identical. SIMPLIFICATION: a single tap never bursts MORE counters than the plan needs (goldfish-dominated -- wasted counters), and the rare filter-chain backtracker fallback path is not exercised by this mono-red deck.
- coverage deferral -- Mercadian Bazaar: STORAGE-COUNTER BATTERY (storage_land, storage_charge_mode:tap; NOT a depletion land -- never sacrificed). Shares the same engine mechanic as Dwarven Hold. CHARGE: '{T}: Put a storage counter' (its charge tap makes no other mana) is modelled as +1 storage counter at the END of any turn the land is left UNTAPPED (idle) -- weakly dominant (an idle Mercadian never wants to sit un-charged), reproducing the literal +1-per-idle-turn accumulation and earliest useful burst (turn played + 2) EXACTLY. BURST: identical to Dwarven Hold -- an untapped charged storage land is a VARIABLE red source; one tap PARTIAL-bursts only the payment's remaining shortfall (the rest persist for a later turn), search-driven via plan choice, tapped LAST, reserved when unneeded, NOT sacrificed. Lockstep executor/rollout/planner; gated on storage_land -> byte-identical for non-storage decks.
- coverage deferral -- Fall of the Titans: {X} DirectDamage, x_pips 2. SURGE (surge_cost {X}{R}, CR 702.117): an alternative cost live once ANOTHER spell was cast this turn (GameState::spells_cast_this_turn > 0 at cost determination, the cast itself not yet counted). It has no rider, so paying it when live is strictly dominant and every cost site takes it (EffectiveSpellCostImpl uses it as the alternate base; CastXPips reads its single {X}). Before any cast this turn the enumerator ALSO emits surge-priced variants (Action::surge_pending) sized at the surge cost; SubsetHasUnenabledSurge keeps them only beside another cast that the cast order puts first (Generic CastOrderRank 21 for a surge card), so 'Seething Song, then Fall for {X}{R}' is findable. 'You or a TEAMMATE': we have no teammate in this simulator (2HG here means two opposing heads), so 'you' is the whole condition. UP TO TWO TARGETS (x_damage_max_targets 2): the Crackle declared-count model capped at one extra target -- in 2HG the extra is the second opposing head (2X into the team pool); in a one-head game the single-target face model is used, and hitting an opponent creature as the second target is OMITTED (PROVISIONAL deferral: goldfish creatures never block, so it only matters through Drop of Honey's board-empty sacrifice).
- coverage deferral -- Lotus Bloom: Lotus Bloom has NO normal mana cost -- it can ONLY enter via SUSPEND, never be hard-cast. SUSPEND (suspend_time_counters:3): a {0} main-phase action (Action::Kind::Suspend) exiles it from hand with three time counters; a counter is removed at each of your upkeeps and when the last is removed it is CAST off suspend into play (arrive_turn = suspend_turn + 3, i.e. suspend T1 -> arrive T4). The off-suspend cast is routed through the shared CastOffSuspend site (the single home for Dragonstorm's future storm increment, so an off-suspend arrival will count +1 storm); paying {0} to suspend and sacrificing for mana are NOT casts and add no storm. WHEN to suspend is a real SEARCH decision (the multi-turn rollout brings it into play and sees the future mana). SAC-FOR-MANA (sac_for_mana_amount:3): ON DEMAND, never a plan action (USER 2026-11-04: 'Lotus bloom should be sacrificed on demand by the mana system. not a direct activation.'; IsOnDemandSacDef, docs/design/sac-for-mana-on-demand.md). The shared payer (TapForCostShared) taps + SACRIFICES it only when the cost being paid cannot be paid without it, floating THREE mana of ONE color into the turn-scoped reserve (state.floating_mana.<color>), NOT wild (wild could illegally pay a multicolor {B}{R}{G} mix); the color is the payer's choice (the pip the cost is shortest of, then the rest of the line's pips, the hand's, WUBRG), and the surplus floats for the phase's later payments. The gates credit it as three wild (OnDemandSacSupplyNow), the conservative side for a necessary condition. Modelled lockstep: executor (GameEngine::UpkeepStep arrival + the shared payer) / rollout (SimulateEndAndStartNextTurn arrival + the shared payer). 'Any target' collapse: none (it produces mana, no target). VIEWER 5h TODO: suspend timing surfaces as a plan variant (Bucket A); the sac COLOR is a new small chooser (Bucket B) -- recorded, not wired.
- coverage deferral -- Irencrag Feat: A burst-mana RITUAL: pay {1}{R}{R}{R} (4), add seven {R} to the turn-scoped reserve (state.floating_mana.red) -- net +3 mana and a red fix. Modelled via ritual_floating_mana:7 + ritual_float_color:R; the planner credits the SAME 7 it floats so the predicted combo and the executed one stay in lockstep. The COLOUR is load-bearing: with the default (empty = WILD) those seven paid ANY pip, so Hinata {1}{U}{R}{W} was castable off a mono-red board with no white or blue source at all -- the user's 'Hinata is played without having the right colours' report. Red mana pays red and generic pips only. DRAWBACK 'you can cast only one more spell this turn' modelled via max_casts_after:1 -- after Irencrag resolves the active player may cast at most ONE more spell, so the only legal combo shape is (other rituals/setup) -> Irencrag -> Crackle (Crackle = the one more spell). Without this the search could illegally chain Irencrag -> Reality Spasm -> Crackle. Needs no Hinata (no {X} to discount).
- coverage deferral -- Tinder Farm: Mirage sac land, the two-colour shape of Dwarven Ruins: a basic_land producing {G} (the repeatable {T}: Add {G}) + sac_for_mana_amount 2 with sac_for_mana_color "RW" -- a MULTI-LETTER pin, one mana of EACH listed colour (AddColorToPool), so the crack floats exactly {R} and {W}, never two of one colour. The crack is the same SacForMana action as Dwarven Ruins (searched: crack it or not; the {T}: {G} mode is the ordinary land tap). The subset gates credit the crack as -1 {G} (the replaced tap) +1 {R} +1 {W} (CreditFixedColorSac) and widen the colour set by both letters. {W} is off-colour for the Storage Lands list but modelled faithfully.
- coverage deferral -- Seething Song: Burst-mana RITUAL: pay {2}{R} (3), add {R}{R}{R}{R}{R} = GROSS 5 RED to the turn-scoped reserve (state.floating_mana.red), net +2. Modelled via ritual_floating_mana:5 + ritual_float_color:R (colored-float variant so the red can't pay the off-color {B}/{G} pips of the Dragonstorm-only dragons; Irencrag Feat now carries it too, and Reality Spasm's untap-refloat is coloured by the sources it untaps). Instant speed is inert in the single-player goldfish. No drawback, so no max_casts_after.
- coverage deferral -- Exploration: STATIC: one extra land drop per copy, copies stack (CR 305.2), folded into the player's bonus land drops (the untap step seeds the controlled-copy total; a copy entering adds its drop that turn). Every extra drop is SEARCHED: a plan carries one land drop, so a section that plays a land while another drop is open and a land is in hand opens the site-10 breakpoint, whose continuation enumerates the next drop (and its own fetch / as-enters choices) -- every sequence of drops is findable at an unlimited budget. Beyond the horizon the greedy drop takes every open drop (the permitted playout policy). A copy LEAVING mid-turn takes its drop back for the rest of the turn (Blood Sun step 4, OnStaticLandDropSourceLeft: dies / sacrifice / exile / bounce through the leave hook, and DestroyAllEnchantments); nothing retroactive.
- allowlisted divergence -- Wanderwine Prophets [keywords]: Champion is modeled by champion_merfolk with linked exile, return, sacrifice if no champion, and searched human choice. The engine has no generic cham
- allowlisted divergence -- Galerider Sliver [keywords]: Keyword-lord: 'Sliver creatures you control have flying' grants flying to your Slivers INCLUDING itself, so the card functionally has flying (modeled 
- allowlisted divergence -- Striking Sliver [keywords]: Keyword-lord: grants first strike to your Slivers incl. itself (modeled self-innate). First strike is inert in goldfishing (no blockers). See oracle b
- allowlisted divergence -- Cloudshredder Sliver [keywords]: Keyword-lord: grants flying+haste to your Slivers incl. itself. Flying self-innate + inert in goldfishing; haste additionally granted to other Slivers
- allowlisted divergence -- Haytham Kenway [keywords]: 'Protection from Assassins' is a real keyword but inert in goldfishing (no Assassins in play); the protection-to-other-Knights is an anthem grant, not
- allowlisted divergence -- Goblin Piledriver [keywords]: 'Protection from blue' is a real keyword but inert in goldfishing (the passive opponent has no blue sources or blockers to target); the attack-trigger
- allowlisted divergence -- Progenitus [keywords]: 'Protection from everything' is a real keyword but inert in goldfishing (the passive opponent never targets, blocks, or damages); the graveyard shuffl
- allowlisted divergence -- Bloom Tender [keywords]: Scryfall lists 'vivid' in keywords -- a data quirk (no rules-meaningful innate keyword on this card); the each-color-among-permanents mana ability is 
- allowlisted divergence -- Auriok Champion [keywords]: 'Protection from black and from red' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never damages, targets, bl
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
- oracle_text advisory -- Cavern of Souls: oracle_text diverges (similarity 0.40); scryfall="As this land enters, choose a creature type.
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
- oracle_text advisory -- Kitesail Larcenist: oracle_text diverges (similarity 0.17); scryfall='Flying, ward {1}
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
- oracle_text advisory -- Speaker of the Heavens: oracle_text diverges (similarity 0.16); scryfall="Vigilance, lifelink (Attacking doesn't cause this creature to tap. Damage dealt by this creature also causes y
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
- oracle_text advisory -- Toxic Deluge: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, pay X life.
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
- clause_ledger: no dedicated per-clause artifact. Its function -- every oracle clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + bracket-note deferrals + viewer oracle cross-check + audit_card_fields oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal added rigor).
- claude_sweep recorded at commit baff22d12 (HEAD 71ded9234550); re-run if play changed since (play_invariants + smoke digests track play live).

<!-- verify_deck:end -->
