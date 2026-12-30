# Analysis ledger: Last Stand

Deck: `decks/Last Stand/Last Stand.cod` (USER, 2026-12-24). Worktree `.claude/worktrees/laststand`,
branch `laststand-analysis` (LOCAL), off origin/phase-1-2-deck-analyzer fe9575704.

## Stage 1 -- coverage (2026-12-24)

Glittering Wish makes the sideboard reachable (multicolored restriction), so all 10 sideboard cards are in scope.

Missing (19): Last Stand, Prismatic Omen, Dryad of the Ilysian Grove, Urborg Tomb of Yawgmoth, Bring to Light,
Farseek, Global Ruin, Mind Sludge, Indatha Triome, Yavimaya Cradle of Growth, Ketria Triome; sideboard: Treasured
Find, Qasali Pridemage, Maelstrom Pulse, Abrupt Decay, Decimate, Merciless Eviction, Leyline of the Guildpact,
Ignis Scientia.

Present and `full`: Search for Tomorrow, Glittering Wish, Nature's Lore, Grim Tutor, Krosan Verge, the four
fetchlands (hold modelled), shocks, basics, Dryad Arbor, Vexing Shusher (side). Fetch-hold review owed (Stage 1
`fetch_hold_review.required`).

Engine gap found at Stage 1: there is NO continuous land-type-granting effect (layer 4) -- only Planar Nexus's own
`all_nonbasic_land_types`, baked onto the card at load. Prismatic Omen / Dryad / Leyline (every basic land type)
and Urborg (Swamp) / Yavimaya (Forest) need it, and it drives mana production (CR 305.6), Swamp/Forest/... counts
(Last Stand, Mind Sludge) and Global Ruin.

## Stage 2 -- research fan-out (started 2026-12-24 ~11:45 UTC)

Drafts land in `logs/laststand/drafts/<group>.md`:

| Group | Cards | Status |
|---|---|---|
| A land types | Prismatic Omen, Dryad of the Ilysian Grove, Urborg, Yavimaya, Leyline of the Guildpact | DRAFTED (A-land-types.md) |
| B type counters | Last Stand, Mind Sludge, Global Ruin | DRAFTED (B-type-counters.md) |
| C converge | Bring to Light | DRAFTED (C-bring-to-light.md) |
| D lands/ramp | Farseek, Indatha Triome, Ketria Triome, Ignis Scientia | DRAFTED (D-lands-ramp.md) |
| E sideboard removal | Treasured Find, Qasali Pridemage, Maelstrom Pulse, Abrupt Decay, Decimate, Merciless Eviction | DRAFTED (E-sideboard.md) |

Integration is serial (one integrator), after the drafts.

### Stage 2 integration (done 2026-12-24, branch laststand-analysis, LOCAL)

| Commit | What |
|---|---|
| 42ca60ae3 | groups A + D: layer-4 land-type grants, Farseek, triomes, Ignis Scientia |
| 2c5f75ba0 | group B part 1: Last Stand, unordered discard set, LastStandProvider |
| 5ad9cc8f6 | group E: Glittering Wish sideboard + five engine fixes |
| 26791d167 | group B part 2: Mind Sludge, Global Ruin, lock-only prunes, Dryad Arbor fetch |
| 21eb04a18 | group C: Bring to Light (converge mask, exile-and-may-cast tutor, target policy) |
| dda5fee9c | unordered discard fold for every simultaneous draw-then-discard (MTG_DISCARD_SET_FOLD) |
| ae57a35e3 | 2d review fixes (Last Stand target searched on both sides, BtL legality lockstep, viewer target set, discard-set width bound, take-dominance narrowed, Eviction empty-mode battlefield wipe, Global Ruin aura sweep) |

Env levers: `MTG_LS_LOCK_ONLY` (ON; heurarm slot; lossy prune, A/B owed), `MTG_LS_BTL_POLICY` (ON; lossy, A/B owed;
since 2026-12-24 its "castable effectively" counts a payable creature line -- Q9 below),
`MTG_LS_PRUNE_SIDE_REMOVAL` (ON per the USER's Q8 ruling; heurarm slot; lossy prune, A/B owed: no wish / cast of Decimate,
Maelstrom Pulse, Abrupt Decay, Merciless Eviction, no Qasali sacrifice-destroy activation; Qasali stays wishable),
`MTG_LS_SELF_HARM_FOLD` (ON; sound fold), `MTG_DISCARD_SET_FOLD` (ON; sound identity fold, off with madness).

Expected other-deck GT movement (not accepted here): Gods (discard-set fold: Faithless Looting / Careful Study / Magus
of the Bazaar / Cephalid Coliseum); Accomplished Alchemist, Dragons, Five Colour, Prevent Damage, Zombies (GyR_AllNames
key fold); Bruna, Gods (regrowth reader bit); Landfall Elementals (Fulminator self-sac outlet).

Known latent gap (not reachable in this list's main deck): Bring to Light finding Ignis Scientia does not look through
to its ETB dig when sizing the dig pin (Ignis is sideboard-only, so BtL cannot find it).

## Stage 3 -- coverage (2026-12-24)

`analyze_deck.py --coverage-only`: all 40 distinct cards `full` (31 main names + 10 sideboard, Last Stand in both; every sideboard card wish-reachable), 0 missing.

## USER rulings (verbatim)

- 2026-12-24, on Last Stand's creature target: *"It needs a creature target and some opponents have them already due
  to the token rotation, but yes if they don't have them you need to put one out. This is a reason why Dryad Arbor is
  searchable in the deck."* and *"That's not right. Some game indexes grant creatures to the opponent."* -- i.e. the
  opponent's creatures come from `GoldFishRunner::PopulateOpponentSpawns` (pattern = game index mod 10; patterns 0-1
  pure goldfish, 2-8 spawn creatures on a fixed turn T1-T3). Where no opponent creature exists yet, the deck must put
  out its own (Dryad Arbor via fetch/Nature's Lore/Search for Tomorrow, Dryad of the Ilysian Grove, Saprolings), and
  Last Stand targets it. Searching for Dryad Arbor to enable Last Stand is a real line the search must be able to find.
- 2026-12-24, on the open questions: *"5. Yes, that makes sense, though they will fall short a good chunk of the time,
  particularly Global Ruin which only wipes when the opponent has lands that are none of the basic land types.
  6. Is there any reason not to just make this deck always second main? I think that would be the best. 7. I would
  defer this until 1v1. 8. That is fine."* -- So: Mind Sludge + Global Ruin are lock-capable (Global Ruin only strips
  lands with NO basic type; it rarely completes the lock alone); the deck plays the post-combat main ALWAYS (per-deck,
  via DeckUsesSecondMain; cost is measured against the 0.65x Hinata bar, not a reason to withhold it); Qasali
  Pridemage's off-turn instant-speed activation is DEFERRED until the 1v1 work; Abrupt Decay's instant speed
  collapsed onto our mains is accepted.
- 2026-12-24: *"6. What I meant is do not use the first main. 1. Okay, deferring is fine. I never have considered that
  ability to this point, (his upside is mostly the trigger) but in 1v1 the remove important card from graveyard could
  be useful against graveyard decks and the food token generation might be slightly useful vs burn. 2. Yes, you always
  take the land. There might be a weird case where this doesn't work well in 1v1, (e.g. where you take damage you
  can't afford from lands entering or maybe if this helps them land tax) but it's obvious to do in goldfishing."*
  -- So: the deck's provider sets `PlaysOnlySecondMain()` (the Hinata hook, ProviderMain2Only: autonomous main 1
  passes, land drop + casts move to main 2; human play keeps both mains) and the deck uses the second main always;
  Ignis Scientia's activated ability is a goldfish-inert deferral (revisit for 1v1: graveyard hate, Food vs burn);
  Farseek / Ignis always take the land autonomously (revisit for 1v1: damage from lands entering, Land Tax).
- 2026-12-24: *"3. Yes, considering Dryad Arbor when there is no opponent target make sense. Naturally, that is only
  if our current line allows this. Dryad Arbor has summoning sickness, so we must be able to handle not having its
  mana in this turn. 4. Dropping Bring to Light makes a lot of sense as a prune. Feel free to test it, but it should
  be fine. Global Ruin and Mind Sludge make sense in some contexts, but we can probably prune them otherwise. For
  example Global Ruin against basic land types is unable to lock and thereby should be ignored. Mind Sludge that
  cannot wipe out their hand is similarily unable to lock. (at least if the opponent discarded at all reasonably)
  Dryad Arbor from Bring to Light feels a bit too painful. May as well consider the Dryad of the Ilysian grove
  instead?"* -- So, provider rules for the Last Stand deck:
  * On-play fetch width: add Dryad Arbor as a fetch target when there is NO opponent creature target and the line
    can use it (Last Stand / Bring-to-Light->Last Stand reachable); Arbor is summoning-sick, so the line must not
    need its mana this turn (CanTapNow already models a sick creature land -- verify).
  * Bring to Light targets (autonomous): PRUNE Bring to Light (converge 0 -> worthless) and Dryad Arbor (the USER:
    "too painful"; it cannot be cast and is exiled, losing a Last Stand enabler -- Dryad of the Ilysian Grove is the
    creature to fetch instead); PRUNE Global Ruin when it cannot lock (some opponent land keeps a basic type, so the
    opponent keeps a land) and Mind Sludge when it cannot empty the opponent's nonland hand (Swamps < cards the
    opponent would have to discard). Human play keeps every legal target. Test the prunes (the USER expects them to
    be fine).
- 2026-12-24: *"But generally we don't want anything but Last Stand once it can be cast effectively."* -- So when
  Bring to Light can find AND cast Last Stand (converge 5 and a legal creature target at resolution), the autonomous
  Bring to Light target set is Last Stand alone. Default reading of "effectively" (USER may refine): castable with
  both targets. Human play keeps every legal target.
- 2026-12-24 (refines the previous): *"I won't totally exclude the "lock the opponent" options in the situations where
  they are effective, but the creatures should generally be beaten unless we have no targets or maybe if we have no
  Primatic Omen, Dryad of the Ilysian Grove or Urborg. Naturally if Last Stand kills we should just choose it."*
  -- Autonomous Bring to Light target policy (human play keeps every legal target):
  1. Last Stand would KILL (castable, and the opponent's life <= 2 x Swamps at resolution) -> Last Stand only.
  2. Otherwise, when Last Stand is castable: Last Stand, plus Global Ruin / Mind Sludge ONLY where they can lock
     (the prunes above); creatures (Dryad of the Ilysian Grove) are dropped UNLESS there is no creature target for
     Last Stand, or we control none of Prismatic Omen / Dryad of the Ilysian Grove / Urborg (then the creature's
     land-type grant is worth more).
  3. When Last Stand is not castable: the earlier prunes (no Bring to Light, no Dryad Arbor, lock-only Global
     Ruin / Mind Sludge).

## Findings from the drafts (for integration)

- Last Stand is `{W}{U}{B}{R}{G}`, MV 5 (not 6): Bring to Light at converge 5 finds and free-casts it.
- Last Stand has two REQUIRED targets (CR 601.2c); keep it off the `targeting: creature` gate (opponent-only,
  TurnSolver.cpp ~20040); own legality check also used by Bring to Light's free cast.
- Land-type counting is already centralised in `LandHasSubtypeNow` (SpellEffects.h ~2786); the layer-4 grant goes
  there as a board-derived check, not a mutation of stored subtypes.
- Layer-4 grant design (A): 5-bit granted-basic-type mask on each battlefield land's SubtypeSet, recomputed in
  RefreshTypeStatics + SBA checkpoint; mana via EffectiveProducesFor; ManaCacheKey MUST carry the mask; audit flag
  MTG_LAND_GRANT_AUDIT. Riskiest: plans that put a grantor out MID-PLAN (cast Omen then Last Stand) are judged on the
  pre-plan board -> completeness defect; mirror PendingLandAuraColorMask. Yavimaya has NO activated ability.
- Removal is NOT goldfish-inert (E): opponent spawns + real opponent lands block the free-turn lock, so Pulse/Decay/
  Eviction/Decimate/Pridemage are real lines. Engine defects E found (FIX, not defer): Regrowth effects set no graveyard
  reader bit (BuildSimKey never folds GyR_AllNames; also Bruna); cast-then-Treasured-Find-it same main unfindable
  (TurnSolver.cpp ~50103 pre-plan graveyard); self-only sac gate (~61460) drops destroy abilities with opponent targets
  (Fulminator today, moves LFE); DeckUsesSecondMain ignores wish-reachable sideboard; DeckMayLockOpponent needs the new
  land-removal params.
- Mind Sludge is NOT goldfish-inert (the opponent holds a real hand; free-turn lock).

## Open USER questions (defaults taken)

1-2: ANSWERED by the USER 2026-12-24 (see USER rulings).
3-4: ANSWERED by the USER 2026-12-24 (see USER rulings).

Raised 2026-12-24 after integration (defaults in force, nothing blocked):
5. Last Stand's discard SET under Prismatic Omen (draw N, discard N for N Islands; ~2,000 sets at 9 lands; one
   non-lethal probe ~2-3 min at d2 b300). A discard-bucket heuristic for it? Default: no cap, fully searched.
6. Leyline of the Guildpact's "each nonland permanent you control is all colors": goldfish-inert deferral (nothing in
   the list reads our permanents' colours)? Default: deferred, awaiting sign-off.
7. Fulminator Argonaut (Landfall Elementals; its sac-destroy now reaches opponent lands): add attack-then-sac-in-main-2?
   Default: not added.
8. Decimate's ~100-option target menu: a provider prune? Default: none.
9. "Last Stand castable effectively" (Bring to Light policy) = a legal creature target now + all five colours payable
   now. Default: that reading.

## USER answers to questions 5-9 (2026-12-24, verbatim)

*"1. Yes it should. Please draft one and I'll take a look. 2. Okay, that's fine for now, but I don't agree about no
impact on goldfishing in any deck. Coalition Victory would be an example where it really matters. 3. I have no idea what
card you are talking about here. 4. I wouldn't make a complex prune for Decimate, but I would consider pruning searching
it in goldfishing. Same with other removal or sweepers in the sideboard, though we'll have to decide if any are
appropriate for a lock, but I think I would probably rather just prune them. 5. Yes, or if we can play a creature or
fetch Dryad Arbor in the line while still paying the necessary costs."*

(Numbering in that message = the parent's message: 1 = Q5 discard buckets, 2 = Q6 Leyline colours, 3 = Q7 Fulminator,
4 = Q8 Decimate, 5 = Q9 "castable effectively".) So:
- Q5: draft Last Stand discard KEEP BUCKETS (below), USER reviews before build/measure.
- Q6: Leyline colour clause stays deferred for THIS list only; it is NOT goldfish-inert in general -- any deck with a
  colour reader (Coalition Victory) needs it implemented. The cards.json note must say so.
- Q7: the parent misnamed the card ("Fulminator Argonaut"); it is Fulminator Mage (Landfall Elementals). Re-asked.
- Q8: autonomous goldfish play PRUNES the sideboard removal / sweepers (Decimate, Maelstrom Pulse, Abrupt Decay,
  Merciless Eviction, Qasali Pridemage's sac-destroy) -- not wished for, not cast for removal. Human play keeps them.
- Q9: Last Stand "castable effectively" = all five colours payable AND (a legal creature target now OR the line can
  cast a creature / fetch Dryad Arbor while still paying every cost).

Implemented 2026-12-24 (Q6 / Q8 / Q9; discard buckets NOT built, awaiting the USER's review of the draft):
- Q6: Leyline's cards.json bracket note (and the CardDatabase.h / audit_viewer_decisions.py notes) now say the colour
  clause is deferred for THIS list only, is not goldfish-inert in general (Coalition Victory), and must be implemented
  before any deck with a permanent-colour reader plays Leyline. No setup guard refuses that combination yet.
- Q8: `MTG_LS_PRUNE_SIDE_REMOVAL` (DEFAULT ON, heurarm slot `LS_PRUNE_SIDE_REMOVAL`): LastStandProvider::TutorCandidates
  drops the four removal spells from every tutor (Glittering Wish, Treasured Find, nested picks; keyed on the effect:
  IsTargetedDestroy / Decimate's four-target destroy / Eviction's exile-all), and CollectedActionAllowed drops their
  casts and Qasali's sacrifice-destroy activation. Human play and MTG_UNPRUNED keep everything. A/B owed.
- Q9 (under `MTG_LS_BTL_POLICY`): castable = five colours payable AND (creature target now OR LastStandCreatureLine:
  a land creature from hand with the drop open; a hand creature payable on top of {W}{U}{B}{R}{G}; a hand fetchland
  whose land-drop fan really offers Dryad Arbor; a land-search spell payable on top whose picks hold Arbor (Nature's
  Lore; Search for Tomorrow is basic-only); an untapped battlefield land-search activation payable without its own
  mana). Conservative: an unproven route reads "not castable" (case 3, the superset). Case 1 (kill -> Last Stand
  alone) still needs a target NOW; case 2 keeps the creatures while no target exists yet. Unit tests in
  test_bring_to_light.cpp / test_laststand_sideboard.cpp.

## DRAFT -- Last Stand discard keep-buckets (for USER review; NOT built)

Last Stand draws N (Islands) then discards N, so we KEEP exactly as many cards as the hand held when Last Stand
resolved (H). Fill keep slots in this priority, every bucket judged against the battlefield; whatever fills no slot is
fodder. Autonomous play only (the viewer offers every set).

- K1 Next Last Stand: one Last Stand. If none: one finder -- Bring to Light (converge 5 finds and casts it) > Glittering
  Wish (the sideboard Last Stand) > Grim Tutor.
- K2 Land-type grantor, only while we control none of Prismatic Omen / Dryad of the Ilysian Grove / Urborg: Prismatic
  Omen > Dryad of the Ilysian Grove > Urborg.
- K3 Creature target, only while the opponent has no creature and we control none: Dryad Arbor > a card that can fetch
  it (fetchland, Nature's Lore, Search for Tomorrow) > Dryad of the Ilysian Grove (also fills K2).
- K4 Mana (REVISED per USER 2026-12-24, below). (a) When the battlefield + kept cards already give all five colours
  (enough to cast Last Stand / Bring to Light at converge 5): keep the next land drop -- 1 land for next turn, plus one
  for this turn if the land drop is still unused (2 with Dryad of the Ilysian Grove out or kept); prefer a land that
  adds a Swamp (Swamp-typed dual / Triome, Urborg; any land under Omen), untapped first; a fetchland counts. (b) When
  five colours are NOT yet available: K4 and K6 merge -- keep lands AND ramp (Farseek > Nature's Lore > Search for
  Tomorrow) that supply the missing colours first and then count toward 5 mana, ideally reaching all five colours at 5
  mana; if the hand has too few keep slots, keep as much of it as fits.
- K5 A second Last Stand, only when next turn's single Last Stand would not kill (opponent life > 2 x Swamps after
  the next land drop).
- K6 Ramp, once five colours are available (else it is part of K4b): Farseek > Nature's Lore > Search for Tomorrow
  (each adds a land, i.e. a Swamp under Omen).
- K7 Lock pieces, only where they can lock (the existing lock-only rule): Mind Sludge, Global Ruin.
- Fodder first: a third+ Last Stand, grantors past K2, lands past K4, finders past K1, non-locking Mind Sludge /
  Global Ruin, everything else.

Open points for the USER: the K2-vs-K4 priority (a grantor over the land drop?), K5's condition, and whether to keep one
set (the bucket answer) or a small searched set of alternatives within a tied bucket (e.g. two Swamp-typed lands).

USER 2026-12-24 (verbatim): *"3. I would just prune that in Landfall Elementals. It has no ability to lock the opponent.
1. Regarding your buckets we need more land and ramp when it is lacking. Keep in mind that we can't do much without all
5 mana colours that can play last stand or bring to light. So my idea is to have K4 the way it is (keep a land for next
turn and this turn if needed) when we have all 5 colours and otherwise combine it with K6 to ideally hit 5 mana. (If
there isn't enough space that is fine too) This heuristic is actually crucial since Last Stand itself discards a lot of
cards."* -> K4 revised above; Landfall Elementals' provider PRUNES Fulminator Mage's sacrifice-destroy against opponent
lands in autonomous play (LFE cannot lock), so the group-E self-sac gate fix should leave LFE's play unchanged.
Remaining defaults (USER may refine): K2/K3 stay above K4; K5 as drafted; autonomous play takes ONE keep set (the bucket
answer), human play offers every set.

USER 2026-12-24 (verbatim): *"Yes, K1-K3 are left as-is as our priorities. Fortunately K2 and K3 should usually be empty
after Last Stand since we usually have K2 active already and K3 will be filled at least by saprolings. That way we can
keep just a minimum amount of lands and focus the rest on Last Stand."* -> K1 > K2 > K3 > K4 confirmed. K3 is judged
AFTER Last Stand's own effects (its Saprolings are creatures we control, so K3 is normally empty). Lands are kept at
the K4 minimum; spare slots go to Last Stand (K5: further Last Stands / finders) ahead of extra lands.
USER 2026-12-24 (verbatim): *"Yes, it is important that K3 take the Saprolings produced by Last Stand into account for
the discards."* -- the discard runs after the Saproling tokens exist; the bucket must read that board.

Implemented 2026-12-24 (USER approved the buckets; commit 0e6c39eac, LFE prune 012656a2f):
- `LastStandProvider::DiscardSetPick` (new hook `DecisionProvider::DiscardSetPick`; `DiscardSetCandidates` /
  `ResolveDiscardSetFromHand` take an optional host, passed only by Last Stand's resolver) + `PutBackSingleCandidate`
  (the searched discard fan pruned to that one set). Lever `MTG_LS_DISCARD_KEEP`, heurarm slot `LS_DISCARD_KEEP`,
  DEFAULT ON; =0 restores the full searched fan. Human play and MTG_UNPRUNED keep every set. Lossy one-option prune;
  A/B owed.
- Verified: the discard runs after the token clause (ResolvePerLandTypeSpell clause order), so the Saprolings are read;
  the creature target's lethal damage is applied only after the discard, so K3 treats a lethally damaged creature as
  gone.
- Readings taken (USER may refine): K5 is UNCONDITIONAL ("focus the rest on Last Stand"); a finder counts only while
  it can still get a Last Stand (Bring to Light / Grim Tutor: one in the library; Glittering Wish: the sideboard copy
  still there); K3's creature list is the spec's (Dryad Arbor > a fetchland / land search whose search admits Arbor,
  i.e. Windswept Heath, Wooded Foothills, Nature's Lore, Krosan Verge, not Search for Tomorrow or Farseek > Dryad of
  the Ilysian Grove), so the wishable sideboard creatures (Qasali, Vexing Shusher, Ignis) are fodder; a land kept for
  K3 (Dryad Arbor, a fetchland) counts toward K4's land-drop quota; K4(b) = missing colours first (most colours
  covered, a land before ramp), then lands / ramp toward 5 mana, then the K4(a) land-drop quota; slots left after K7
  are filled by the least expendable fodder (the provider's PutBackRanking); Treasured Find (it can rebuy Last Stand
  from the graveyard) is fodder per the spec. Unit tests in test_laststand_sideboard.cpp.
- Measured (2026-12-24, one pooled batch, 2 threads, same binary): gi4 (seed 24005, d5 b20) buckets ON 1.65M units /
  453 s vs MTG_LS_DISCARD_KEEP=0 2.10M units / 502 s; SAME play digest (f810d8c8df8cbba3, win T5). The buckets cut
  ~22% of this game's units, but the discard set was NOT its main cost -- the game stays slow (1.65M units; at d3 b10
  it is still 1.51M), so its root cause is elsewhere (open). Sanity: 6 games d3 b10, 6/6 won, avg 5.17.
- LFE (012656a2f): smoke rows elementals d0/d3/d5 and elementals2hg d5 all byte-identical to the committed smoke GT
  (avg and digest), i.e. LFE plays as before group E.

## Stage 4 / cost (2026-12-24)

- Rebased onto origin a995b08f1 (clean), Release built.
- Probe: 20 games d5 b20 seed 24001, 4 threads (box contended by the other container): 20/20 won, avg 5.45,
  51.1 s CPU/game (gi4 377 s / 2.57M units; gi18 139 s). Hinata's committed worst cell is 53.6 s/game (d5 b30) --
  ~0.95x, not same-run, bottoming included; the 0.65x real-game bar is likely NOT met -> perf work before the suite.
- Stage 4 (analyze_deck, card scores 1000 games d5) running on cores 8-11:
  /workspaces/MagicDeckTester2/build/scratch/claude/laststand_stage4/ (err, rc, DONE).
- Owed: A/B of the lossy levers MTG_LS_LOCK_ONLY / MTG_LS_BTL_POLICY; smoke for the other decks' expected moves
  (Gods, Accomplished Alchemist, Dragons, Five Colour, Prevent Damage, Zombies, Bruna, Landfall Elementals); root-cause
  the slow games (gi4 repro: --seed 24005 --game-index 4 --games 1).

2d-bis (2026-12-24): `audit_card_costs.py` rc=2 (Scryfall 429 on 214 OTHER decks' cards; 662 compared, all match;
every Last Stand card was compared and matched). `audit_card_fields.py --update` refreshed the snapshot (1099 cards);
offline diff rc=0, all hard fields match; the 40 deck cards' printed oracle text matches Scryfall ahead of each bracket
note.

## Slow games: root cause (2026-12-24/25)

Repro cell d5 b20 (the probe's), single games on a Profile build, `MTG_RSS_CAP_GB` set, 1-2 threads.

**Mechanism (gi4 seed 24005, gi18 seed 24019).** Units sit in main-2 candidate lists (`la_cand`, rnest 1) inside
rollouts, on SLACK-0 turns (turn == the rollout's cutoff, before the horizon): gi4 74% of all units (1.22M of 1.65M),
avg ~150-330 candidates per list, multiplied by the land-search pin fans (Farseek / Search for Tomorrow / Nature's
Lore / Krosan Verge / Omen / Glittering Wish / Bring to Light casts). The kill-only identity (`MTG_LEAF_KILL_ONLY`) and
every other turn-edge prune stood down at EVERY node because Mind Sludge reaches the opponent's hand: the engine's
free-turn certificate reads the opponent's hand, so it never applies to this deck, `FreeTurnMayFollow` was always true,
and "a free turn may follow" disables kill-only, the last-ply fold, the edge folds and the winless certificate. Even
with kill-only armed (upper bound `MTG_FREE_TURNS=0`: -10% units) each armed turn still searched ~300 main-2 candidates,
because Last Stand kills in main 2 (no `PostCombatCannotKillOptIn`). About 80% of gi4's units are its 7 bottoming
trials (full games under the same search); the real game replays trial 1.

**Sound fixes (commit 972b1c248, default ON, per-job heurarm slots).**
1. `MTG_LS_LOCK_REACH`: `DecisionProvider::OpponentLockUnreachableThisTurn` (generic false), asked by
   `FreeTurnMayFollow` for hand-touching decks. LastStandProvider proves, over the reviewed 75, that head 1 ends its
   coming turn with a land and a nonland. Global Ruin and Mind Sludge are the only lock cards, each resolution needs
   at least 5 mana, and the proof splits into cases when M < 10. The reach audit now covers hand-touching decks.
2. `LastStandProvider::ProvenWinlessThisTurn` (Certificate Implemented): the opponent's life is above a combat bound
   plus a Last Stand drain bound, max over r of r x 2 x (lands + drops + M - 5r).
3. `MTG_KO_M2_WINLESS`: in a kill-only rollout turn, the searched main 2 returns the empty plan where the certificate
   proves no kill this turn (the per-state twin of `KO_M2_NO_REACH`). This is inert without (1).

| game | OFF units / s | ON units / s | digest |
|---|---|---|---|
| gi4 | 1,649,254 / 312 | 799,134 / 136 (lock reach alone 1,238,610) | f810d8c8df8cbba3 both |
| gi18 | 758,760 / 129 | 474,554 / 72 | c97d3cd580d7b7dd both |
| gi10 | 556,818 / 119 | 556,818 / 125 | 8705e9900b799296 both |

gi4's real game fell from 337K to 124K units, and its trials from 1.31M to 675K.

**Evidence.**
- OFF arm byte-identical to HEAD: the HEAD Release binary re-run gives 1,649,254 / f810d8c8df8cbba3. The earlier
  1,648,779 baseline predates `decks/Last Stand/Last Stand.profile.json` (card_scores), which the Stage-4 run wrote at
  23:17 and which every later run reads.
- `MTG_FREE_TURN_REACH_AUDIT`: UNSOUND=0 (833K checks on gi4 + gi18; 1.27M with gi10 on v2). Caveat: few real locks
  happen in these games, so the audit is a weak check. The proof itself is argued in the provider and unit-tested.
- `MTG_LEAF_KILL_ONLY_VERIFY`: 5,066 armed turns verified, MISMATCHES=0, bound_diff=0.
- Unit tests: test_laststand_sideboard 17/17 (the new case covers both proofs), test_free_turns 27/27.
- Other decks with a certificate (Beasts, EDF, Fungus, Gods, Maze's End, Snow; 3 games each at d3 b10, ko-verify on):
  `m2_winless=0`, digests and units identical across the arms.

**gi10 (seed 24011): nothing sound left.** The opponent's lands are all untyped (Brushland, Conservatory x2, Mariposa
Military Base), and it holds no land by T5. Global Ruin really can strip its board, so the lock is REACHABLE and the
stand-down is correct. The cost is the T3 ramp decision: 450K units, 25x its budget (the pass-1 overrun guard), 67%
`la_cand`, about 300K candidates. No bottoming trials.

**LOSSY proposals for the USER (not implemented).**
- (a) A provider width / class narrowing for the land-search pin fans (Farseek / Nature's Lore / Verge / fetch / Search
  for Tomorrow picks). This is the largest remaining multiplier in every slow game.
- (b) Narrow the beyond-horizon playout's fans.
- (c) Charge the greedy walk via a per-deck `SolveChargeWeightOptIn` (Snow uses W=16). This re-prices work and stays
  findable at large budget, but it moves play.
- Not proposed, only noted: a replay fold for the bottoming trial the real game repeats (it touches the mulligan
  machinery).

**Final probe (20 games, seed 24001, d5 b20, ONE pooled batch, 2 threads, both arms in the same run; box contended
at load ~29 on 24 cores; `build/scratch/laststand/slow/probe/`).**

| arm | won | avg turn | ms total (s/game) | units | of which bottoming trials |
|---|---|---|---|---|---|
| ON | 20/20 | 5.35 | 879,061 (44.0) | 4,708,807 | 2,483,939 (gi 3, 4, 9, 16, 18) |
| OFF | 20/20 | 5.40 | 1,186,911 (59.3) | 5,990,611 | 3,420,312 |

- The change is -21% units and -26% wall. 19 of 20 games are byte-identical. gi8 differs: T6 off, T5 on (the
  re-priced budget found a faster line).
- Real-game units: ON about 2.22M (111K/game), OFF 2.57M. Splitting the wall by unit share gives ON about 21 s per
  real game against the 34.8 s bar (0.65 x Hinata's 53.6 s). That is an estimate, not same-run Hinata.
- Slowest ON games:
  - gi4: 154 s, 799K units, 675K of them trials;
  - gi10: 134 s, 557K units, the real game only (the reachable lock, above);
  - gi16: 126 s, 702K units, 679K trials (OFF 676K units);
  - gi3: 103 s, 583K units, 543K trials;
  - gi18: 90 s.
- One free turn happened in both arms (free_avg 0.05). The reach audit saw it: 8.1M checks, 3.2M certified,
  UNSOUND=0.
- Old probe (4 threads, before the profile file existed): avg 5.45, 1,022,463 ms, 7.78M units. The same-run OFF arm is
  the comparator.

## Lossy-lever A/B (2026-12-25 02:10-03:09 UTC)
One pooled batch, binary = Profile build of 972b1c248 (same codegen as Release), 3 threads, `MTG_PGO=0 MTG_RSS_CAP_GB=12`,
60 paired games per arm, seed 26001 (held out from the 24001/24005 probes), d5 b20, profile attached (untracked Stage 4 profile).
Per-job heurarm flags; `MTG_LS_BTL_POLICY` is a process-static reader (DecisionProviders.cpp ~20484), not a heurarm slot,
so it could not be pooled and is NOT measured yet (needs a slot first).

| arm | avg win turn | total turns vs base | units | units vs base | ms (contended wall) |
|---|---|---|---|---|---|
| base (all ON) | 5.3333 | -- | 13,117,928 | -- | 2,316,575 |
| MTG_LS_LOCK_ONLY=0 | 5.3167 | -1 | 14,200,121 | +8.2% | 2,713,861 |
| MTG_LS_PRUNE_SIDE_REMOVAL=0 | 5.3167 | -1 | 12,617,818 | -3.8% | 2,241,809 |
| MTG_LS_DISCARD_KEEP=0 | 5.3333 | 0 | 15,828,961 | +20.7% | 2,163,579 |

All 60/60 won in every arm. Per-game outcomes were not recorded (no log_dir), so no paired se; a one-turn total difference
over 60 games is within noise. Reading: none of the three prunes measurably helps quality here; LOCK_ONLY and DISCARD_KEEP
save work (8% / 21% units), SIDE_REMOVAL does not (its off arm was cheaper on this sample). USER decides each.

## LOCK_ONLY paired A/B, 200 games (2026-12-25 ~07:00-11:55 UTC)
Same binary (Profile build of 972b1c248), one pooled batch, 3 threads, `MTG_PGO=0 MTG_RSS_CAP_GB=12`, seed 27001
(held out from 24001/24005/26001), d5 b20, profile attached, per-game outcomes via `--game-log-dir`.

| arm | avg win turn | units | thread ms (contended) |
|---|---|---|---|
| base (LOCK_ONLY ON) | 5.4600 | 81,929,627 | 14,011,657 |
| MTG_LS_LOCK_ONLY=0 | 5.4600 | 84,066,639 (+2.6%) | 18,849,307 (+34.5%) |

Paired: 192/200 identical, 4 faster with the prune OFF (gi 1, 23, 47, 63), 4 faster with it ON (gi 80, 91, 128, 142);
mean diff 0.000, sd 0.20. All 400 won.

Root cause of the 4 games the prune loses (replayed singly with traces, both arms reproduced): the arms diverge at
turn 1-3 land / ramp choices (fetch-vs-triome order, Farseek vs Nature's Lore), well before any lock decision, and the
OFF arm's faster win never casts Global Ruin or Mind Sludge nor fetches one with Bring to Light (all four win off
Bring to Light -> Last Stand). So the faster lines are lines the prune permits: the difference is the search's
early valuation shifting, not a line the prune makes unfindable. Verdict for the USER: quality-neutral, cheaper,
no lost line attributable to the prune. Recommendation: keep ON. USER decision.

## BTL_POLICY paired A/B, 200 games (2026-12-25 ~14:45-17:50 UTC)
`MTG_LS_BTL_POLICY` became a heurarm slot (4a243446c, default unchanged). Release build of 4a243446c, one pooled batch,
3 threads, `MTG_PGO=0 MTG_RSS_CAP_GB=12`, seed 27001 (same seeds as the LOCK_ONLY A/B), d5 b20, profile attached.
The base arm reproduces the LOCK_ONLY run's base exactly (digest 9bb4db057a0189f0, all 200 per-game lines equal): the
slot is play-neutral at its default.

| arm | avg win turn | units | thread ms (contended) |
|---|---|---|---|
| base (BTL_POLICY ON) | 5.4600 | 81,929,627 | 15,083,457 |
| MTG_LS_BTL_POLICY=0 | 5.4800 | 95,361,955 (+16.4%) | 18,574,335 (+23%) |

Paired: 184/200 identical; policy ON faster in 10 (gi 11, 76, 91, 106, 113, 120, 142, 147, 171, 176), OFF faster in 6
(gi 22, 23, 70, 125, 170, 197); mean diff +0.02 turns for OFF, sd 0.28. All 400 won.

The 6 games OFF wins faster (replayed singly with traces, all reproduced): the arms diverge at turn 1-3 (land drop,
Glittering Wish vs a ramp spell, Omen vs Farseek, Grim Tutor vs Nature's Lore), before any Bring to Light decision in 5
of 6; gi 170 never casts Bring to Light in either arm. OFF's Bring to Light picks are Last Stand (converge 5), Grim Tutor
and Search for Tomorrow (both converge 3, i.e. Last Stand not castable: policy case 3 admits them). So every faster line
is one the policy permits; the losses are search-valuation noise, not a pruned line. Verdict for the USER: the policy
is better overall (-4 game-turns net over 200) and 16% cheaper in units, no lost line attributable to it.
Recommendation: keep ON. USER decision.

## USER decisions (2026-12-26)
- **`MTG_LS_LOCK_ONLY` and `MTG_LS_BTL_POLICY` stay ON (USER).** Verbatim: *"If I'm not misreading anything these seem
  like improvements even if LOCK_ONLY is somewhat minor. In that case we'll keep them on."* (Data: the two 200-game
  paired A/Bs above. LOCK_ONLY OFF = same average at +2.6% units. BTL_POLICY OFF = +0.02 turns at +16.4% units.)
- **Cost bar shape (USER, all decks).** Verbatim: *"I guess comparing play settings of the deck to play settings on
  Hinata is the primary thing. They don't need to be the same settings, but what we ship for the deck."* The 0.65x
  real-game check compares Last Stand at its shipped play setting with Hinata at Hinata's shipped play row.

## Stage 5 (2026-12-26)

### Rebase onto origin f6dc498ef
- `laststand-analysis` (35 commits) rebased onto origin/phase-1-2-deck-analyzer f6dc498ef (122 new upstream
  commits; was a995b08f1). Conflicts resolved by keeping BOTH sides, none semantic: `cards.json` (the cipher cards vs
  the Last Stand group A/D cards, both appended), `DecisionProviders.cpp` provider routing (`cipher` and `last_stand`
  are disjoint signatures, both kept, cipher first), `TurnSolver.cpp` / `EffectHandler.cpp` resolve tails (Decimate /
  Merciless Eviction resolvers placed before the cipher effect+encode in both, lockstep; no card carries both),
  `HeuristicArm.h` (upstream's PAY_REFINE_UNTAP_COVER / LINE_PAYER_ATTACK / LINE_PAYER_ATTACK_ROLLOUT slots first,
  then the LS_* slots, enum and name table in the same order), `scryfall_reference.json` (three-way JSON merge, no key
  conflicted). No GT file touched.
- **The rebase replayed engine changes (122 upstream commits), so every Last Stand measurement above (probes, slow-game
  units, the A/Bs) predates it.** Numbers below are on the rebased tree.

### Cost check (suite_gate.py --probe, 2026-12-26/27)
One pooled batch, rebased Release binary (src = 3bd21f619), 1 thread (taskset, box shared, CPU cap), `MTG_RSS_CAP_GB=12`,
60 games per deck in six interleaved 10-game blocks (seed 28001+10b, game_index 10b), Last Stand at its shipped setting
(no value_play block: d5 b20, profile attached), Hinata at its shipped play row (profile owns the depth, b30).
Scratch: `build/scratch/claude/laststand_s5/probe/` (m.json, stdout, err).

| deck | games | units/g | bottom units/g | REAL units/g | ms/g | bottom ms/g | REAL ms/g |
|---|---|---|---|---|---|---|---|
| Last Stand d5 b20 | 60 | 312,615 | 174,945 | 137,670 | 51,075 | 30,582 | 20,493 |
| Hinata d5 b30 | 60 | 42,874 | 0 | 42,874 | 7,490 | 0 | 7,490 |

**GATED (units): 3.211x Hinata -- FAIL against the 0.65x bar.** ms (reported): 2.736x. Wall per unit: Last Stand
148.9 us, Hinata 174.7 us. To pass, Last Stand's real-game work must fall to about 27.9K units/game (-80%). Per the
rule this is the FIRST goal, ahead of the mulligan profile and the value leaf: search and per-node performance only,
never mulligan/keep policy or play settings. The earlier "~21 s per real game vs a 34.8 s bar" estimate is void: it
used a stale Hinata number (53.6 s/game) and predates the 0.65x real-game rule; same-run Hinata is 7.5 s/game.
Bottoming (excluded) is 56% of Last Stand's units: the deck has no keep table yet, so every mulligan plays out each
bottom candidate as a full game.

## Claude-play sweep
- commit: `3bd21f619` (binary built from it; the fixes below landed after)
- seeds: base 52000 (seed 52000+k, game index k, k = 0..15) games: 16; driver: 16 Claude (Opus) agents, one per game;
  flag verification by a separate Opus agent; benchmark = the shipped search d5 b20 on the same games (one batch).
- flags: 0 unresolved
- AI vs Claude win turn: equal in 9 (g0 6, g1 5, g2 6, g5 5, g7 5, g9 6, g12 5, g13 5, g15 5); AI faster in 5 (g6 5 vs
  6, g8 5 vs 6, g10 6 vs 7, g11 4 vs 6, g14 5 vs 6: clairvoyance through shuffles, Global Ruin / Mind Sludge free-turn
  locks, a mulligan to 5); Claude faster in 2 (g3 4 vs 5, g4 7 vs 9, below).
- Flag 1 CONFIRMED + FIXED (c2ba1f27c): a dead Saproling token stays in the graveyard vector, and Treasured Find
  (Glittering Wish) could target and regrow it (castability, search candidates, human chooser, PerformTutor). Every
  graveyard tutor walk now skips tokens. Same commit: `Card::IsTokenNumber` treated wished sideboard cards (200000+) and
  the companion (300000) as tokens; the wish / companion bands are now excluded (delve count/payment, dominance delve
  fold, Lurrus / reanimator death checks use it too). Unit test in test_laststand_sideboard.cpp. Open, same class, not
  reachable here: `PutWindowNumbers` / `CastPutACardPermanent` (TurnSolver.cpp ~44435) still use number < 1000.
- Flag 2 CONFIRMED + FIXED (c2ba1f27c): Search for Tomorrow's {G} suspend offered (Prismatic Omen in hand widens the
  colour gate) on a W/B-only board; `ApplySuspend` failed silently, so the human menu labelled it not_verified and
  re-offered it every frame. It now reports the failed payment as a drop (`known_drops`); autonomous play unchanged.
- Flag 3 CONFIRMED + FIXED (6898557e7): the Ignis Scientia dig prompt said "into your hand"; the land enters tapped.
- Flag 4 DISMISSED: `--validate-line` cast=/act= keys are a set by design; order is `seq=` (skill note e4629ccc5).
- Dismissed non-flags: no discard prompt once the opponent is already dead (game over); display cap hiding plans.
- **g4 (AI T9, Claude T7): a completeness defect, line unfindable at any budget.** Dryad Arbor always attacks and taps
  the mana main 2 needs: the deck uses `PlaysOnlySecondMain` without `ClassifiesMainPhases`, so
  `CollapsedMainActive`/`MainPhaseFilterActive` (TurnSolver.cpp ~44601) is false and the searched attack-vs-hold branch
  for mana creatures (`DorkAtkContestedKindBase`, DecisionProviders.cpp ~10684) returns kind 0: all 168 attack nodes
  never consider holding. b400 and b0 from Claude's T6 board still give T8. `MTG_PHASE_CLASSIFY=1` makes the hold fire
  (T6 board -> T7), but the full game stays T9 because `Main2SpendsCreatureMana` (~10609) counts only battlefield
  sources, not the main-2 land drop still in hand. Proposed SOUND widening (adds a searched option, picks nothing): in
  `DorkAtkContestedKindBase` use `CollapsedMainActive(s) || ProviderMain2Only(s)` for the hold direction, and make
  `Main2SpendsCreatureMana` count the deferred land drop when `Main1LandDropFolded` applies. Check Hinata (also
  PlaysOnlySecondMain) for mana creatures first. NOT implemented yet (play change: needs the play-change validation).
- **g3 (AI T5, Claude T4): the T1 Search for Tomorrow suspend.** b20/b100/b400/b2000/b10000 all T5 (units identical
  from b2000: the budget stops binding), b0 T4 -- found via the lazy leaf (leafless in-window probe, gated to unlimited
  budget unless `MTG_LAZY_LEAF_BUDGETED=1`; with it b100+ give T4). The leafless probe proves an in-window T4 kill the
  completed rollout-leaf search does not commit to: by the USER's rule (a second search helping by reconsidering is a
  bug in the first) this is a rollout-leaf search defect to root-cause (dump the T1 root suspend-vs-not at b2000).
  Hand-off after Claude's T1 is plain starvation (T4 from b2000).

### verify_deck.py (2026-12-27, binary at c2ba1f27c, 2 cores)
| gate | result |
|---|---|
| coverage | PASS (40/40 full) |
| card_costs | PASS (Scryfall, deck cards) |
| card_fields | PASS (1107 cards; 24 allowlisted) |
| clause_ledger | SKIP (not built; disclosed) |
| regression_tiers | FAIL -- not in the suite (blocked: the cost gate above fails at 3.21x) |
| viewer | first run FAIL: HARD MISS "Bring to Light: expected 'tutor'". TOOL defect: the engine emits every tutor pick as JSON type `tutor_etb` (WriteTutorDecisionJson); the group-C auditor line expected `tutor`, which no binary can emit. Fixed in scripts/audit_viewer_decisions.py; re-run: "All expected viewer decisions surfaced. 5h PASS." |
| viewer_wiring | PASS (8 types) |
| mismatch | PASS (0 nonconv, 0 fd-diverge; seeds 7001/8001 x 60, both arms) |
| play_invariants | first run FAIL: "unknown decision type 'keep_land'". TOOL defect: Global Ruin's keep_land shares the bounce writer (heuristic_default) but was missing from KNOWN_TYPES. Fixed in scripts/play_invariants.py; re-run: 8 games / 360 decisions, all hard invariants hold. |
| claude_sweep | PASS (16 games, 0 unresolved) |
| suite | FAIL -- not a case (same block as regression_tiers) |
| provider_policy | PASS |

Remaining for "analyzed": the cost gate (perf, first goal), then the suite rows (all three tiers) and their GT.

## Stage 6 (2026-12-27)

### Other-deck smoke (full, 2 cores, binary e4a462bbc; 4h42m makespan)
`MTG_PGO=0 THREADS=2 taskset -c 22,23 bash test/regression.sh --smoke` from this worktree: **318 passed, 4 failed, all Gods**
(d0 8.776 -> 8.817 with 24/1000 games changed, 18 of them newly unwon; d3 digest only; d5 5.80 -> 5.70, gi4 6 -> 5; 2HG d5
digest only). Every other expected mover (Accomplished Alchemist, Dragons, Five Colour, Prevent Damage, Zombies, Bruna,
Landfall Elementals, the IsTokenNumber wish/companion change) reproduced ground truth exactly.

**Root cause: a DEFECT in the discard-set fold (41cc01826), now fixed (7b011f41d).** `MTG_DISCARD_SET_FOLD=0` reproduces
the d0 row's ground truth on all 1000 games. The fold was meant to remove ORDER only, but it changed the DEFAULT (candidate
0): `DiscardSetCandidates` ranks a class at its best member, so gi171's T4 Faithless Looting on Replenish x2 + Forest +
Magus of the Bazaar discarded both Replenish copies, where the ordered route's per-card default
(`GodsProvider::PutBackRankingPerCard`) discards one spare Replenish and Magus. Gods also prunes the put-back fan to one
candidate (`PutBackSingleCandidate`), so candidate 0 is every Gods discard at every depth, plus every rollout and the d0
runner. The fold route now passes the ordered route's candidate 0 and the unordered list rotates that class multiset to the
front (same list, same width). With the fix all four Gods smoke rows reproduce ground truth exactly (d0 1000/1000 games;
d3 / d5 / 2HG digests f48a79a9 / 7f1043bd / 77ada84b). Unit test: test_gods_coliseum.cpp. So the smoke has NO intended
other-deck movement left from this branch; the earlier "Gods expected movement" note was the defect.

## Stage 7 (2026-12-27, S7; scratch `build/scratch/claude/laststand_s7/`)

### Unit tests (full `mtg-test`, built at 7b011f41d + the g4 WIP 323bef311, 1 core)
5488 cases: **5486 passed, 2 failed**. The new Gods default-preservation test (test_gods_coliseum.cpp) PASSES.
* `test_pirates_provider.cpp` routing table: `decks/` holds 85 folders, the table pinned 84 -- Last Stand had no entry.
  Added `{"Last Stand", "LastStand"}` (this branch's own omission).
* `test_tier2_overflow.cpp:116` "concurrent per-thread stores ... the budget did bind" (`refused > 0`): fails on 1 AND 2
  cores. The test assumes 8 threads overlap; one thread's own peak is 7 rounds x 200 x 37 B = 51.8 KB < the 64 KB pool,
  so with little real concurrency nothing is ever refused. Not touched by this branch (Tier2Overflow unchanged since
  c657a8ad4); a concurrency-dependent test under a 1-2 core affinity, not a defect here. Owed upstream: make the test
  force overlap (a barrier) rather than rely on the scheduler.

### g3 root cause (T1 Search for Tomorrow suspend found only at b0)
`MTG_IDPROJ_TRACE` + `MTG_P16_TRACE` at d5 b2000 (seed 52003 gi3, binary 7b011f41d+g4): the T1 decision's heuristic
ladder ran **pass 1 = 18,125 units (win 5), pass 2 = 855,708 units (win 5, 854,842 of them leaf units = 99.9%)** and
then the start gate refused pass 3 (`cd=2`, limit 1.8M): pass 2 cost 47x pass 1, so the extrapolated pass 3 is ~40M
units, beyond b10000's 9M too -- which is why b2000..b10000 are byte-identical. The T4 kill (suspend T1, land off
suspend T3) is in-window only at depth 4. The leafless lazy probe (unlimited budgets; or `MTG_LAZY_LEAF_BUDGETED=1`)
finds it because a leafless pass costs no rollouts: d5 b100+ with LLB = T4, b2000 LLB game 23 s vs 182 s.
**Verdict: valuation/allocation within budget, not a completeness gate.** Nothing refuses the line: at unlimited budget
the ladder (or the lazy probe) reaches depth 4. No second search is involved at a finite budget. The cost is the leaf:
Last Stand's rollout policy (a depth-1 SolveWithLookahead per playout turn) is what makes pass 2 cost 47x pass 1 --
the same cost the census below names. The existing remedy is `MTG_LAZY_LEAF_BUDGETED` (default OFF fleet-wide, a play
lever: re-allocates a finite budget, inert at unlimited) -- measured below as a USER decision.

## Stage 8 (2026-12-27, S8; scratch `build/scratch/claude/laststand_s8/`)

### g4 A/B (60 paired games, seed 29001 gi 0.., d5 b20, 1 core)
Old arm `mtg_e4a` (e4a462bbc) vs new arm `mtg_fix1` (7b011f41d discard-set fold fix + the g4 main-2 hold, 323bef311):
avg **5.4000 -> 5.3833** (sum of win turns 324 -> 323). One game moved: gi 34, T7 -> T6. **No game slower**, so no
d8 b0 recovery is owed. Units: total 30.24M -> 31.38M; bottoming 24.03M -> 24.81M; real (non-bottoming) 103.5K ->
109.5K/game (+5.8%, the wider hold search plus the discard fix). Wall 7,134 s -> 5,535 s (contended box, ms only beside).
Passes the adoption bar (net <= 0, every slower game recovers -- there are none).

### Pirates routing unit test
Rebuilt `mtg-test` at 5dd448981: `-tc="Pirates routing*"` 2/2 cases, 179/179 assertions pass. The other S7 failure
(test_tier2_overflow.cpp:116, concurrency-dependent, untouched by this branch) stands as pre-existing.

### g4 T2: why the hold did not fire (MTG_DORK_ATK_WHY on 5dd448981, seed 52004 gi4 d5 b20)
T2 board: Dryad Arbor untapped, Overgrown Tomb in hand, drop open. Print: `m2spend total=1 creature_src=1 deferred=0
spend=0 noncreature=0` -> kind 0. `DeferredLandDropSource` tested `c.IsLand()` on the HAND card, and a hand card in a
real game is a name-only placeholder with an empty type mask, so no land in hand ever counted (the 323bef311 widening
was dead in real play; it fired only in states with a real Card). Fixed: read through `ZoneCard(c)`.

### Pin-blind fold: built, verified sound, NOT adopted (yield ~0.4%)
The S7 dup census named `PL[tutor] SAMEACTS` / `PL[lsearch] SAMEACTS` as most post-apply duplicates. Built a pre-charge
identity fold (`PinBlindFold`, SummitTwinFold's shape): a tutor-index or in-plan land-search variant whose base's apply
was clean (EtbcFold's witness: no unit, no breakpoint, no truncation...) and observed no value of the varied pin
(a `tutorpin::Witness` armed on the apply's ScriptedTutor depth; `g_in_plan_ls_count` unmoved) is declined before its
la_cand unit. `MTG_PIN_BLIND_FOLD_VERIFY=1` on 52003 gi3 / 52004 gi4 (d5 b20): **verify ok 189 + 1,728, MISMATCH 0**
-- sound -- but of 30,552 / 387,629 matched variants only those 1,917 had a clean base. The rest: base reached a
breakpoint (30,338 / 279,970) or read the pin (0 / 105,931 -- the tutor resolved and the pin clamped onto the same
card). 52004 scores 475K la_cand units (85% of its units), so the fold would remove ~0.4% of them, against a Build pass
that hashes every list entry. Not worth landing as is; patch kept at `logs/laststand/s8-pin-blind-fold.patch`.
**Why a breakpoint blocks it:** at a breakpoint the live pin is captured (`bp_capture->pin_tutor`, the land-search
cursor) and restored on resume, so a variant's continuations can steer a tutor / land search the base's cannot --
not provably the same subtree. The variants the post-apply dedup drops as duplicates therefore may carry distinct
continuations (open question, not chased: does the dedup drop a variant's breakpoint continuations along with it?).
A breakpoint-aware version would need the identity "variant k's continuations == the base's continuation fanned on
the same axis", which is not established.

## Stage 9 (2026-12-27, S9; scratch `build/scratch/claude/laststand_s9/`)

### LLB A/B: MTG_LAZY_LEAF_BUDGETED on vs off (binary laststand_s6/mtg_fix1 = cf53344af play, 1 core) -- USER decision
Same binary both arms; OFF arm = `laststand_s6/ab_g4/new.*` / `hin.out`, ON arm = `laststand_s8/llb/`.
| row | off avg | on avg | off units | on units |
|---|---|---|---|---|
| Last Stand d5 b20, 60 paired (seed 29001 gi 0..) | 5.3833 | 5.3833 | 31,381,358 (bottom 24,810,981) | 22,471,617 (bottom 17,075,386) |
| Hinata smoke d3 (50) | 5.4400 | 5.4400 | 3,016,937 | 3,016,937 (digest identical) |
| Hinata smoke d5 (100) | 5.4000 | 5.4000 | 8,948,762 | 8,948,762 (digest identical) |
| Hinata 2HG d5 (25) | 5.2800 | 5.2800 | 1,370,497 | 1,370,497 (digest identical) |
Last Stand: no game changed its win turn (19 of 60 digests moved; sum of win turns 323 = 323), so no d8 b0 recovery
is owed. Real units 109.5K -> **89.9K/game (-17.9%)**; mulligan bottoming -31.2% (bottoms are full-game playouts and
take the lever too); free_avg 0.1667 -> 0.1500. Hinata is byte-identical at every row (the probe never fires there, or
fires and changes nothing). The lever is fleet-wide and default OFF, so its default is the USER's call; a fleet A/B over
the decks it moves is still owed.

### g4-fix A/B (399112cdb vs cf53344af play; 60 paired, seed 29001 gi 0.., d5 b20, 1 core)
New arm `laststand_s8/mtg_pbf` with `MTG_PIN_BLIND_FOLD=0` (= HEAD play), old arm `laststand_s6/ab_g4/new.*` (mtg_fix1).
avg **5.3833 -> 5.4000** (sum 323 -> 324), 4 digests moved, one game slower: **gi40 T5 -> T6**. Units total 31.38M -> 31.24M;
real 109.5K -> 110.0K/game; bottoming 24.81M -> 24.65M. gi40 is a MULLIGAN-BOTTOM divergence, not a play one: the
mulligan to 5 bottoms Dryad of the Ilysian Grove + Prismatic Omen on HEAD where cf53344af bottomed Grim Tutor + Prismatic
Omen (the no-keep-table bottoming plays each candidate out as a full game at play settings, so any play change can move
it). Old line: T3 Dryad, T4 Bring to Light, T5 kill. HEAD line: T3 Grim Tutor, T4/T5 Bring to Light x2 + Omen + Glittering
Wish -> Last Stand T5 leaves opp at 1, attack T6. Recovery check: d8 b0 with the bottoming rollouts pinned to d5 b20
(MTG_BOTTOM_EVAL_DEPTH=5 MTG_BOTTOM_EVAL_BUDGET=20, so the kept hand is HEAD's) -- see below.

### 52004 gi4 on HEAD (d5 b20, MTG_DORK_ATK_WHY=1)
T2 `m2spend total=2 creature_src=1 deferred=1 spend=2 noncreature=1` -> the hold direction now fires (was deferred=0).
The search still attacks with Dryad Arbor at T2 and the game is still unwon (Last Stand T8 leaves the opponent at 1). Land-
light opener (Dryad Arbor + Overgrown Tomb; no land T3). Larger budgets: below.

**gi40 recovery (d8 b0, HEAD binary, bottoming pinned to d5 b20):** same kept hand (Dryad + Omen bottomed), **wins T5**
(T5 Nature's Lore, Bring to Light, Glittering Wish -> Ignis Scientia, Farseek, Omen, Last Stand). So the one slower game
recovers. The aggregate is +1 on 60 games, from a bottoming divergence that the fix's play change pushes into the
bottoming playouts. The fix makes the g4 hold (a searched completeness option) exist at all in real play, so it stays
committed (399112cdb); a larger held-out sample would settle the sign.

### LLB fleet screen (MTG_LAZY_LEAF_BUDGETED=1, HEAD binary `laststand_s9/mtg_head`, 1 core)
Every searched smoke job (240 jobs: d3/d5, standard + 2HG), first 6 games each (1,437 games), LLB ON, per-game digests
against the committed `test/gt_logs` (which the S6 smoke showed this branch reproduces off-LLB, Last Stand aside).
**98 games moved (6.8%), 25 changed win turn: 15 slower, 10 faster, net +6 turns (worse).** Slower: Buyback x3 (+4),
Cipher x4, Mill x2, Elementals 2HG, Firebreathing 2HG, Martyr 2HG, Prevent Damage, Storage Lands, Walls 2HG. Faster: Maze's
End x3, Gods x2, Keep Mana x2, Walls x2, Firebreathing d3. Hinata identical. Screen only (6 games/job, no d8 b0 recovery
run): together with Last Stand's -17.9% real units at an unchanged average it is input to the USER's decision on the
lever's default; a held-out A/B on the moved decks is the next measurement if the USER wants it pursued.

### MTG_ROLLOUT_TUTOR_NARROW (new, DEFAULT OFF, lossy playout-policy lever) -- probe
The three tutor axes (resolve-mode index axis, name axis, per-cast named axis) had no tail-rollout gate, unlike the
land-search and look-top fans MTG_ROLLOUT_FAN_NARROW already narrows beyond the horizon. The lever skips them under the
same `t_rollout_narrow` scope (beyond-horizon rollouts only; every in-window enumeration and the d0 runner are untouched,
and the caches already fold the scope into their keys). Probe, 5 dear games, d5 b20, `laststand_s9/rtn1/`:
| game | off wt / real units | on wt / real units |
|---|---|---|
| 52003 gi3 | 5 / 303,702 | 5 / 266,540 (digest identical) |
| 52004 gi4 | unwon / 556,500 | unwon / 446,945 (digest identical) |
| 28042 gi41 | unwon / 1,950,916 | unwon / 1,847,348 (digest identical) |
| 28036 gi35 | 7 / 294,014 | **6** / 118,060 |
| 28021 gi20 | 6 / 924,515 | 6 / 474,517 |
Real units 4.03M -> 3.15M (-21.7%). 60-game paired A/B (seed 29001 gi 0.., vs the g4fix arm) running: `laststand_s9/rtnab/`.
Lossy (it changes the leaf value the search reads), so its default is the USER's decision after the A/B.

**60-game A/B (`laststand_s9/rtnab/`, lever ON vs the g4fix arm = HEAD play):** avg **5.4000 -> 5.3833** (sum 324 -> 323):
gi40 T6 -> T5, gi59 T6 -> T5, gi52 T5 -> T6; 16 digests moved. gi52 recovers at d8 b0 (lever on, bottoming pinned d5 b20):
T5. Units: total 31.24M -> 31.07M (-0.5%); bottoming 24.65M -> 24.11M (-2.2%); **real 110.0K -> 116.0K/game (+5.5%)**.
So the probe's -21.7% on five dear games does not carry to the sample: Last Stand's decisions are largely BUDGET-BOUND
at b20 (18,000 units per decision at 900 units/ms; ~110K real units/game is about six full budgets), so a cheaper
rollout buys more search inside the same budget instead of fewer units. As a quality lever it is net -1 on 60 games with
the one slower game recovering, i.e. it passes the bar; as a cost lever it does nothing for the gate. Default stays OFF:
the USER's decision (lossy playout-policy change, fleet-wide; a screen of the other tutor decks is owed before any
default change).

### Where a Last Stand decision's units go (MTG_P16_TRACE, HEAD, seed 29002 gi 1..8, d5 b20; Hinata b30 same seeds)
`laststand_s9/p16/`, aggregator `laststand_s9/p16agg.py`. Last Stand: 103 searched decisions (bottoming playouts
included), 2.16M units; Hinata: 28 decisions, 0.43M units (53K/game; Last Stand real 121K/game on these 8).
- **The first pass is the cost unit.** In 43 of 103 Last Stand decisions the ladder's FIRST pass (H1, depth 1) alone
  exceeds the 18,000-unit budget, and those decisions hold 1.45M units (67%). Up to 139,645 units (7.8x the limit) for one
  completed d1 pass. Deepest completed pass: d1 in 84 decisions, d2 in 16, d3 in 3 (never d4/d5).
- **44% of all units are spent past the limit** (956,659 of 2,155,117) -- the completing pass overshooting, which the
  ladder keeps (the 25x guard only rolls back a pass past 25x).
- **79% of units are horizon-rollout (leaf) units.** Hinata: all X passes, deepest completed d1-d4, 5 of 28 decisions
  bound.
Consequence for levers: a decision whose first pass overshoots stops after it, so a cheaper ROLLOUT (or fewer root
candidates at d1) reduces units 1:1 there; a decision with budget left after a pass reinvests the saving in the next
pass. The gate gap (about 3x) is roughly "one d1 pass costs several budgets". Next census: for the overshooting first
passes, root candidate count x units per rollout, and which rollout-policy axis dominates (MTG_BB_AXIS_CENSUS,
`laststand_s9/axc/`, running at handoff time).

### Gate re-measure (HEAD 399112cdb play, `laststand_s9/gate/`, one interleaved batch, 1 core)
Last Stand d5 b20 and Hinata b30, blocks of 10 at seed 28001+10b, gi 10b, b = 0..9 (100 games each).
| | avg | real units/game | real ms/game |
|---|---|---|---|
| Last Stand | 5.39 | 132,162 | 26,481 |
| Hinata | 5.40 | 51,455 | 11,774 |
**2.568x units** (2.249x ms beside; contended box). Bar 0.65x. Blocks 0-5 (S5's seeds): Hinata 42,874 (byte-identical to
S5), Last Stand 149,996 (S5 137,670; +9% from the g4 hold and its fix) -> 3.499x; blocks 6-9: 1.639x. Heavy-tailed on
both decks, so the 100-game figure is the one to carry; bottoming 29.9M units (excluded).

### MTG_ROLLOUT_TUTOR_NARROW per-game units (`laststand_s9/pg/`, 60 one-game jobs per arm, mtg_rtn)
The OFF arm reproduces the pooled g4fix batch on all 60 digests (so the lever-off binary plays exactly as HEAD, and
one-game jobs play exactly as the pooled batch); totals equal the batch A/B (real 6,597,463 -> 6,961,463, +5.5%).
**Same-digest games (44): real units 4.571M -> 4.174M (-8.7%).** Diverged games (16): 2.026M -> 2.787M (+37.5%), carried
by a few games whose play moves into a costlier line at the SAME win turn (gi51 12.7K -> 397K, gi30 64K -> 398K, gi10
33K -> 276K, against gi48 329K -> 59K, gi0 226K -> 41K). So on fixed play the lever saves about 9%; across a sample the
play divergence it causes dominates the unit total, both directions. Per-game Last Stand cost is extremely heavy-tailed
(12.7K to 413K real units for one game at d5 b20), which also makes 60-100 game gate figures noisy (blocks 0-5 vs 6-9:
3.50x vs 1.64x).

**52004 gi4 d5 b400 (HEAD):** wins **T8** (b20: unwon). T2 Arbor still attacks; T3 Arbor HELD and Prismatic Omen cast
(the hold now in use); T5 Glittering Wish, T6 Vexing Shusher, T8 Last Stand for 12. Claude's line was T7, so a T7 line is
still not found at b400; d5 b0 running (`laststand_s9/g4big/`).
**52004 gi4 d5 b0 (HEAD):** also **T8** -- the T7 line Claude found is not findable at d5 even at unlimited budget, so a
completeness gap remains (next agent: compare Claude's choices string, s6-handoff line 18, against the b0 game log turn by
turn and find the first decision whose searched menu lacks Claude's option).

## Stage 10 (2026-12-27, S10; scratch `build/scratch/claude/laststand_s10/`)
- **eb6305887** deleted `MTG_ROLLOUT_TUTOR_NARROW` (S9 measured it is not a cost lever: real units +5.5% on 60 games;
  an agent's own dead default-OFF lever is deleted). Play unchanged (it was default OFF).
- **5a88154a3** (validated in Stage 11 below): (1) the **tutor unread-pin fold** (`MTG_TUTOR_UNREAD_FOLD`, default ON,
  sound identity fold, `src/ai/TurnSolver.cpp` namespace `tutunread`): a lazily held kFanTutorRun clone (its base with
  only `tutor_choice` changed) is skipped before its la_cand charge and copy when the base's apply read the tutor pin
  zero times and reached no breakpoint; `_VERIFY=1` applies every folded clone anyway and counts post-apply key
  mismatches. (2) **Main2SpendsCreatureMana completeness fix** (`src/ai/DecisionProviders.cpp`): the hold trigger's
  spend is the max subset sum of hand MVs <= sources, not the cheapest-first prefix.
- **52004 gi4 d5 b0 (HEAD before the fix): T8**, same as b400 (T2 Arbor attacks; T3 Omen; T5 Glittering Wish ->
  Vexing Shusher; T8 Last Stand).
- **Claude-line walk** (choices `1,1,-1,-1,0,1,-1,-1,1,9,-1,-1,2,-1,-1,0,2,-1,-1`, --choices-then-auto from the first k
  choices, d5 b20, pre-fix binary): k=4 (T2 start) unwon; k=8 (T3) T8; k=12 (T4) T8; k=15 (T5 start) T8; **k=17 (after
  Claude's T5 Ignis Scientia) T7**; k=19 T7. The decisive decision is **T5**: Claude holds Dryad Arbor and casts Ignis
  Scientia (digs Urborg), T6 Grim Tutor, T7 Last Stand; the search swung the Arbor (taps the 3rd mana). A
  **completeness gap, not valuation**: `MTG_DORK_ATK_WHY` at T5 read `m2spend total=3 creature_src=1 spend=2
  noncreature=2 cands=7` -- hand MVs 2,2,3,3,5,5,5, the cheapest-first prefix took one 2-drop and stopped (2+2 > 3), so
  spend 2 <= 2 and the kind-2 hold was never searched, although a single 3-drop spends 3. k=15 at d5 b0: T8 (the
  trigger is budget-independent).
- **Census of the overshooting first pass** (seed 29003 gi2, d5 b20): every d1 pass's root has ONE main-1 candidate
  (`<pass>`); the T3 decision (139,645 units, 7.8x budget) is the main-2 scan (~120-200 candidates) x one horizon rollout
  (~650 units) each, and each rollout's next turn is a ~285-candidate `SolveWithLookahead` list (323 lists, 91,956
  candidates in the game). Unit sites (game 217,869): la_cand 42%, rollout_step 33%, la_bp_wave 22%, fs_main2 0.3%.
  Post-apply duplicates 21.9% of list candidates, already TT-served (`MTG_CAND_DEDUP=1` inert); biggest class PL[tutor]
  SAMEACTS 10,143 (the fold's target). Fold yield bound <= ~4.6% of units: NOT a gate lever. The gate gap is root
  breadth x per-rollout cost; see `docs/design/first-pass-budget-staging.md` (design only, USER decision).

## Stage 11 (2026-12-27/28, S11; scratch `build/scratch/claude/laststand_s11/`)
- **Rebuilt** 5a88154a3 (fold + trigger fix) -> `laststand_s11/mtg_new`. Base arm = `laststand_s10/mtg_base`
  (89a91a0f8 = HEAD~ play; the only src diff to HEAD~ is the deleted default-OFF lever).
- **Fold verify** (`MTG_TUTOR_UNREAD_FOLD_VERIFY=1`, seeds 29001-29004 incl. the census game 29003 gi2, d5 b20):
  `bases_recorded=1,291,801 fp_refused=720 | verify checked=139,803 MISMATCH=0`. Sound; default ON stands.
- **52004 gi4 Claude-line handoffs on mtg_new (d5 b20)**: k=4 (T2 start) **T8** (unchanged); k=8 (T3) **T7** (was T8);
  k=12 (T4) **T7** (was T8); k=15 (T5 start) **T7** (was T8); k=17 T7. From Claude's T5 board the search now HOLDS
  the Arbor (no T5 attack) and wins T7: T5 Krosan Verge (main 2), T6 Ignis Scientia, T7 Bring to Light -> Last Stand
  (on the free turn 7). Not Claude's exact line (Ignis on T5) but the same turn: the trigger gap is closed.
  T2 is still worse (k=4 T8 vs Claude T7); its d8 b0 check is queued (`laststand_s11/chain1t.sh`).
- **A/B fold+trigger vs HEAD~ (one manifest, both arms; 1 thread each)**: Last Stand d5 b20 100 games (seeds 28001+,
  the gate's blocks) + Hinata gate 100 + the smoke d>0 jobs of the 22 suite decks holding a mana dork (the decks
  `Main2SpendsCreatureMana` can move): **4,990 games, 3 moved digests, 0 slower, net 0 turns on EVERY deck**.
  Moved: Last Stand b2 gi20 (T6=T6), b7 gi71 (T6=T6), FiveColour smoke d3 gi30 (T5=T5). No d8 b0 recovery needed.
  Last Stand avg 5.39 = 5.39; real units 13.216M -> 12.701M (**-3.9%**, the fold). Non-Last-Stand real units
  95.76M -> 95.93M (+0.18%) at identical play: the trigger now opens hold branches on more boards (Anti-Lifegain
  +2.0%, FiveColour +2.5%, Fungus +0.9%, Stompy -0.1%). Both changes pass the bar (completeness fix + sound fold).
- **Gate** (`suite_gate.py --cost --probe`, same batch, `laststand_s11/ab/gate.json`): base **2.568x** (identical to
  S9, deterministic), new **2.469x** (Last Stand real 127,014 units/game, Hinata 51,447). Bar 0.65x.
- **Unit test**: `Main2MaxAffordableSpend` extracted (pure refactor of the subset sum) and pinned in
  `test/unit/test_dork_atk_provider_hold.cpp` (2,2,3,3,5,5,5 vs 3 sources -> 3). Build + run queued in chain1t.
- **Design note** `docs/design/first-pass-budget-staging.md` (f54f5b6f1): a two-fidelity, turn-complete first pass
  (wave 0 scores every root candidate with a cheap leaf, waves 1..n upgrade best-first to the full next-turn list
  until the budget is spent). Estimate on Last Stand: -27% units (2.16M -> ~1.57M on the P16 sample), ~1.9x Hinata;
  floor ~1.4x if all units-past-limit go. Does not reach 0.65x alone. NOT implemented: core ladder, every deck,
  USER decision.

## Stage 12 (2026-12-28, S12; scratch `build/scratch/claude/laststand_s12/`)
- **The cost gate is now WALL TIME by default** (suite_gate v6, costbar-sanity 6fcf1d44dc, not landed). USER
  2026-12-28, verbatim: "I think I already answered this. The real gate is wall time, but we give some leeway on
  those numbers if there is contention. We may use units or some other measure (CPU time?) for the situation where
  there is contention." / "the sanity check is not guaranteed to be 0.65 because of contention, but I think we'll
  assume that it should not be above some other number like 0.8 or 0.9 without there being an issue at least worthy
  of a re-measure." / "So, essentially, the expectation would be that the deck will still be faster than Hinata
  even in the worst case." / "But, to be clear, this is only when running under contention. If we can get more
  accurate wall numbers and find they pass the 0.65 bar we just stop." Default mode gates real wall ms <= 0.65x;
  `--contended` gates real units <= 0.65x with a time sanity check (>= 1.0x fails, >= 0.8x re-measure).
- **S11's batch re-gated with v6** (`laststand_s11/ab/new`, 1 thread on a contended box; Last Stand rows re-pathed
  for the costbar-sanity root, `laststand_s12/gate_s11_{wall,cont}.txt`). v6 pools all 200 Hinata d5 b30 rows of
  the batch (the gate block + the smoke row), so its Hinata reference differs from v5's 100:
  - **wall (default): 28,690 / 31,037 ms per real game = 0.924x -> FAIL** (bar 0.65x; ~1.42x to go on wall).
  - **--contended: units 127,014 / 70,465 = 1.803x -> FAIL**; time sanity 0.924x (>= 0.8x: a re-measure flag).
  - information: thread CPU per real game 25,536 / 17,674 ms = **1.445x** (bottoming share prorated; this binary
    printed no bottom_cpu_msec=). wall/cpu over the play rows: Last Stand 1.12, Hinata **1.76** -- Hinata's single
    thread was descheduled far more than Last Stand's, so the 0.924x wall ratio flatters Last Stand; on CPU it is
    ~1.4x Hinata. A quiet-box wall measurement is what the USER's rule asks for before calling it either way.
  - The coordinator's figure (0.903x wall, 2.469x units) is v5 reading the same batch with Hinata's 100 gate rows
    only (51,447 units, 31,785 ms per game).
- **52004 gi4 k=4 (T2, Claude's hold + Prismatic Omen) at --depth 8 --budget-ms 0** (`laststand_s11/cl/k4_b0_d8.out`,
  mtg_new = 5a88154a3 play): **T7**, Claude's turn. The d5 b20 T8 is budget-bound, not a completeness gap: an unlimited
  search from the same board finds the T7 line.

## Stage 13 (2026-12-29, Codex): wall-time sample after staging failed

On the current default-off staging binary (`laststand_s12/mtg_fps`), profiled seed 29003 game index 2 at d5 b20
with `perf record -F 99 -g --call-graph dwarf` on one core. The game still wins T5; the 21.4 s sample has 2,000+
samples and no lost samples (`build/scratch/codex/laststand-profile-29003.data`). Exclusive top symbols were
`CollectActions` 3.58%, `memmove` 2.88%, `ApplyPlanDirectBody` 2.74% + 1.79%, `BuildSimKeyBase` 2.22%,
`operator new` 2.17%, and `BatchPrepayMainCasts` 2.08%. No single small helper can remove the roughly 52% wall
reduction needed from the current default-off arm; the time is distributed through repeated candidate
construction, application, copies and keying. This is a one-game diagnostic, not a gate measurement or a proposed
play change. The next cost candidate must address the expensive next-turn candidate fan measured in S10/S12.

## Stage 14 (2026-12-29, Codex): source viewer decision audit

The source decklist and baseline profile are present. `audit_viewer_decisions.py` completed with `rc=0`
(`build/scratch/codex/laststand-viewer/audit.{out,err,DONE}`): static coverage found 31 card definitions and
the expected decision types; the two-game dynamic sweep observed `keep_land`, `land_entry`, `target`, and
`tutor_etb`. Targeted escalation observed Last Stand's `discard` and Bring to Light's `free_cast`.
No HARD MISS or self-guard failure occurred. Urborg's `legend_keep` remained UNVERIFIED by seeds:
it was in hand in 27 of 40 targeted games but was never cast into a second differing copy, so no legend
choice was forced. The generic legend-rule human chooser and both answers were checked separately on the
source Release unit binary with `-tc='*legend keep*'`: 5/5 cases, 550/550 assertions passed. This confirms
the state-gated generic route; an actual Urborg duplicate was not observed in the seed sweep. Viewer
protocol wiring is ready for this deck, while its suite/cost gate still blocks landing the decklist.

## Stage 15 (2026-12-29, Codex): source scenario suite

The full scenario suite passed against the current default-off staging Release
binary (`build/scratch/claude/laststand_s12/mtg_fps`), pinned to one core with
one scenario worker: **810 passed, 0 failed, 0 errors**. Output and marker are
`build/scratch/codex/laststand-viewer/scenarios.{out,err,DONE}`; the marker
contains `rc=0` and stderr is empty. This is a source correctness check, not a
cost or quality result. The default-off deck still fails the measured 0.65x
Hinata wall gate, and the rejected staging prototype remains off.

## Stage 16 (2026-12-29, Codex): current-origin 100-game cost gate

The rebased Release binary completed one paired 100-game batch on seeds
28001..28100 (`build/scratch/codex/laststand-landwidth/rebased_cost100.{json,out,err,DONE}`,
`rc=0`), with Last Stand at shipped d5 b20 and Hinata at shipped d5 b30.
`scripts/suite_gate.py --cost 'decks/Last Stand/Last Stand.cod' --probe ...`
reports **38,776.6 / 20,892.1 = 1.856x** real play wall ms/game after
excluding mulligan-bottom trials; the gate is 0.65x, so it fails. Real units
are 127,017 / 87,950 = 1.444x. The raw totals are 121,249 / 20,892 ms/game
(5.80x), but **82,472.6 ms/game of Last Stand is bottoming** and must not be
used as the gate. This is same-run, latest-origin evidence with all 100 games
per arm complete. The diagnostic `MTG_LS_LAND_SEARCH_ONE=1` arm on those same
seeds has resumed on core 19 after the default-OFF arm freed it; assess both
its paired turn changes and its real-play cost when it finishes. The one-pick
prune is still default OFF and is not a quality-neutral or sufficient gate fix
based on the earlier small sample. No suite acceptance follows from this gate.

## Stage 17 (2026-12-29, Codex): latest-origin land-search width diagnostic

The width-one diagnostic finished all 100 Last Stand and 100 Hinata games on
the same seed blocks as Stage 16 (`build/scratch/codex/laststand-landwidth/
rebased_cost100_one.{out,err,DONE}`, `rc=0`). Against the default-off Last Stand
arm, 51 of 100 play digests moved: six games got one turn slower, nine got one
turn faster, and the paired total improved by three turns. The slower indices
were 10, 11, 25, 30, 78, and 84; the faster indices were 15, 24, 35, 51, 58,
65, 71, 80, and 93. This is a lossy provider-owned one-pick narrowing with
mixed individual outcomes, not a sound equivalence fold.

The gate parser reports 25,994.1 / 14,616.1 = **1.778x** Hinata real play
wall ms/game, versus the required 0.65x. Its real units ratio is 0.708x,
illustrating why cross-deck units are not the wall gate. Compared within the
Last Stand arms, real wall falls from 3,877,662 to 2,599,406 ms for the 100
games (0.670x), real CPU from 3,839,836 to 2,578,376 ms (0.671x), and real
units from 12,701,706 to 6,227,236 (0.490x). The two Hinata arms' real CPU
also differ substantially (2,068,576 vs 1,453,904 ms) under shared-host
conditions, so the cross-run ratio shift should not be ascribed entirely to
the land-search narrowing. Either way, width one remains far above the wall
bar, and `MTG_LS_LAND_SEARCH_ONE` stays default OFF. Do not add Last Stand to
the suite or viewer from this result. The older disjoint width-one d8 b0
diagnostic has completed five of six selected games; it does not change this
adoption decision.

The old disjoint width-one d8 b0 recovery was stopped by the owner after the
latest-origin 100-game gate above ruled out the candidate. Its five completed
games (indices 153, 179, 180, 197, 199) each won on turn 5; the sixth, index
156, had run more than four hours without a result. The preserved marker is
`build/scratch/codex/laststand-landwidth/one100_recovery.DONE=rc=143` and its
partial wins/output remain in scratch. These five results are diagnostic only,
not a completed quality recovery or grounds to enable the width-one switch.

## Stage 18 (2026-12-29, Codex): plan-cache residency screen

Replayed exact latest-origin default-OFF cost-gate game seed 28001, index 0,
at d5 b20 on one core with a 2 GiB plan cache and pool statistics
(`build/scratch/codex/laststand-cache2g/seed28001.{json,out,err,DONE}`). The
per-game result was byte-identical to the 100 MiB gate run: turn 5, digest
`3aff42edeb62840b`, and 197,805 work units. The 2 GiB replay took 224,847
ms wall / 216,788 ms CPU; the original gate logged 260,416 ms wall for this
game. This is one game on a shared host, so the timing difference is not a
gate result. Crucially, `MTG_PLAN_POOL_STATS=1` reported only **36,925 KiB**
peak cache occupancy and **zero refused stores**. The 100 MiB default pool
was not capacity-bound on this expensive game, unlike Grozoth's cache-heavy
case. Do not run a 100-pair 2 GiB Last Stand gate or claim a cost improvement
from this screen. The default and the 0.65x gate verdict remain unchanged.

## Stage 19 (2026-12-29, Codex): exact-game CPU profile

Profiled the same latest-origin default-OFF seed 28001, index 0, d5 b20 game
with the default 100 MiB plan pool on one pinned core (`build/scratch/codex/
laststand-cache2g/profile28001.{json,out,err,data,DONE}`, `rc=0`). The
per-game result again matched the gate byte for byte: turn 5, digest
`3aff42edeb62840b`, and 197,805 units. The profile run took 214,023 ms
wall / 207,816 ms CPU, a single-host diagnostic rather than a gate result.
`perf record -F 99 -g --call-graph dwarf` captured 20,551 samples with zero
lost. In the exclusive `perf report --no-children`, `BpEnumEntryFor` accounts
for **55.25%** of samples; the next named symbol, `CollectActions`, is 1.90%.
The call graph enters breakpoint enumeration from `ApplyPlanDirectBody` and
`BpCanonFront`. This identifies breakpoint enumeration as the next source
optimization target; the sampled symbol is large and may include inlined
derivation work, so the report alone does not identify a safe local change.
The current source and cost-gate verdict remain unchanged.

## Stage 20 (2026-12-29, Codex): cache sweep once per decision epoch

The exact-game profile's disassembly placed 7,076 samples at the
`used_epoch` cache-walk comparison and another 4,201 at loop advancement.
`BpEnumEntryFor` repeated that full over-capacity stale-entry sweep for each
refused store. Added a default-OFF `MTG_BP_KEEP_SWEEP_ON_EPOCH` A/B lever:
after a sweep, it skips the identical walk until the decision epoch changes.
The epoch check occurs at entry and again before store, because nested isolated
search can switch epochs and return inside a single outer call.

The corrected Release build passed (`build/scratch/codex/laststand-cache2g/
sweep_build.DONE=rc=0`). On the same binary, exact seed 28001/index 0 at d5
b20 produced turn 5, digest `3aff42edeb62840b`, and 197,805 work units with
the lever both OFF and ON, matching the earlier gate and profile runs.
The paired one-core wall times were **195,374 ms OFF** and **54,503 ms ON**
(0.279x); CPU was 193,261 and 53,290 ms. Both processes finished successfully
(`sweep_pair.DONE=off_rc=0 on_rc=0`). This is a promising single-game
performance diagnostic, not evidence that Last Stand has passed the 0.65x
Hinata wall gate or that the optimization is quality neutral across the deck.

A full same-seed 100 Last Stand / 100 Hinata shipped-settings gate is running
with the lever ON against the same latest-origin candidate and manifest as
Stage 16: wrapper PID **257959**, core 17, `run_sweep_cost100.sh`, marker
`sweep_cost100.DONE`, per-game output `sweep_cost100-wins/`. Compare all
win turns and digests to Stage 16, then use the gate parser on completed real
play wall. Keep the lever default OFF until that audit passes.

## Stage 21 (2026-12-29, Codex): breakpoint memo count-cap check

The sweep-on change preserves the first 40 Last Stand games byte for byte, but
its pooled real-play wall through those blocks is only 0.871x the default-OFF
arm, still far from the 0.65x Hinata gate. Tested a larger breakpoint-entry
count cap (`MTG_BP_ENUM_CACHE_CAP=32768` instead of 8192) with sweep-on at exact
gate seeds 28001/index 0 and 28011/index 10. Both kept the same win turns,
play digests and units as the standard-cap sweep-on runs. Seed 28001/index 0
finished in 30,754 ms, compared with an earlier 54,503 ms standard-cap replay;
those runs were at different host loads. A matched standard-cap replay of seed
28011/index 10 completed at 211,359 ms total, 206,314 ms mulligan bottoming,
leaving **5,045 ms real play**. The larger-cap replay took 225,843 ms total,
219,610 ms bottoming, leaving **6,233 ms real play**. This matched case does not
support a count-cap increase; the full 100-game cap variant was not launched.
The full standard-cap sweep-on gate continues. No cache setting changed by
default.

## Stage 22 (2026-12-29, Codex): full sweep gate stopped at a hard bound

The standard-cap sweep-on probe finished 50 of 100 Last Stand games, all with
byte-identical per-game `.wins` lines to the default-OFF baseline. Their
non-bottoming real-play wall is **1,950,704 ms**. All 100 same-run Hinata games
had already finished at **2,124,723 ms**, so the 0.65x bar permits only
**1,381,070 ms total** for all 100 Last Stand games. The first half alone
exceeds that entire allowance; no result for the remaining games can make
this candidate pass. The owner terminated engine PID 257962 after block b4;
the wrapper wrote `sweep_cost100.DONE=rc=143`. This was a deliberate early
stop on an impossible gate, not a completed 100-game quality test. The flag
stays default OFF.

To find the next wall-time target, an exact seed 28010/index 9 sweep-on replay
is being profiled on core 17 (`sweep_profile_g9.{json,out,err,data,DONE}`;
wrapper PID 290915, completion waiter cell 1282, two-hour timer cell 1283).
The gate's original game won turn 5 with 200,148 units and no mulligan
bottoming, taking 85,634 ms in the sweep-on arm. The profiled replay finished
`rc=0`, matched turn 5, digest `090358febb20f5b3` and 200,148 units, and took
80,499 ms. `perf record -F 99 -g --call-graph dwarf` captured 7,774 samples
with zero lost. Exclusive symbol shares are now diffuse: `CollectActions`
4.49%, `EmitConvergeTutorCasts` 3.16%, allocation 2.86%, action move 2.55%,
`EnumeratePlansCoreOnBoard` 2.19%, and no other named symbol above 2%. The
large breakpoint-cache sweep is gone from this game's hotspot list, but the
remaining work is broad candidate construction rather than one local loop.
This profile identifies no small, safe change that would close the gate gap.

## Stage 23 (2026-12-29, Codex): shallower shipped-depth screen

The 100-game shipped d5 b20 wall gate is 1.856x Hinata, so a depth reduction
may provide a larger cost change than another local cache tweak. Prepared one
pooled diagnostic with **20 exact paired games each at d3 and d4**, seed blocks
28001..28020, the same games as the completed d5 gate. It uses the current
optimized Release binary and the existing profile, overriding only `depth` in
the batch manifest; the shipped profile remains d5. Compare individual win
turns/digests to the d5 `.wins` files and real play wall after subtracting
bottoming. If a shallower arm looks viable, extend it on disjoint and full
100-game paired samples with same-run Hinata before considering a profile
change. A 20-game diagnostic alone cannot establish noninferiority or the
0.65x wall gate.

The batch is `build/scratch/codex/laststand-landwidth/depth34_screen20.json`,
launched on core19 after the completed Elementals PBS22 block freed that lane;
wrapper PID 307807 writes `depth34_screen20.{out,err,DONE}` and per-game wins.
Completion waiter cell 1476 and separate two-hour timer cell 1477 were
verified live. Other deck builds and checks use separate worktrees; no source
or default setting changed.

The batch scheduler started d4 first. Its first three completed games
(indices 0, 1 and 2) have the **same turns and play digests** as shipped d5;
the expensive index 0 also used exactly **197,805 units** at d4, the same as
d5, and took 185,675 ms wall with no bottoming. This suggests its budget
stopped the effective search before the nominal depth cap mattered on that
game. The owner stopped the 40-game screen at this diagnostic point to avoid
spending many core-hours on an unpromising d4 arm; the saved partial holds
the three games and `depth34_screen20.DONE=rc=143` is a planned stop.
The screen's waiter completed and its timer was stopped. An exact d3 replay
of seed28001/index0 now runs on the same core19, with the same profile and
20 ms budget, to check whether depth 3 reduces this high-cost case at all.
Wrapper PID 309371 writes `depth3_g0.{out,err,DONE}`; completion waiter cell
1506 and separate two-hour timer cell1507 were verified live. If d3 also
matches d5 work, do not pursue a full shallower-depth gate on this evidence.

That d3 exact-game replay finished `depth3_g0.DONE=rc=0`: **turn 5, play
digest `3aff42edeb62840b`, and 197,805 work units**, exactly the same as
d4 and shipped d5. It took 216,164 ms wall / 209,326 ms CPU with zero
bottoming, versus 185,675 ms wall for d4 and the original 260,416 ms d5
gate game under different host loads. Thus the nominal depth limit did not
change the work on the sampled expensive opening; the timing variation is
not evidence that d3 is faster. A full d3/d4 profile or 100-game gate is
not justified from this screen. The shipped d5 profile and all source
defaults remain unchanged. The d3 waiter completed and its two-hour timer
was stopped. Last Stand still needs a structural reduction in costly
first-pass candidate construction, or a validated value leaf after suite
membership and a mulligan table, before the 0.65x Hinata wall bar can pass.

## Stage 24 (2026-12-29, Codex): nested-solve repetition diagnostic

The shipped 100-game wall gate is 1.856x Hinata. Its ten Last Stand blocks
contribute 3,877,662 ms of real play versus Hinata's 2,089,213 ms; the
largest four Last Stand blocks hold more than half the total. The Stage 10
unit census found large next-turn `SolveWithLookahead` candidate lists inside
the first pass. `MTG_NESTED_LA_STATS` measures how many of those solves
revisit the same state within one decision. A high repeat share would justify
an exact result-memo prototype; a low share points back to candidate
construction and per-node cost.

An exact shipped-depth seed 28001/index 0 diagnostic runs on core 19 with
the already built isolated Last Stand Release binary and unchanged profile:
`build/scratch/codex/laststand-landwidth/nla_g0.json`, wrapper
`run_nla_g0.sh`, output `nla_g0.{out,err,DONE}`, per-game `.wins`,
`MTG_NESTED_LA_STATS=1`, a 4 GiB RSS cap, and a 900-second timeout. Live
wrapper PID **313864** is held by tool session **80927**; completion waiter
cell **1592** and separate two-hour status timer cell **1599** are verified.
An initial background-shell launch left only its `timeout` child alive, so
the owner stopped that incomplete attempt after about one minute and relaunched
under the held session. Only the second attempt's final output and marker
are valid. This is a read-only diagnostic; no source, default, or suite
setting changed.

The held replay finished `nla_g0.DONE=rc=0`: T5, digest
`3aff42edeb62840b`, and 197,805 units, identical to the default-off
cost-gate game. Across its T1..T5 decision roots, the diagnostic saw **482
first-level nested `SolveWithLookahead` calls**, using **59,165 units**;
**zero calls** repeated the diagnostic's exact state/phase/depth/horizon key.
T1 contributed 236 calls/38,241 units, T2 48/13,737, and the expensive
T3 root 198/7,187 out of its total 137,189 units. An exact result memo at
this level therefore cannot reduce this sampled game's work. The large T3
remainder runs outside the counted nested solves, so this diagnostic does
not measure duplication inside `FullSearchLine` or candidate construction.
The existing main-2 search memo also reported **0 hits / 121 misses** in
this replay, another sign that repeated exact roots are scarce here.
Do not implement a nested-solve memo on this evidence. The completion waiter
finished and its two-hour timer was stopped; core19 is free again.

## Stage 25 (2026-12-29, Codex): Grim Tutor fan ceiling screen

The S9 breakpoint-axis census attributed 102,322 of 160,714 nested-list
units to lines casting Grim Tutor in a two-game diagnostic. This is overlap
attribution, not an estimate of the saving from pruning its targets. To
measure a strict upper bound on that possible saving, added the default-OFF
`MTG_LS_GRIM_GOAL_PROBE` to `LastStandProvider::TutorCandidates`. With the
flag ON, autonomous Grim Tutor is offered one goal-ranked legal target:
Last Stand if it is missing from hand, otherwise a grantor if absent from
the board, or ramp. Human play and `MTG_UNPRUNED` retain the full target
list. This is deliberately aggressive and may worsen play; it is a cost
diagnostic, not an adoption candidate. Source is isolated to the Last Stand
worktree and the switch is OFF by default. Build and compare exact paired
same-seed results against the 100-game latest-origin gate before deciding
whether a more selective tutor policy is worth developing.

The optimized Release build and the first exact 10-game block completed
(`build/scratch/codex/laststand-grim-probe/{build,on_b0}.DONE=rc=0`). On
seed 28001, indices 0..9, the one-target arm averaged **5.3 turns** versus
the baseline's **5.4**: game 4 improved from turn 6 to 5, none slowed, and
six play digests changed. Its real play wall, subtracting mulligan bottoming,
was **335,146 ms** versus baseline **677,133 ms** (0.495x); real search work
was **773,028** versus **988,449** units (0.782x). The wall saving is larger
than the work saving under different host loads, so it should not be treated
as a deterministic speedup. The same block's Hinata control used **305,771
ms**, leaving this aggressive Last Stand arm at **1.096x Hinata**, still above
the **0.65x** gate. The expensive game 3 alone changed its digest but kept
turn 6; its bottoming grew from 913,933 to 1,514,892 ms, while the gate
properly excludes that bottoming.

This small screen establishes that the Grim fan contributes meaningful cost
but does not by itself close the gap. It does not validate a lossy one-target
tutor policy across the deck, and the flag remains OFF. The completed watcher
cell 1952 finished and its two-hour timer cell 1953 was stopped.

## Stage 26 (2026-12-29, Codex): combined cost ceiling screen

The first Grim-only block used 1.096x Hinata real play wall. The earlier
breakpoint sweep helped some individual expensive games but failed its own
full-gate bound. To test whether these two measured savings overlap, run the
same seed28001/index0..9 block on the same optimized Release binary with both
default-OFF diagnostic switches enabled (`MTG_LS_GRIM_GOAL_PROBE=1` and
`MTG_BP_KEEP_SWEEP_ON_EPOCH=1`). The exact manifest and runner are
`build/scratch/codex/laststand-grim-probe/combo_b0.json` and
`run_combo_b0.sh`; output/marker are `combo_b0.{out,err,DONE}` with a separate
per-game wins directory. Wrapper PID **363230** and engine PID **363234** run
on core20 with a 6 GiB RSS cap; completion watcher cell **2182** and the
separate two-hour status timer cell **2183** are verified live. Compare play
turns/digests, real wall, and real units with the Grim-only and baseline
block. This is a cost ceiling diagnostic; neither switch is adopted.

The ten-game combined block completed `combo_b0.DONE=rc=0`. Its 10 per-game
turns, play digests, and 3,551,460 total / 2,778,432 bottoming units match
the Grim-only block exactly: one game improves by one turn against the shipped
baseline and none slows. Real play time after bottoming is **164,378 ms**
(1,157,950 minus 993,572), versus 335,146 ms with Grim alone and the
same-block Hinata control's 305,771 ms. This is **0.538x Hinata** on the
sample, below the 0.65x wall gate. Real play CPU is 163,065 ms and work is
773,028 units. Equal work with much lower CPU suggests the breakpoint-sweep
switch reduces unmetered work; it needs the full sample and a quality audit
before adoption. Both switches remain default OFF.

Launched the remaining 90 exact shipped-gate seeds in nine 10-game blocks
(`combo_b1to9.json`, `run_combo_b1to9.sh`, output/marker
`combo_b1to9.{out,err,DONE}` and wins dir). It uses the same Release binary,
profile, core20, 6 GiB RSS cap, and both switches ON. Wrapper PID **367481**,
engine PID **367485**, completion watcher cell **2244**, and separate two-hour
timer cell **2245** were verified live. Pool these 90 with the completed b0
for turn/digest quality and real play wall/work; compare to the matching
shipped Last Stand and Hinata blocks. This is still a diagnostic, not a
shipped setting or a final paired cost gate.

The first extension block, seed28011/index10..19, finished with **zero win-turn
changes** against the shipped baseline and two changed play digests. Combined
real play wall was **311,229 ms** (839,309 minus 528,080 bottoming), versus
the same-block Hinata control's 167,391 ms and shipped Last Stand's 224,937
ms. Its real play work was 1,139,427 units versus shipped Last Stand's
1,315,095 units; the higher wall per unit makes this block a cost regression
despite lower metered work. Pooling b0 and b1, the combined arm has used
475,607 ms versus Hinata's 473,162 ms, already **1.005x Hinata**. Continue
the resumable extension only until its cumulative real play wall exceeds
the completed full 100-game Hinata allowance, 0.65 × 2,089,213 = **1,357,988
ms**. At that point it cannot pass the full wall gate on these exact seeds;
stop without spending the remaining blocks, retaining their partial files.

The next two completed extension blocks preserve or improve win turns against
the exact shipped baseline. Block b2 (indices20..29) changes six play digests
but no win turns; its real play wall is **263,980 ms** (707,346 minus 443,366
bottoming). Block b3 (indices30..39) changes six play digests and makes game39
one turn faster, with none slower; its real play wall is **227,488 ms**
(495,660 minus 268,172 bottoming). Including b0, the combined arm has used
**967,075 ms** through 40 games, leaving **390,913 ms** before the strict full
100-game allowance is exhausted. The resumable extension continued to b4.

Block b4 (indices40..49) changed three play digests but no win turns. Its real
play wall was **273,186 ms** (398,817 minus 125,631 bottoming), bringing the
first 50 games to **1,240,261 ms** and leaving only 117,727 ms of the full
allowance. Nine completed games of b5 (indices50..58) then used **150,623 ms**
of real play wall. Games50 and51 each won one turn faster than the shipped
baseline, none slowed, and three play digests changed. The observed 59-game
combined wall reached **1,390,884 ms**, which exceeds the **1,357,988 ms**
allowed for all 100 games by 32,896 ms. No result from the remaining games
can make this setting pass the strict cost gate on these seeds. The engine was
stopped with SIGTERM after game58; the wrapper recorded
`combo_b1to9.DONE=rc=143` and retained the b5 partial checkpoint. SIGINT was
ignored by this detached engine. Across the 59 observed games, four wins
improved by one turn and none slowed, but the two diagnostic flags remain
default OFF: quality on an incomplete sample is not evidence of a passing
full gate, and the measured cost already fails it.

## Stage 27 (2026-12-29, Codex): profile after the combined probe

Profiled the expensive losing game41 (seed28042/index41) with both diagnostic
flags ON and the same d5 b20 profile. The exact game replay matched the saved
`-1` turn result, play digest `1c35552d372c14ba`, and **1,102,546 real
units**. It took 120,577 ms CPU and wall in the profile; the earlier batch
measured 164,560 ms under different host load. `perf record -F 99 -g
--call-graph dwarf` captured 11,868 samples with zero lost
(`build/scratch/codex/laststand-grim-probe/profile_g41.data`). Exclusive
shares were diffuse: `memmove` 2.80%, allocation 2.47%, `BuildSimKeyBase`
2.37%, two `ApplyPlanDirectBody` symbols 4.14% together, `CollectActions`
1.92%, `BatchPrepayMainCasts` 1.53%, and `GameState` copy 1.45%.
`profile_g41.report` has the full symbol list. The prior single-card Grim
target and breakpoint-sweep changes have left no one local CPU hotspot
large enough to close the remaining gate gap. The broad repeated candidate
construction/application cost is still the next structural target; no new
play or source change follows from this one profile.

## Stage 28 (2026-12-29, Codex): three-lever ceiling screen

The land-search one-pick diagnostic independently reduced 100-game Last Stand
real-play wall to 0.670x its baseline, but failed the Hinata gate. The aggressive
Grim target plus breakpoint-sweep diagnostic failed the strict full-game bound
after 59 games. Their overlap has not been measured, so a ten-game exact-seed
screen is now running with all three default-OFF flags ON:
`MTG_LS_LAND_SEARCH_ONE=1 MTG_LS_GRIM_GOAL_PROBE=1
MTG_BP_KEEP_SWEEP_ON_EPOCH=1`. It uses the same optimized isolated Release
binary and d5 b20 profile as Stage 26, seed 28001/index 0..9, one worker on
core 20, and a 6 GiB RSS cap. Scratch manifest and runner:
`build/scratch/codex/laststand-grim-probe/triple_b0.json` and
`run_triple_b0.sh`; outputs `triple_b0.{out,err,DONE}` and
`triple_b0-wins/`. Wrapper PID 384264, engine PID 384268, completion watcher
cell 2509, and separate recurring two-hour timer cell 2510 were verified.
Compare each win turn/digest, real-play wall and CPU after subtracting
bottoming, and work units against Stage 26's exact b0 before deciding whether
to extend. This is a ceiling diagnostic, not an adopted policy; all three
flags remain default OFF.

The b0 screen finished `triple_b0.DONE=rc=0`: 10 games averaged 5.2 turns,
versus 5.3 with Grim plus sweep. Game 7 improved T6 to T5, no game slowed,
and five play digests changed. Real play wall was **120,079 ms** (438,080
total minus 318,001 bottoming), versus 164,378 ms with two levers and
305,771 ms for the exact same-block Hinata control: **0.393x Hinata** on this
small sample. Real play CPU was 118,243 ms and work 449,006 units; these
are also below the two-lever sample. The b0 watcher completed and its timer
was stopped.

The remaining exact 90 games are now running on the same isolated binary,
profile and core with the three flags ON. Scratch manifest and runner are
`triple_b1to9.json` and `run_triple_b1to9.sh`; outputs
`triple_b1to9.{out,err,DONE}` and `triple_b1to9-wins/`. Wrapper PID
**391398**, engine PID **391404**, completion watcher cell **2552**, and
separate recurring two-hour timer cell **2553** were verified. Pool b0 with
each completed extension block; stop if accumulated real play wall exceeds
**1,357,988 ms**, the complete 100-game allowance against the existing
Hinata control, because then no remaining game can make the cost gate pass.
If all 100 finish below it, audit all turn changes and slower-game recovery
before considering any of these lossy flags. All remain default OFF.

Block b1 (indices 10..19) completed on 2026-12-29 at 21:16 UTC: total
304,387 ms minus 154,491 ms bottoming = **149,896 ms real play wall**;
real CPU 149,165 ms and real work 500,841 units. Pooled b0+b1 real wall is
269,975 ms versus 473,162 ms for the matching Hinata blocks, or **0.570x**.
Against the shipped Last Stand baseline, the first 20 games total 106 turns
with the three flags versus 107 turns baseline (net one turn faster), but
games 10 and 11 are each one turn slower and game 15 is one turn faster;
the b0 gains came from games 4 and 7. These slower cases need d8 b0 recovery
if the full 100-game cost result remains admissible. Do not adopt the flags
from this partial cost result. The extension remains live; its b1 result did
not exhaust the full-game wall allowance. Cgroup OOM counters remain zero.

Block b2 (indices 20..29) finished at 21:27 UTC: 518,564 ms total less
399,286 ms bottoming = **119,278 ms real play wall**. Pooled b0..b2 real
wall is 389,253 ms versus 616,549 ms for matched Hinata, or **0.631x**.
The first 30 triple-arm games total 153 turns against 154 shipped baseline:
game 24 improved T6→T5, game 25 worsened T5→T6, so the net remains one
turn faster; 24 of 30 play digests differ. Slower games 10, 11 and 25
require d8 b0 recovery if the full cost gate passes. The 100-game wall
allowance still has 968,735 ms for the remaining 70 games. Flags remain OFF.

Block b3 (indices 30..39) finished at 21:30 UTC: 168,223 ms total less
78,695 ms bottoming = **89,528 ms real play wall**. Pooled first40 wall
is 478,781 ms versus matched Hinata 702,634 ms (0.681x partial); the
full100 ceiling still has 879,207 ms for 60 games. Quality is 209 turns
versus 211 shipped baseline (net two faster): g35 improves T7→T6, no new
slower turn in b3, 31 of 40 play digests differ. This partial ratio is
not the full gate verdict; keep the extension running and flags OFF.

The interrupted run saved block b4 (indices 40..49) before its process
ended without a DONE marker. Its 201,220 ms total less 48,732 ms bottoming
= **152,488 ms real play wall**. Pooled first50 wall is 631,269 ms versus
793,503 ms matched Hinata (0.796x partial); 726,719 ms remain in the
strict full100 allowance. Quality is 254 turns versus 255 shipped baseline,
net one faster: g40 newly slows T4→T5, and 37/50 digests differ. The
interruption had no OOM event. Resumed the exact remaining batch with
`--resume` (43 game records reused across b1..b5) under detached wrapper
PID 404381, engine 404394, core20 and the same three default-OFF flags ON.
Its completion/status OS watcher PIDs are 405894/405898.

Started deeper recovery of the already identified slower g10/g11/g25 on
the same binary. `triple_recovery_early.json` pins seed=28001+index,
game_index=index, depth8/budget0, and bottoming depth5/budget20 to hold
the bottoming search depth/budget fixed. This does **not** pin the shipped
bottom choice: the three candidate flags also affect bottoming rollouts.
The first attempt died with the UI turn and no saved
game; it was resumed under detached wrapper PID 405756, engine 405761,
core18, one worker and 4 GiB cap. All three diagnostic flags are ON only
in this recovery process; the shipped defaults are OFF. Completion/status
OS watcher PIDs are 405900/405904. If the full cost gate passes, add any
later slower games (currently g40) and audit all changed play traces.

The early d8 b0 recovery finished `rc=0` at 21:47 UTC: g10 remains T5
against shipped T4; g11 improves T6→T5 and matches shipped; g25 remains
T6 against shipped T5. Thus the triple arm has two slower games that do
not recover under this check; it is not quality-admissible as-is even if
its full cost passes. The completion watcher exited; status watcher
405904 will wake after its current sleep and exit. Started exact d5 b20
`--log-dir` baseline/triple traces for g10/g25 to inspect the lost
choices: detached wrapper PID 408657, core18, output
`triple_trace_g10_g25.{out,err,DONE}` and `traces/`; completion/status
watchers 408776/408778. Keep the current cost run for a complete ceiling.

Block b5 (indices 50..59) completed after resume: 166,826 ms total less
13,681 ms bottoming = **153,145 ms real wall**. Pooled first60 real wall
is 784,414 ms against matched Hinata 930,035 ms (0.843x partial); the
strict full100 allowance has 573,574 ms for 40 games. Quality is 306
turns versus 310 baseline, net four faster; g50/g51/g58 each improve
T6→T5, with no new slower turn in b5, and 43/60 play digests differ.
The full cost gate remains unresolved; all flags are default OFF.

Block b6 (indices 60..69) completed: 222,553 ms total less 78,444 ms
bottoming = **144,109 ms real wall**. Pooled first70 wall is 928,523 ms
against matched Hinata 1,118,505 ms (0.830x partial); the strict full100
allowance has 429,465 ms for 30 games. Quality remains net four faster:
359 turns versus 363 baseline, no new turn changes in b6; 51/70 digests
changed. The full ceiling result remains open; no source or shipped
setting changed.

Exact d5 b20 `--log-dir` baseline/triple traces completed `rc=0`. Both
slowdowns begin with a changed bottom choice in the same kept six-card
mulligan. In g10, baseline bottoms **Last Stand**, keeps Dryad, and wins
T4; triple bottoms **Dryad**, keeps Last Stand, and wins T5. In g25,
baseline bottoms one **Prismatic Omen**, keeps Yavimaya, and wins T5;
triple bottoms **Yavimaya**, keeps both Omens, and wins T6. The later
land/cast sequences diverge, but these traces cannot attribute the
slowdowns solely to a play-search lever. `MTG_BOTTOM_EVAL_DEPTH=5` and
`MTG_BOTTOM_EVAL_BUDGET=20` pin only rollout search settings, not the
rollout policy. The d8 b0 recovery remains a valid same-candidate-policy
check, but it is not a same-opening-hand comparison with the baseline.

Block b7 (indices 70..79) completed: 1,018,678 ms total less 883,363 ms
bottoming = **135,315 ms real play wall**. Pooled first80 wall is
**1,063,838 ms**, leaving **294,150 ms** under the strict full100
allowance for the final20 games. Quality is 412 versus 416 baseline turns
(net four faster); g71 improves T6→T5, while g78 newly slows T5→T6.
Across 80 games, five are slower, nine faster, and 57 play digests differ.
Continue the ceiling only until the cumulative wall exceeds 1,357,988 ms.

Exact g10 flag ablation has completed its cache-only and cache+one-land
arms on the same binary, seed, d5 b20 settings and mulligan. Cache-only
bottoms Last Stand and wins T4, matching baseline. Adding the one-pick
land-search flag bottoms Dryad and wins T5, matching the triple arm's
bottom and win turn. The earlier full100 one-pick arm likewise slows g10
and g25 by one turn each. The cache+Grim arm also bottoms Last Stand and
wins T4. The exact three-arm ablation finished `g10_flag_ablation.DONE=rc=0`.
Among these arms, only those with the one-pick land-search flag bottom
Dryad and win T5; this isolates that narrowing as the g10 bottom-change
driver. It does not prove that play choices after the bottom are harmless.

## Stage 29 (2026-12-29, Codex): forced-bottom causal check

The user asked to retain a one-pick prune if the apparent loss is merely
clairvoyance, and to add extra targets only for demonstrated necessary
states. Exact `--force-mulligan` replays on the frozen d5 b20 binary hold
the baseline or candidate bottom card fixed and toggle baseline/triple
play flags. All eight games completed `fixed_bottom_g10_g25.DONE=rc=0`.

| game | bottom card | baseline play | triple play |
| --- | --- | ---: | ---: |
| g10 | Last Stand (baseline) | T4 | T5 |
| g10 | Dryad (candidate) | T5 | T5 |
| g25 | Prismatic Omen (baseline) | T5 | T6 |
| g25 | Yavimaya (candidate) | T6 | T6 |

Thus the one-pick candidate's slower play persists with the *same*
original bottomed card and reconstructed library in both cases; changed
bottoming alone also suffices to slow each. The two effects are not
additive in these games. The baseline and narrowed lines shuffle at
different times: g10 baseline casts Omen T2 and draws Watery Grave T3,
while narrowed play casts Farseek T2 and draws a Farseek T3; g25 baseline
waits on Farseek at T3, draws another T4, and casts two, while narrowed
play casts Farseek T3, shuffles away that draw and sees Bring to Light T4.
This confirms a clairvoyant draw/shuffle contribution, but does **not**
yet show that the land target width is harmless: a removed target can
alter the search's earlier cast choice. Do not adopt the prune or add a
broad exception from these traces. Next: identify whether the faster
baseline line needs a second search target, then test a state-specific
ranking or narrow width exception on the exact cases and full cost bar.

## Stage 30 (2026-12-29, Codex): full three-lever ceiling and one-pick refinement

The three-lever ceiling completed all 100 exact games; the resumed batch's
four reused rows were identity-checked against its archived original and
their original bottoming/CPU timing restored. All ten block `.wins` are
present with indices 0..99 exactly once. Block b8 uses 378,235 - 290,879
= **87,356 ms** real play wall; b9 uses 131,588 - 88,645 = **42,943
ms**. The full candidate is **1,194,137 ms real play wall** against the
prior exact-seed Hinata control's 2,089,213 ms: **0.572x**, under the
0.65x threshold (1,357,988 ms) with 163,851 ms headroom. The combined
probe's `suite_gate.py` reports PASS. Its Hinata rows were measured in a
prior batch on the same seeds/settings, so this is a **ceiling screen**,
not a final simultaneous paired cost gate. The candidate uses 49,745
real work units/game against Hinata's 87,950 (0.566x), which supports
the wall result despite differing host loads.

Candidate quality is 514 versus shipped baseline 519 total win turns:
five net turns faster. Eleven games improve by one turn (4, 7, 15, 24,
35, 50, 51, 58, 71, 80, 93), six slow by one (10, 11, 25, 40, 78,
84), and 69 of 100 play digests change. This is not yet an adopted
policy. In particular, the one-target Grim Tutor switch remains an
aggressive cost diagnostic, and the one-pick land switch loses a g10
T4 line even with the original mulligan bottom forced. It needs a
more precise land order or a very narrow extra-pick exception before
the cost headroom can be used as an adoption argument.

At d8/unlimited with the original bottom forced, the triple arm still
wins g10 on T5 while the unpruned baseline wins T4. G25 recovers to T5
under the triple arm and matches baseline, so its d5 T6 is a finite
budget/draw-order effect.

An exact look at g10 shows the candidate's T3 Nature's Lore finds **Dryad
Arbor** while Prismatic Omen is not yet in play; the all-type-grantor
condition in the first rank draft would never fire there. The draft was
revised before testing: under the one-pick Nature's Lore arm, put Arbor
after other Forests regardless of grantor. Arbor cannot tap for mana on
its entry turn, and every other Forest supplies the same Forest type; the
generic colour order among the other lands is preserved. Since this
depends only on the search spec and available picks, the existing
land-search memo key remains exact. The first draft's after-build probe
was canceled. The revised `MTG_LS_LAND_ARBOR_LAST` diagnostic is default
OFF, affects only one-pick Nature's Lore, and leaves human and unpruned
play order and all legal choices intact. The old binary is preserved at
`build/scratch/codex/laststand-grim-probe/mtg.pre_arbor_rank`.

The revised optimized build and exact `arbor_rank_probe` completed rc0.
G10 wins on **T4 both naturally and with the original Last Stand bottom
forced**, versus T5 under the previous one-pick arm. The natural mulligan
again bottoms Last Stand, and its T2 Omen, T3 Nature's Lore for Breeding
Pool plus Farseek, T4 win route matches the unpruned baseline. The search
still has width one. G25 remains **T6 naturally and with its original
Omen bottom forced**, versus the unpruned T5; the prior d8/unlimited
forced-bottom arm recovered T5, so this is a finite-budget/draw-order
case rather than evidence for another target. Do not add a g25 multi-pick
exception from this outcome. A full 100-game rank screen using the same
three diagnostic levers, shipped d5 b20, and exact seeds is running as
`build/scratch/codex/laststand-grim-probe/arbor_rank_all100.{json,out,err,DONE}`;
compare its complete quality and real-play cost with the unranked triple
before considering adoption. All four flags remain default OFF.

An exact g25 width ablation on the revised binary set
`MTG_UNPRUNE=landpick` while retaining the other four flags, d5 b20,
seed 28026/index 25. It won **T5** with both the natural mulligan and
the original Prismatic Omen bottom forced; the ranked width-one arm won
T6 in both. The natural unpruned mulligan also bottomed Prismatic Omen.
The unpruned T5 line waits at T3, then casts two Farseeks on T4; the
ranked arm casts Farseek on T3, shuffles, and wins T6. This establishes
that the width change can perturb the finite-budget search, but the
width-one arm already reached T5 at d8/unlimited with that same forced
bottom, via a different Bring to Light route. A T5 win is therefore
available with one target; this does not prove the unpruned double-Farseek
line is selected at d5. No second target is necessary on this evidence.
Keep the one-pick rule while the full 100-game quality screen completes;
do not introduce a g25-specific multi-target case from this
shuffle-sensitive difference.

## Stage 31 (2026-12-29, Codex): one-pick Forest tempo ordering

The ranked screen's first 50 games total 252 win turns versus the shipped
baseline's 255. Five games are one turn faster (4, 7, 15, 24, 35), and two
are one turn slower (25, 40). G25 never actually casts Nature's Lore in its
ranked or unpruned winning trace; its difference is a finite-budget search
and shuffle-path effect, not direct evidence for another land target.

G40 gives a direct target-order counterexample. An exact d5/b20 replay with
the other three levers on matches the screen: ranked width one wins T5,
while `MTG_UNPRUNE=landpick` wins T4. Both keep the same seven-card hand.
The ranked arm casts Nature's Lore on T2 and gets **Indatha Triome**, which
enters tapped; the unpruned arm casts it on T3 and gets **Temple Garden**,
which is usable immediately, then casts Glittering Wish on that turn and
sets up its T4 win. This does not establish that target order alone explains
the entire difference, because the search also chooses different cast timing,
but it shows the tapped Triome is a poor sole representative of Nature's
Lore when an untapped Forest is available.

Added default-OFF `MTG_LS_LAND_UNTAPPED_FIRST` in the Last Stand provider:
for its one-pick Nature's Lore only, place Forests that enter untapped before
ones that enter tapped, preserving the generic missing-colour order within
each group; `MTG_LS_LAND_ARBOR_LAST` still puts Dryad Arbor last. The full
legal menu remains available to human play and `MTG_UNPRUNE=landpick`.
The first ordering reads only the pick names, which are already in the memo key.
The first incremental optimized build passed. Focused d5b20 probes with
untapped-first alone returned g40 T5, g10 T4, g25 T6. G40 now fetched
untapped **Stomping Ground** on T2 rather than tapped Indatha Triome, but
still missed the T4 line; merely preferring untapped is insufficient.
Refined the same default-OFF rank so that, among untapped Forests, a white
source comes first when white is missing. White pays Glittering Wish and
the deck's five-colour win line; in g40 the unpruned T4 route used Temple
Garden. The missing-colour mask is already in `LandSearchPickOrderKey`, so
the memo remains exact. The second optimized build passed `rc=0`. Focused
d5b20 probes with all four diagnostic levers ON returned **g40 T4**,
**g10 T4**, **g25 T6**. In g40 the one-pick rank now fetches Temple Garden
on T3 and follows the unpruned T4 route. No extra target has been allowed.
The original Arbor-last-only full100 screen continues on its frozen binary.

A separate d8/unlimited replay of g40 with the frozen **Arbor-last-only**
binary still wins T5 and still fetches tapped Indatha Triome on T2. Thus
the unpruned T4 versus ranked T5 difference persists at deeper search on
that rank; it is not just the d5/b20 search budget. The white-source rank
has passed the focused checks but still needs full-screen paired quality
and cost evidence before adoption.

Committed diagnostic source and this audit as `585477060b`. A pooled same-source,
matched-seed batch now runs ten 10-game Last Stand blocks and ten 10-game
Hinata blocks together: `build/scratch/codex/laststand-grim-probe/white_rank_paired.json`,
`white_rank_paired.{out,err,DONE}`, and `white_rank_paired-wins/`. It uses
three workers on cores 19–21, Release on both arms, d5/b20 for Last Stand,
Hinata's d5/value-play b30 control, and all four Last Stand diagnostics ON.
The separate original-Arbor-only full100 screen remains active on core18.
Compare all 100 paired win turns with the shipped baseline, audit every
slower game and any same-score digest movement, then run the exact
`suite_gate.py --cost --probe` against the complete paired manifest. Do not
turn on the diagnostics by default until the quality and cost gates pass.

## Stage 32 (2026-12-30, Codex): Arbor-only full screen

The separate Arbor-last-only 100-game screen completed `rc=0`, all ten
blocks and indices 0..99 present. It totals **512** win turns against the
shipped **519** (seven net faster). Eleven games improve by one turn
(4, 7, 15, 24, 35, 50, 51, 58, 71, 80, 93); four slow by one
(25, 40, 78, 84); 71 play digests move. Real play wall after bottoming
is **1,290,862 ms**, or **0.618x** the earlier exact-seed Hinata control
(2,089,213 ms). This is a separate-run screen, not the final paired gate.
The rank fixed g10, but g40 still needs the white-source refinement.
The paired white-rank batch remains active; keep all diagnostics default OFF
until its complete quality and same-run cost results have been reviewed.

The paired white-rank run's first 70 completed games are eight net turns
faster than shipped: nine faster, only g25 slower. Its g40 result matches
shipped T4. G78's in-progress per-game record still shows T6 versus shipped
T5, so an exact candidate-policy replay used seed28079/index78 at d8 with
unlimited play budget while holding bottom evaluation at d5/b20. It finished
`white_rank_d8_g78.DONE=rc=0`, **T5**, showing the faster turn remains
reachable with one land target. This is a finite-budget loss, not evidence
that g78 needs a second target. The full 100-game cost/quality gate remains
open, and no diagnostic default has changed.

## Stage 33 (2026-12-30, Codex): paired white-rank cost gate passes

The refined one-target Forest rank completed its pooled 20-job batch
`white_rank_paired.DONE=rc=0`: 100 Last Stand and 100 Hinata games,
matched seeds/indices 0..99, Release binaries from the same source. The
candidate totals **510** win turns against shipped **519**, nine net
faster: 12 one-turn improvements (4, 7, 15, 24, 35, 38, 50, 51,
58, 71, 80, 93), three one-turn slowdowns (25, 78, 84), and 74 changed
per-game play digests. G40 is restored to T4; g10 remains T4. G25's T5
one-target recovery at d8 and g78's new T5 one-target recovery establish
that neither requires a wider land-search menu. G84's exact d8 replay is
still running; do not add an exception without its result.

The same-run `suite_gate.py --cost --probe` reports **PASS**: Last Stand
**9,931.1 real play ms/game** versus Hinata **15,803.2**, ratio **0.628x**
against the strict **0.65x** limit. Totals after removing mulligan-bottom
trials are 993,110 versus 1,580,324 ms. Deterministic real work is
47,846 versus 87,950 units/game, ratio 0.544x. This candidate is under
the bar by about 34,101 ms across 100 games, a narrow but positive
same-run margin. The flags remain default OFF pending the g84 audit and
default-on source/tier verification.

The exact g84 d8/unlimited one-target replay completed `rc=0` but still
wins **T6** versus the shipped d5 T5. That alone does not establish that
another target is required: the candidate also changes Grim Tutor choices,
cache timing and earlier search valuation. An exact d5/b20 three-arm trace
comparison is now running with the same seed/index and bottoming settings:
shipped flags, the white-rank candidate, and candidate with only land-pick
unpruned. Its script/result are `build/scratch/codex/laststand-grim-probe/
run_g84_trace_compare.sh` / `g84_trace_compare.DONE`. Keep the policy
default OFF and the land menu at one until that causal comparison is read.

## Stage 34 (2026-12-30, Codex): g84 is a land-pick ranking loss

The exact d5/b20 three-arm trace comparison finished `g84_trace_compare.DONE=rc=0`.
All arms kept the same six-card hand and bottomed one Urborg. Shipped flags
OFF wins T5; the one-pick candidate wins T6; the candidate with only
`MTG_UNPRUNE=landpick` wins T5. The shipped and land-unpruned play lines are
identical: T1 Watery Grave, T2 Krosan Verge, T3 Plains and activate Verge
for **Dryad Arbor + Indatha Triome**, T4 Urborg/Search for Tomorrow/Farseek,
T5 Search for Tomorrow/Polluted Delta/Last Stand. Arbor attacks on both T4
and T5, reducing the opponent from 20 to 18 before Last Stand. The one-pick
arm plays Plains on T2 and never activates Verge before its T6 win. Its
generic land ranking covers colours but does not value Arbor's future combat
damage for a Verge pair. This is a causal pruning loss, unlike g25/g78's
finite-budget differences. Refine the **single** Verge pick and rerun exact
g84 plus a paired full screen; keep multiple targets as a last resort.

The isolated trial `MTG_LS_VERGE_ARBOR_FIRST` remains default OFF. Under
`MTG_LS_LAND_SEARCH_ONE=1`, a two-land Forest/Plains shaped search with
Last Stand already in hand stable-ranks complete pairs containing Dryad Arbor
first; the base missing-colour rank still chooses the Plains-role complement.
This does not affect Nature's Lore, human choices or `MTG_UNPRUNE=landpick`.
`LastStandProvider::LandSearchPickOrderKey` includes the one extra held-Stand
bit, so cached orders remain exact. The Release build and focused g84/g10/g40
replays are pending; the old paired 0.628x cost result does not cover this
trial. Its prepared full100 paired manifest is `verge_rank_paired.json` in
`build/scratch/codex/laststand-grim-probe/`.

The focused Release replay completed `verge_rank_focus.DONE=rc=0`: g84 still
T6, while g10 and g40 remain T4. The g84 trace still plays Plains on T2,
never activating Verge before T5, so prioritizing an Arbor pair for Verge
alone is insufficient to restore the T5 line. Do not run the full paired
screen for this rank. A new default-zero diagnostic mask in
`LandSearchPickWidth` selectively restores full search choices by shape:
1 basic single (Search for Tomorrow), 2 Forest single (Nature's Lore),
4 Forest/Plains pair (Verge), 8 other nonbasic single (Farseek). A focused
same-seed g84 sweep over masks 4/1/2/8/15 will identify which shape's
one-target representative suppresses the line; any full-width result here
is diagnostic, not an adoption. The new build is running, and all defaults
remain OFF.

The five-arm exact g84 sweep completed `land_shape_g84.DONE=rc=0`:
mask **4 (Verge) T5**, masks **1 (Search for Tomorrow), 2 (Nature's Lore),
8 (Farseek) each T6**, and mask **15 (all) T5**. Mask 4's trace plays Verge
on T2, activates T3 for Dryad Arbor + Indatha Triome, and wins T5. Thus
the Verge pair list itself is sufficient and the other land searches need
no exceptions. The simple Arbor-first rank still returned T6 because it
left a weaker Plains-role complement ahead within the Arbor group. Refined
the one-target Verge rank to prefer more **printed basic land types** among
Arbor pairs: Indatha's three types beat a two-type shock, with base order
breaking ties. This reads only card definitions/pick names, so the existing
held-Stand memo bit remains exact. A fresh Release build and exact focused
replay are pending; no full-width exception is adopted.

The refined Release build finished successfully (`verge_typerank_build.DONE=rc=0`).
The exact g84/g10/g40 focused replay is active under
`run_verge_typerank_focus.sh` (wrapper PID 535173, completion watcher 535194,
two-hour status timer 535185; output and `DONE` marker in
`build/scratch/codex/laststand-grim-probe/`). Next inspect g84's turn and
Verge pair. If it restores T5 while g10/g40 remain T4, run the prepared
100+100 paired batch `run_verge_rank_paired.sh`, compare win turns and wall
cost against the shipped baseline, then decide adoption. This trial keeps
the land search at one complete target and all switches default OFF.

The focused replay finished `verge_typerank_focus.DONE=rc=0`: g84 restored
the shipped **T5** line with Dryad Arbor + Indatha Triome, and g10/g40
both stayed **T4**. The full same-run paired 100 Last Stand + 100 Hinata
batch is now active under `run_verge_rank_paired.sh` (wrapper PID 535960,
engine PID 535962, completion watcher 535978, two-hour status timer 535969;
manifest `verge_rank_paired.json`, output/`DONE` in the same scratch path).
Its result will decide whether the one-target rank is quality and cost
admissible. The diagnostic full-width mask is not enabled in this batch.

## Stage 35 (2026-12-30, Codex): one-target Verge rank passes paired gate

The exact `verge_rank_paired.DONE=rc=0` batch completed all 100 Last Stand and
100 same-run Hinata games at shipped d5 settings, with the six trial switches
enabled. Against the default-OFF Last Stand results on identical seeds, the
candidate's win-turn sum is **511 versus 519**: ten games are one turn faster,
two are one turn slower, and 61 others change digest without changing turn.
The two slower games are g25 and g78, each T5 to T6; their complete outcomes
and digests match the earlier white-rank candidate. Both recovered to T5 at
d8/b0 with one land target, so neither justifies a wider search menu. The
causal Verge regression g84 is restored to shipped T5 in the full batch.

`python3 scripts/suite_gate.py --cost 'decks/Last Stand/Last Stand.cod'
--probe .../verge_rank_paired.out .../verge_rank_paired.json
--probe-err .../verge_rank_paired.err` returned PASS: Last Stand real-play wall
1,007,063ms versus Hinata 1,720,078ms, **0.585x** against the strict 0.65x
bar; real search units are 0.547x. These timings exclude mulligan bottoming.
The land prune still returns exactly one complete legal target in autonomous
play, and human play retains the full legal menu. The trial used the generic
breakpoint sweep flag on both arms; a final default-ON implementation must
scope that optimization to Last Stand and remeasure its merged source. Remove
the diagnostic full-width mask after adoption. No multi-target exception is
supported by this evidence.

## Stage 36 (2026-12-30, Codex): adopt the measured one-target policy

The final integration worktree merged Last Stand with Recursion, Flicker and
Grozoth at `db7e32fc80`; its canonical Release `mtg` build passed. The measured
Last Stand combination is now the default for autonomous play: one complete
land-search target, Nature's Lore's usable untapped Forest ahead of Arbor,
the white-producing tie break when white is missing, and the typed Arbor pair
for Krosan Verge when Last Stand is held. Grim Tutor keeps one goal-ranked
target, and the breakpoint-cache sweep optimization is enabled for Last Stand
only. Each switch retains an `=0` comparison escape. Human land and tutor
choices, and `MTG_UNPRUNE=landpick` / `MTG_UNPRUNE=tutor`, retain their full
legal menus. The diagnostic land full-width mask is removed; no multi-target
land-search exception is adopted.

The paired result above supports the whole combination, not each switch in
isolation. The two slower games recovered at deeper search with one target, so
the evidence points to finite-budget selection rather than a missing legal
land choice.

The merged-source default-on build completed `default_build.DONE=rc=0`.
Its exact focused replay completed `default_focus.DONE=rc=0`: g84 wins T5
after Verge finds Dryad Arbor plus Indatha Triome; g10 and g40 each win T4.
These are the three causal ranking canaries from the isolated trial.

The full same-seed 100+100 final-source replay completed. `suite_gate.py --cost`
passed with Last Stand real-play wall 9,889.1ms/game versus Hinata
17,006.0ms/game, **0.582x** against the 0.65x bar (CPU 0.587x; real units
0.528x). Last Stand's win-turn sum is **512** versus the default-OFF shipped
baseline's **519**: ten games are one turn faster and three are one turn
slower. The final-source result matches the isolated one-target trial in
97/100 exact turn+digest pairs. g41 remains unwon and g82 remains T5 with
different play digests; g30 is the one new turn change, isolated trial T5 to
final-source T6.

Same-source g30 controls at d5/b20 reproduced T6 with the adopted defaults
and T5 with all six trial switches off. Turning off only land width or only
the Grim Tutor one-target prune each produced a different T5 line; turning
off only the breakpoint sweep stayed T6. The adopted one-target policy at
d8/unlimited also produced T5, exactly matching the isolated trial's line:
Farseek on turn 3, then Prismatic Omen plus Nature's Lore on turn 4. At the
normal budget, the final-source policy chooses Omen on turn 3 instead, and
the later draw sequence changes after land-search shuffles. Widening either
axis changes finite-budget search order, but the deeper one-target replay
shows that the fast win is reachable without a second land or tutor target.
No multiple-target exception is justified by this evidence. The g25 and g78
turn-later cases likewise recover at d8/b0 with one target.

The two final-versus-isolated-trial **same-turn digest** differences were
replayed with full turn traces at their original seed/index (`same_turn_audit.DONE=rc=0`).
Both arms use the same opening hand. g41 remains unwon in both; their first
play difference is turn 6 main 2, where final casts Nature's Lore and finds
Temple Garden while the isolated trial casts Farseek and finds Godless Shrine.
g82 wins on turn 5 in both; their first difference is turn 4 main 2, where
final casts Bring to Light before Nature's Lore and the trial reverses that
order. Neither changes the win turn, and neither supplies a case needing a
second land-search target.

The merged-source 915-scenario suite and all four dynamic viewer audits
passed. The final-source full unit target and Last Stand's three suite tiers
are still in progress at this checkpoint.

## Stage 37 (2026-12-30, Codex): corrected one-target Nature's Lore rank

The broad Arbor-first rank made the one-pick Nature's Lore prune choose a
summoning-sick Dryad Arbor too early in g10 and g40, delaying T4 wins to T6
and T5. `LastStandArborTargetNeeded` now requires at least seven lands in
play before giving Arbor first rank when a win spell is held and no other
creature is available. Seven is a conservative necessary threshold for paying
Nature's Lore's two mana and the five-mana Last Stand/Bring to Light line
without treating the newly found Arbor as usable mana. At five lands a unit
case verifies that the single kept target is a ramp Forest; at seven lands
the existing Bring to Light case verifies Arbor. The target width remains
**one complete pick**. Human and unpruned choices remain fully available.

This corrected source passed 5,945 unit cases / 4,122,723 assertions, all
915 scenarios, and the Last Stand dynamic viewer audit. Its exact same-seed
100 Last Stand +100 Hinata paired run passed the suite cost gate with real
play wall **9,300.3ms/game / 15,610.2 = 0.596x** (CPU 0.596x, units 0.519x).
Against the previous final one-target rank, 96 games have identical turn
and digest, g30 improves T6→T5, g25/g41/g61 have digest-only changes, and
there are **no slower wins or new unwon games**. Loss-penalized quality moves
5.3200→5.3100 turns/game. G10 and g40 are again T4, as before the broad
rank. Against the older shipped baseline, the corrected rank is
5.3900→5.3100 turns/game, with ten faster and two slower games; the slower
g25/g78 recover at d8/b0 with width one. The broad rank's g41 T8 recovery
does not survive the correction, but g41 is unwon in the previous final
rank as well; the broad rank lost g10/g40 and did not improve the overall
loss-penalized mean. No evidence justifies widening the land-search prune.

The four changed decision streams were replayed with turn traces in
`build/scratch/codex/final-landing/traces/rank_changed_g{25,30,41,61}/`.
Last Stand scoped smoke, regression and overnight tiers follow this gate;
their GT is not yet accepted at this checkpoint.

The focused trace replay completed `rank_changed_traces.DONE=rc=0` and
reproduced all four paired results (g25 T6, g30 T5, g41 unwon, g61 T6).
G30 demonstrates the intended rank split: its turn-3 Lore finds an immediately
useful Forest and supports Farseek; its turn-5 Lore finds Dryad Arbor once the
mana is present, providing the creature target before Last Stand. G25 and
g61 still win at their previous turns. G41 starts on only two lands, makes
no third land drop until turn 5, and remains unwon just as in the previous
one-target source. Its broad-rank T8 result alone does not justify a new
low-land Arbor exception. The corrected rank is approved for scoped tiers;
the prune width remains one.

Scoped smoke finished with no searched-depth slowdown or play change. Its
1,000-game d0 sanity row changed 23 decision streams: 18 wins became faster or
newly won, one T8 win became unwon, and four kept their outcome with a different
digest. The loss-penalized mean improved **7.290→7.264**. Individual baseline
replays are saved in `build/scratch/codex/final-landing/smoke_d0_changes_explained.txt`.
In the sole slower game (gi741), both arms cast Last Stand and attack on T8;
the draw differs after a fetch (Dryad of the Ilysian Grove versus Bring to
Light), leaving the new arm with opponent life 1 instead of -1. This is a
different physical draw, not evidence that wider land-search pruning helps.
The scoped smoke GT was accepted after this audit; `check_gt_logs.py` reports
2,017 consistent keys, zero stale or missing. Regression and overnight tiers
continue in the same checked source tree.

### Landing recheck after generic search defaults changed (2026-12-30)

The final corrected-default binary reran the same-seed 100 Last Stand +100
Hinata cost sample (`quality_defaults_ls_cost200.out`). All 100 Hinata control
games retain their previous turn and digest. Last Stand retains the win turn
of all 100 adopted one-target games; 99 also retain the digest. Game 41 is
unwon in both runs and changes only its decision digest. The formal cost gate
passes at **13,423.6 / 22,896.4 = 0.586x** Hinata real wall ms/game, with
bottoming excluded, below the 0.65x bar. The workers were contended equally
(wall/CPU 1.16 and 1.17), so the gate's contended mode was also checked:
real units **0.536x** and CPU **0.594x**, both passing its limits. This
recheck confirms that turning the two generic Grozoth search experiments off
by default does not alter the adopted Last Stand win turns or cost verdict.
The corrected-binary dynamic viewer audit also passed (`rc=0`).
