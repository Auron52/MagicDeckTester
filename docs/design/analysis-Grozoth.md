# Analysis ledger: Grozoth

Deck: `decks/Grozoth/Grozoth.cod` (USER, 2026-12-25 06:39 UTC; the primary checkout's copy stays untracked, this
worktree carries a copy). Worktree `.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL), off
`recursion-analysis` 8588d85df (graveyard-order + cast-discard machinery; Last Stand and Recursion land first).
USER 2026-12-25: "Please work on the inference part of the analysis in a separate worktree. I'm mostly trying to use
up some budget remaining the next hour or so. After that we will just work through them one by one."

## Decklist (60, no sideboard)
Grozoth x4, Tooth and Nail x4, Amulet of Vigor x4, Trinket Mage x4, Exploration x4, Azusa, Lost but Seeking x3,
Ancient Stirrings x2, Fastbond, Sol Ring, Mana Reflection, Apex Altisaur, Terastodon, Iona, Shield of Emeria,
Blazing Archon, Myojin of Life's Web, Void Winnower, Nullstone Gargoyle; lands: Breeding Pool x4, Temple Garden,
Simic Growth Chamber x4, Azorius Chancery x2, Selesnya Sanctuary x4, Gemstone Mine x4, Forest, Windswept Heath x4,
Wooded Foothills.

## Stage 1 -- coverage (2026-12-25)
No sideboard. Missing (10): Grozoth; Iona, Shield of Emeria; Blazing Archon; Myojin of Life's Web; Void Winnower;
Nullstone Gargoyle; Trinket Mage; Azusa, Lost but Seeking; Mana Reflection; Ancient Stirrings.
Present and `full`: Apex Altisaur, Tooth and Nail, Terastodon, Amulet of Vigor, Sol Ring, Exploration, Fastbond,
Breeding Pool, Temple Garden, Simic Growth Chamber, Azorius Chancery, Selesnya Sanctuary, Gemstone Mine, Forest,
Windswept Heath, Wooded Foothills (fetch hold modelled; fetch-hold review owed).

## Stage 2 -- research fan-out (2026-12-25)
Drafts land in `logs/grozoth/drafts/<group>.md`:

| Group | Cards | Status |
|---|---|---|
| A tutor/payoff core | Grozoth, Myojin of Life's Web; re-verify Tooth and Nail (entwine), Terastodon, Apex Altisaur in this list | DRAFTED |
| B nine-drop package | Iona, Blazing Archon, Void Winnower, Nullstone Gargoyle | DRAFTED |
| C mana engine | Azusa, Mana Reflection, Trinket Mage, Ancient Stirrings; re-verify Amulet of Vigor, Exploration, Fastbond, bounce lands, Gemstone Mine, Sol Ring | DRAFTED |
| D deck plan | goldfish kill lines, sequencing/search shape, fetch hold, provider/routing, cost risk, discard decisions | DRAFTED |

### Stage 2 drafts -- headline findings (2026-12-25)
- **The Amulet + bounce-land (Karoo) engine is unfindable today** (C D1-D5, D §1). No shipped deck held Amulet of Vigor
  with a Karoo; the Karoo code assumes no untapper:
  - D1 rules/completeness: a Karoo never returns itself (or another Karoo) in autonomous play (`BounceKarooLand`,
    `BounceSearchCandidates`); under Amulet that is the core loop. Other Karoo decks can stay byte-identical (without an
    untapper self-return is dominated).
  - D4: the Karoo's own mana never funds the turn's spells (it is played after the casts; `KarooEntryObserver`);
    relates to the deferred `docs/design/karoo-site10-canon.md` defect.
  - D2: Gemstone Mine phantom mana when the bounced land is a Mine on its last counter. D3: bounce dedup keys only
    depletion counters (a spent Mine == a fresh Mine == a Forest). D5: shock lands pay 2 life needlessly under Amulet.
  - Fastbond + Amulet + Karoo loops ~19x/turn bounded only by life: needs a sound "loop n times" fold or the
    unbudgeted backstop rows hit the unit ceiling.
  - Risks: `MTG_BP_DEV_SEQ_DROP` default OFF (two non-default land-drop choices in a turn unfindable); `kBounceSearchWidth`
    cap 3 (should become a budget wave).
- **Nullstone Gargoyle counters OUR first noncreature spell each turn** (B; A) unless one was cast before it arrived;
  cast order then decides which spell dies. Proposed: per-turn noncreature-spell count, one shared check at every cast
  site (8+), plus a searched "which noncreature spell goes first" variant on live turns. Transmute is an ability (not
  countered).
- Iona / Blazing Archon / Void Winnower: all restricting clauses hit only the opponent -> plain bodies with bracket notes
  (deferral sign-off owed). All four nine-drops are MV 9; Terastodon is MV 8 (Grozoth cannot fetch it).
- Grozoth: Ranger-of-Eos multi-card search with exact-MV filter, "any number" = take all MV-9 cards (dominance fold);
  transmute exists; {4} self "loses defender" is new. Myojin: cast-from-hand counter (Apex of Power flag), put via
  Ghalta's simultaneous entry; subset = at most 2 options (Gargoyle in/out).
- Mana Reflection: new `tap_mana_doubler` (Extraplanar Lens plumbing, 17 sites; Sol Ring, floated Amulet/Karoo mana,
  payability cache key, mana bounds); dual lands make GG or UU, never GU. Ancient Stirrings: dig path +
  `dig_take_colorless`, `dig_take_optional` (32/60 cards colourless). Azusa (`static_extra_land_drops: 2`), Trinket Mage
  (Ranger-Captain tutor shape): cards.json only.
- Kill plan (D, from draw odds only): median ~T5 (T4-T6; T3 with Fastbond; T7+ tail 10-15%). No haste anywhere: kill lands
  the turn after the bodies. Winnower + Altisaur = 21. Main line: Amulet + Karoos + extra drops -> entwined Tooth and Nail.
- Width: Tooth and Nail ~470-660 variants (folds to ~340); land-drop tree ~2,200 sequences/main with Azusa, ~29,000 with
  Exploration -> seven sound folds proposed (order-independent drops, Karoo self-return loop count, the two fetches merged,
  redundant second Azusa). Cost risk HIGH (Blood Sun shape ~0.6x Hinata, plus these multipliers).
- Attack estimators treat every defender as 0 damage (Grozoth); Terastodon's K projection counts it as free 9 power;
  Terastodon's Forests-first destroy order would eat Breeding Pool / Temple Garden first (Craterhoof-built heuristic).
- Routing: fetches set `anti` -> AntiLifegainProvider today (misroute). Needs a GrozothProvider keyed on new mechanics;
  carry an exact "can't win this turn" certificate. Fetch hold: keep no-hold. Second main: not needed.

### Integration plan (serial integrators)
- G1 Karoo/Amulet engine: D1 self/other-Karoo return (Amulet-gated, byte-identical elsewhere), D4 Karoo-mana-funds-the-turn,
  D2/D3/D5, the Karoo loop-count fold, bounce width as a wave, scenario tests (C §9).
- G2 cards: Grozoth (search, {4} unlock), Myojin, Azusa, Trinket Mage, Ancient Stirrings, Mana Reflection, the three plain
  nine-drops, Nullstone Gargoyle (counter + first-noncreature variant), defender-aware attack estimators.
- G3 GrozothProvider + routing, Tooth and Nail / land-drop folds, Terastodon projection check, sanity + cost probe.

### USER questions (defaults taken; nothing blocked)
1. Deferral sign-off: Iona's colour lock, Archon's attack restriction, Winnower's statics modelled as no effect vs goldfish. [yes]
2. Gargoyle cast order: (A) search each distinct noncreature spell first on live turns (complete) vs (B) a fixed rule. [A]
3. "Any number" (Grozoth search, Tooth and Nail two creatures) taken at full count, provisional like Squadron Hawk. [yes]
4. Terastodon here: keep the projected count + your Forests-first order for now, fix the defender miscount generically, then
   bring a Grozoth destroy order with numbers; search 0-3 destroy count instead of projecting? [projected]
5. Treat ability-less bodies as interchangeable except power in Tooth and Nail / transmute / Grozoth / Myojin (loses only
   which body stays in the library -- the clairvoyance you ruled out for fetch width)? [on, behind a lever]
6. `MTG_BOUNCE_USER_RULE` steps aside while an Amulet is out and a land drop is open? [only then]
7. Fetch target width 1 or 2? [1, hand-aware]
8. Discard keep-buckets draft (D §5)? [pending USER]
9. Land the bounce-land fix from 4ef022b22 (built, not adopted: 4 decks +1 slower) only for Amulet decks, with D4? [yes]
10. Replace the bounce-candidate cap of 3 with a later budget wave? [yes]
11. Trinket Mage's "may" searched? [yes]
12. Ancient Stirrings "rest on the bottom in any order" = look order (as Dig Through Time)? [provisionally yes]
13. Drop Stirrings' "take nothing" in autonomous play when a colourless card is offered (human keeps it)? [yes, provisional]

## G1 -- Amulet + bounce-land (Karoo) engine (integrator G1, 2026-12-25)
Commits on `grozoth-analysis` (local): `a6adfa960` (engine + tests), `13113d916` (R1 test arms), and this ledger commit. Every change is
gated on an `untap_own_permanent_entering_tapped` permanent (Amulet of Vigor) on the battlefield, except D2/D3 (Gemstone
Mine only; no other deck runs a Mine beside a Karoo) and D5 (Maze's End, the only other Amulet deck, already declined).

| Item | Fix | Evidence (unit test in `test/unit/test_grozoth_amulet_karoo.cpp`; scenario old -> new binary, d3 b0) |
|---|---|---|
| D1 self / other-Karoo return | `BounceKarooLand` adds the Karoo itself to `legal` under an untapper; `BounceSearchCandidates` under an untapper: every land reads clean (`LandUsableOnEntry`), Karoos not excluded, self survives the tapped-clean cut, a Karoo never joins the replay fold, SELF FOLD (self dropped when a tapped same-name Karoo is a candidate). `BounceLandCandidates`: with a drop still open after this one and no land-play damage (Fastbond), a Karoo LEADS the order (tapped Karoo > self > others); the last drop of the turn keeps the usual order. USER rule (`MTG_BOUNCE_USER_RULE`) steps aside under an untapper with a drop open (Q6 default). Fan sizing (`width_of`) and `PutKarooBounceBound` stay upper bounds (untapper: every land + the Karoo / the stride cap) | Amulet + 2 Explorations + Forest, hand SGC + Serpent ({4}{U}{U}), opp 6: old no win in 7 turns -> new T5 (SGC returns itself twice, then the Forest) |
| D4 Karoo mana funds the turn | `EnumeratePlansWithLand` `add_for_land`: under an untapper ALSO enumerate the Karoo LAND-FIRST, once per searched bounce candidate (probe-play with the pin, read the width via `g_bounce_probe`), plans stamped `land_slot = KarooSlotBefore(1, every)` + `bounce_choice = k` (the position axis's own encoding, both worlds). Deferred plans kept. `PlanOpensBreakpoint` marks site 10 for a Karoo drop under an untapper (the `4ef022b22` variant mark, rebuilt; that commit is not on origin), so the bounce's hand-entry continuation is fanned, not the canon front (Q9 default) | Forest + Amulet, hand SGC + Kalonian Tusker, opp 3: old T6 -> new T5 |
| D2 Gemstone phantom mana | `KarooBounceFloatable`: a `sacrifice_when_mana_counters_empty` land on <= 1 counter is not floatable | unit: not floatable at 1, floatable at 2; a Karoo bouncing a 1-counter Mine floats nothing |
| D3 bounce keys | `BounceSearchCandidates` keys a mining land by `charge_counters` and keeps a spent one as a refresh (exempt from the replay fold / tapped-clean cut); `PutKarooBounceBound` counts it like a depletion land | unit: spent Mine + tapped Forest + self all offered under Amulet with a drop open (no untapper: the USER rule returns the Forest, by its stated precedence over a refresh) |
| D5 shock under an untapper | `LandWouldEnterTapped`: the pay-life heuristic is false under an untapper, autonomous only (the shared predicate, so enumeration and the drop agree) | Breeding Pool under Amulet: old life 18 -> new 20, enters untapped via the trigger |
| R2 bounce cap -> wave | Under an untapper `BounceSearchCandidates` is not truncated at `kBounceSearchWidth`; the bounce fan and the D4 land-first loop admit candidate k >= 3 only while `DecisionBudget()` is not `Exhausted()` (always at an unlimited budget) | unit: 5 candidates offered on an Amulet board |
| F4 loop fold | NOT BUILT. Measured instead: Fastbond + Amulet + SGC loops at d3/d5 b0 finish in 0.3 s at the default levers (the loop is bounded by the one-deviation walk, see R1). The fold is owed before `MTG_BP_DEV_SEQ_DROP` could go on (R1) | scenario `fb_scn` (4 lands, Mine, Fastbond) d3/d5 b0: 0.34 / 0.32 s, T5 |

**R1 -- `MTG_BP_DEV_SEQ_DROP` (default OFF, not flipped; USER decision).** It DOES make multi-drop lines unfindable here.
Board: Amulet + Fastbond + tapped Forest, hand SGC + Apex Altisaur, opp 10 (the kill is SGC returning itself four times,
then the Forest: 10 mana, cast now, attack next turn = T5). Fastbond keeps the usual bounce order (each replay costs a
life), so every loop link is a non-front pick at a separate site-10 drop occurrence.
- Default OFF: root solve d3 b0 misses it -- 7-turn horizon: no win; 20-turn horizon: win T8 (0.31 s).
- ON: T5 found (7-turn horizon, 0.3 s), BUT with the 20-turn horizon one main phase took **500 s and 438 MB** at b0 (unit
  run, AIEngine both mains). So the lever is not adoptable on this deck until the loop fold (F4) or a breakpoint-level
  transposition bounds the Fastbond chain; the unbudgeted backstop rows would hit the unit ceiling.
- Without Fastbond (Exploration / Azusa drops) the new Karoo-leads order makes the loop the FRONT, so the default arm
  expresses it (the two-Exploration self-loop test passes at default levers).

**Byte-identity** (old = Release build of `76e2917a0`, new = `a6adfa960`; one pooled batch per binary, 4 threads, the
smoke rows of every Karoo / Gemstone / Amulet deck in the suite at d3/d5, capped at 12/8 games per row; `MTG_RSS_CAP_GB=12`):
**BYTE-IDENTICAL** -- 46 jobs, 450 games, 23 decks (Beasts, Boars, Bruna, Buyback, Clerics, Creature Giving, Donate,
Dragons, Eldrazi Displacer Flicker, Gods, Hinata, Keep Mana, Landfall, Landfall Elementals, Martyr Lifegain, Maze's End,
Melira Pod, Minotaur, Mirrorwing Dragon, Morph, Spirits, Storage Lands, Stuffy Doll): every per-game win turn and play
digest, and every job's avg / digest / units, equal. No deck but Grozoth moves. Manifest and logs:
`build/scratch/claude/grozoth/bi_*` (volume scratch). Blood Sun / Recursion (out of the suite, Karoo but no untapper or
Mine) were not run; every gate they could reach is the untapper / mining one, so they cannot move.
Unit: `mtg-test-karoo` (new EXCLUDE_FROM_ALL target: mana payment + the three Karoo suites + this file) 87/87 pass; the
full `mtg-test` target was not built (430 TUs; the new file is registered in it).

**Deviations.** F4 not built (measured tractable at default levers; owed before R1's lever). D4(b) ("cast an Amulet this
turn, then the Karoo land-first") not covered: the land-first branch keys on an untapper ON THE BATTLEFIELD at the node;
an Amulet cast in the same plan still reaches the Karoo only deferred / through the site-10 continuation. Put Karoos
(Genesis Wave / land search) keep the stride cap of 3 bounce pins (`kLandSearchBounceStride`); Grozoth puts no Karoo.

### G1 USER questions (defaults taken; nothing blocked)
14. `MTG_BP_DEV_SEQ_DROP` stays OFF (R1 evidence above). Build the Karoo loop fold (F4) next so the lever can be measured
    on this deck? [build F4 first; lever stays OFF]
15. Under an untapper with a drop still open (and no Fastbond damage) a Karoo now LEADS the bounce order, so the playout
    and the canon front run the self-loop; with Fastbond the usual order stands (the search decides how far to loop).
    Keep that order? [yes]
16. The bounce wave past `kBounceSearchWidth` is scoped to untapper boards. Extend it engine-wide (it would move other
    Karoo decks' budgeted play where the provider's set exceeds 3; needs a held-out A/B)? [scoped]

## G1b -- Karoo self-loop fold (F4) + an Amulet cast this turn (integrator G1b, 2026-12-25)
Commit `368d2ca2d` (engine + tests) and this ledger commit, on `grozoth-analysis` (local).

**F4, the loop-count fold.** Under an untapper, "the Karoo returns ITSELF and is replayed, n times, then returns
candidate k" is ONE plan value: `Plan::bounce_choice = n * kKarooLoopStride + k` (`KarooLoopPin`, stride 64; plain pins
< 64 keep their meaning). The loop runs inside `PlayLandFromHand` (the hand drop both worlds share): `BounceKarooLand`
returns the Karoo itself for a loop pin and hands the replay back; the replay starts after this play's Fastbond damage
and SBA checkpoint, carries one iteration fewer, and stops (Karoo left in hand) when no drop is open or
`LandPlayWouldKill`. Offered (i) by the bounce fan for deferred Karoo plans and (ii) by G1's D4 land-first enumeration,
which probe-plays each (n, k) and enumerates the casts on the post-loop board. n runs 1..`KarooLoopMax` (drops open after
the Karoo's own play, plus drops a deferred plan's casts add; under a land-play damage source with own death live, the
replays the life total survives); n >= 2 and k >= 3 are a later wave (admitted while `DecisionBudget()` is not
exhausted, so every n at an unlimited budget). Loop variants carry no `bounce_group` (the bounce fold's index memo
describes plain pins only). Human play: no loop pins (the person answers each bounce prompt).

Soundness: the fold is ADDITIVE -- no candidate is removed, so every line reachable before is reachable at every budget.
Each loop value's state is exactly the state of the one-drop-at-a-time chain that replays the self-returned Karoo at
once (the same land-play body, in the same order: untap trigger, float in response, bounce, Fastbond damage, SBA); a loop
the board cuts short lands on a state the chain reaches by stopping. The count is searched (one candidate per n), never
picked. The bound sits on or above the truth, with one caveat: lifegain from a deferred plan's casts before the Karoo is
not counted (nothing in Grozoth gains life).

What it does NOT do: remove the per-iteration chain. The plain self pick stays (a mid-loop cast, e.g. a second Amulet,
needs it), so each self-return still opens a site-10 occurrence. The exact prune that would remove the chain -- at the
occurrence right after a Karoo returned ITSELF with nothing since, drop the continuation plans that only replay that
Karoo (their state is the parent's n+1 sibling exactly) -- needs a "just self-returned" bit in the game state (so the
enumeration caches and transposition keys see it) or one shared context in both apply worlds. Owed (see Q17).

**R1 re-measured** (`MTG_BP_DEV_SEQ_DROP`, default OFF, NOT flipped). Board: Amulet + Fastbond + tapped Forest, hand SGC +
Apex Altisaur, opp 10 (scenario, d3 b0, scaffold deck, so own death is live; `build/scratch/claude/grozoth/g1b/fb5_scn*.json`):

| arm | horizon 7 | horizon 20 |
|---|---|---|
| old OFF | no win (0.8 s) | T8 (G1: 0.31 s) |
| old ON | T5 (G1: 0.3 s) | T5, **500 s / 438 MB** (G1) |
| new OFF | **T5, 0.77 s, 62 MB** | **T5, 0.75 s, 63 MB** |
| new ON | not finished: > 6.5 min, > 748 MB RSS (killed; my probe) | not run |

So with the fold the DEFAULT arm finds the T5 kill at both horizons (the loop is one plan value at the first drop), and
the ON arm got WORSE: its compound slots now multiply the loop axis at every occurrence of the chain the fold leaves in
place. The R1 unit test now pins the default arm only (`win == 5`); the ON arm is not run in the unit suite.

**D4(b), an Amulet cast this turn** (G1's gap). Before: "Forest -> Amulet; SGC enters untapped; its mana casts the rest"
was unfindable -- the Karoo is deferred behind casts enumerated on the pre-Karoo board, and when no drop is left the
returned land's hand entry opens no breakpoint (the Karoo's new MANA is not a hand entry), so the continuation route G1
pointed to never fires. Now: when the node has no untapper on the battlefield but one in hand, the land-first enumeration
also runs on the node after each untapper's one-cast plan (applied with `ApplyPlanDirect`); its plans are [untapper,
then the casts in `CastOrderLess` order] with the vector order binding (`searched_order`) and the Karoo right before the
second dispatched cast (`KarooSlotBefore(2, every)`), plus every (n, k) loop value. `PlanOpensBreakpoint`'s Karoo site-10
mark and the bounce fan's untapper width bound / loop axis key on an untapper on the battlefield OR cast by the plan
(`PlanCastsUntapper`). Gated on an untapper card (in hand or on the battlefield) AND a Karoo drop: Maze's End (the other
Amulet deck) runs no Karoo. Scenario Forest + hand Amulet / SGC / Flinthoof Boar, opp 2, d3 b0: old T6 -> new T5.

**Tests** (`test/unit/test_grozoth_amulet_karoo.cpp`, `mtg-test-karoo` 90/90 pass): loop pin mechanics (two Explorations:
three plays, {G}{U} floated twice, the final front bounce returns the spent Forest; Fastbond at 3 life: the loop stops
before a lethal replay with the Karoo in hand), the Amulet-cast Boar line, and the R1 board at the default levers. The G1
F4 and R1 boards now set `own_death_live` (a real game with Fastbond always has it; without it the loop bound is the 64
drops and those two solves ran for minutes).

**Byte-identity** (old = the `0d03d09ab` Release binary, i.e. G1's `mtg.new`, src identical to `a6adfa960`; new =
`368d2ca2d`; G1's pooled manifest `build/scratch/claude/grozoth/bi_manifest.json`, one batch per binary, 4 threads,
`MTG_PGO=0`, `MTG_RSS_CAP_GB=12`): **BYTE-IDENTICAL** -- 46 jobs, 450 games, the same 23 decks as G1 (every Karoo,
Gemstone and Amulet deck in the suite, incl. Gods, Storage Lands, Maze's End): every job's avg / digest / units and
every per-game log equal. Logs: `build/scratch/claude/grozoth/g1b/bi_*`.

**Full `mtg-test`** (built at `368d2ca2d` with `./build.sh release -- --target mtg-test`, `MTG_BUILD_JOBS=4`): **5,501 /
5,501 test cases pass**, 3,898,466 assertions, 536 s, 1.5 GB peak (`build/scratch/claude/grozoth/g1b/mtgtest.out`).

**What remains for the Karoo engine.** The exact per-iteration chain prune (Q17) if ON is to be measured here; the
two-Karoo ping-pong is not folded (only the self-return is); the other C §6.3 folds (F3 land-drop commutation, F5
redundant legend cast, F6 equivalent fetches) are G3's.

### G1b USER questions (defaults taken; nothing blocked)
17. With the loop fold the DEFAULT arm finds the R1 kill (T5 at 7- and 20-turn horizons, 0.75 s), and
    `MTG_BP_DEV_SEQ_DROP` ON became intractable on that board (> 6.5 min, > 748 MB at a 7-turn horizon). Keep the lever
    OFF (your Q14 call), and should the exact chain prune (a continuation's pure replay of a Karoo that just returned
    itself is the parent's n+1 loop value; needs a "just self-returned" bit in the game state) be built before ON is
    measured again on this deck? [lever OFF; build the prune only if you want ON measured here]

## G2 -- the deck's new cards (integrator G2, 2026-12-25)
Commits on `grozoth-analysis` (local): see the G2 commit(s) after `27c5ecd02`. Unit tests: `test/unit/test_grozoth_cards.cpp`
(in `mtg-test` and in the quick `mtg-test-karoo` target). Every change is gated on the card's own param or a deck stamp
(`deck_has_first_noncreature_counter`, `deck_has_tap_doubler`), except the generic pieces named below.

| Card | Built | Evidence |
|---|---|---|
| Grozoth | ETB: any number of MANA VALUE 9 cards of any type to hand (Q3: the full count; `tutor_exact_mv` is now read from JSON, `tutor_types ["Card"]` is a wildcard). `{4}: loses defender until end of turn` = `PermAbilityMode::SelfLoseDefender` + `Permanent::temp_lost_defender` (reset at cleanup; every attack/defender reader goes through `HasDefenderNow`; mirrored in every key/equality/cleanup site the other until-EOT bits use). Offered only when it would let the body attack (untapped, not sick, still a defender; not twice). Transmute was already generic (`transmute_cost`). | ETB finds Iona / Winnower / Grozoth / Gargoyle, not Terastodon (MV 8), T&N or a land; the unlock bit and `CanAttackFull`; the searched main unlocks an untapped Grozoth with {4} spare |
| Myojin of Life's Web | Divinity counter only when CAST FROM HAND (`StackEntry::cast_from_hand`, both worlds); indestructible while it has one; `Remove a divinity counter: put any number of creature cards from your hand` = `PermAbilityMode::RemoveDivinityPutCreatures`. Resolution = the shared `PutCreatureCardsFromHand` (Ghalta's two-phase entry, extracted from Ghalta's block, byte-identical for Ghalta). WHICH cards: the provider's `PutCreaturesFromHandPicks` (base: every creature card except a second copy of a legend we control); among those each CONTESTED name (`PutFromHandContested`: Nullstone Gargoyle, a mandatory own-destroy ETB, a cast trigger) is a searched in/out bit (`Action::land_rad_mode` = the in-mask, folded into the four plan signatures); every other card is put (dominance). Human play: the multi-pick. `Counter::Type::Divinity` (CounterList cap 7 -> 8; `sizeof(Permanent)` 368 -> 376). | counter on cast, none on a put; the put with pin -1 / 0 / 1 (Gargoyle out only at 1), the duplicate legend stays, the counter is spent |
| Azusa | `static_extra_land_drops: 2` (vanilla body) | `StaticExtraLandDrops` = 2 |
| Trinket Mage | ETB tutor, artifact MV <= 1, `tutor_optional` (Q11: the decline is searched) | finds Sol Ring, not Gargoyle |
| Ancient Stirrings | `dig_look 5 / take 1`, `dig_take_colorless` (lands count), the rest to the bottom in look order (Q12), `dig_take_optional`: autonomous play offers the empty pick only when nothing colourless is seen; human play always (Q13) | candidates {Forest, Amulet} over a mixed five; `{}` over five coloured cards; the sizer agrees; resolution |
| Iona / Blazing Archon / Void Winnower | vanilla bodies, PROVISIONAL bracket notes (Q1) | -- |
| Nullstone Gargoyle | `counter_first_noncreature_spell_each_turn`. `GameState::noncreature_spells_cast_this_turn` counted at every cast site (`NoteNoncreatureCast`), reset at both turn starts; the counter is APPLIED on the hand-cast routes of both worlds (`AIEngine::CastSpellFromHand`, the rollout's apply) and on free casts (`EffectHandler::PushFreeCast`): cast-time effects happen, the card goes to its owner's graveyard, every resolution rider is skipped (the Remand-countered pattern). Folded into the dominance / TT / breakpoint keys (deck-gated). **First-noncreature order axis (Q2 A):** in the cast-order expansion (`EnumeratePlansCoreOnBoard`, beside the loam / rfx widenings), a plan with >= 2 distinct noncreature names, or one plus a Gargoyle cast, while the counter is live and none was cast this turn, is offered canonical PLUS one `searched_order` variant per distinct noncreature name hoisted first, applied and deduped by end state. | first noncreature countered, the second not, creatures not counted, a pre-Gargoyle cast protects the next (2005 ruling); the searched turn loses exactly one of two casts; **the bait line**: Gargoyle + 2 Forests + Stirrings / Sol Ring / Questing Beast, opp 12, d3 b0: old binary (no counter) T5 by casting Sol Ring; new: Stirrings (countered) -> Sol Ring -> T5 Questing Beast, in both hand orders (unit test + scenario `build/scratch/claude/grozoth/g2/garg2_scn.json`) |
| Mana Reflection | `tap_mana_doubler` (x2 per copy, capped x16; `TapManaMultiplier`). An ECHO of each tap's own output in the same types (`TapManaEcho`): real taps (`TapSourceIntoFloat` incl. the Island branch, `FloatSourceTapCommitted` = the Amulet / Karoo floats, the backtracker's `activate` incl. the host-bonus branches), projections (`AddSourceToPool`, the colour-feasibility oracle's source edges, `UntappedManaUpperBound`, `LooseManaCeiling`), the payability-cache key, and `RitualLiteralFreeUnitSource` bails. Triggered mana (Auras, Lens) not doubled at real taps; the projections echo it (disclosed over-credit, none in the list). | two Forests pay {4} not {5}; two copies: one Forest pays {4}; no stamp -> unchanged; Sol Ring pays {4}; Breeding Pool pays GG or UU, not GU (two Pools do); Gemstone Mine at 2 pays RR and keeps 1 counter; a committed SGC float = GGUU; executor and rollout payers agree on every case |

**Generic pieces.**
- **Defender-aware next-turn estimators** (`DefenderBarsNextTurnAttack`): a defender counts as a next-turn attacker only
  if it can lose defender itself (`self_lose_defender_cost`, optimistic about the {4}); every other defender counts 0.
  Used by `AuraHostKeyAttackSum` / `AuraHostKeyTeamDamage` (the `!now` branch) and by Terastodon's `ProjectEtbDestroyK`
  next-turn power (Q4: a defender is no longer free power; the projected count and the Forests-first order stay).
- **Interchangeable ability-less bodies except power** (Q5; `MTG_POWER_ONLY_BODY_FOLD`, DEFAULT ON, =0 off; autonomous play
  only): `CardDefinition::ability_less_body` (nonlegendary `vanilla_creature`, no params, evasion keywords only; derived at
  load, fails closed) and `PowerOnlyBodyFold`: a body is dropped when another hits at least as hard and is no harder to
  cast. Applied to the transmute name axis (Grozoth's transmute: Winnower 11 over Apex Altisaur 10; Iona is legendary and
  stays). Grozoth's ETB and Myojin's put take every card, so there is nothing to fold there. Tooth and Nail is G3's
  (call `PowerOnlyBodyFold` on its library-pick names).

**Deviations from the drafts.**
- `PermanentManaYield` is NOT multiplied by Mana Reflection (it is also the `yield_override` fed into `AddSourceToPool`, which
  now echoes; multiplying both would credit x4). It is a ranking input (untap priority, tap order); the doubling is uniform
  across a controller's sources.
- No same-line credit for a Reflection cast earlier in the SAME main (Extraplanar Lens has one: `SameLineLensBonus` in the
  bound, the gate and `consider()`). "Cast Reflection, then spend the doubled mana" is found across mains (the next root
  sees the doubled taps), not inside one plan. Owed if the deck's lines need it.
- The Gargoyle counter is COUNTED but not applied on the Garth, madness, suspend, Remand-chain and ripple cast routes (none
  is reachable in this list); disclosed in the card's bracket note.
- Main-2 Grozoth unlock is still offered when nothing attacks after it (harmless: it only costs {4} the plan does not use).

**Full `mtg-test`** (built at `d0ed63244`, src = `3517c3844`, `./build.sh release -- --target mtg-test`, `MTG_BUILD_JOBS=4`): **5,517 / 5,517 test cases, 3,899,223 / 3,899,223 assertions pass** (rc 0).

**Byte-identity** (old = the `368d2ca2d` Release binary, src identical to `27c5ecd02`; new = `3517c3844`; one pooled batch per
binary, 4 threads, `MTG_PGO=0`, `MTG_RSS_CAP_GB=12`): **BYTE-IDENTICAL** on a manifest covering EVERY suite deck -- 81 decks,
two smoke rows each (distinct depth / budget / format), <= 4 games a row: 162 jobs, 648 games, every job's avg / digest /
units and every per-game log equal (`build/scratch/claude/grozoth/g2/bi_manifest.json`, logs `g2/bi_*`). A first run
differed on ONE number (Merfolk Turns d3 units 57002 -> 57118, avg / digest / logs equal); the re-run showed the OLD binary
itself moves on that row between pooled runs (57002 then 56950; 56950 standalone for both binaries), i.e. pre-existing
pool nondeterminism in that row's units, not a G2 change (`g2/bi1/`). The counter count was gated to Gargoyle decks
anyway (`3517c3844`), so no other deck's GameState carries it.

**For G3.** (1) The deck routes to AntiLifegainProvider (fetches); the provider-required check flags Grozoth's
`etb_tutor_hand_count` (TutorHandPut) as engine-default -- the GrozothProvider should implement it (the full count, Q3). (2)
`PowerOnlyBodyFold` for the Tooth and Nail library picks. (3) `PutFromHandContested` is the contested list for Myojin and
T&N's put set. (4) The Terastodon projection check.

### G2 USER questions (defaults taken; nothing blocked)
18. Mana Reflection has no same-main credit ("cast Reflection, then spend doubled mana in the same plan" is found only
    across mains). Build the Lens-style same-line credit (bound + gate + `consider()`) now, or wait for G3's sanity games
    to show the line matters? [wait for evidence]
19. `MTG_POWER_ONLY_BODY_FOLD` (your Q5 "on, behind a lever") also treats mana COST: a body is folded only under one that
    is no harder to cast (pips subset, mana value <=), and legends never fold. OK? [yes]
20. Pre-existing: Merfolk Turns' d3 smoke row's `units` differ between two pooled runs of the SAME binary (avg / digest /
    logs equal). Pool nondeterminism is a defect by your ruling; it is outside G2's scope -- record it for a separate fix?
    [record it]

## G3 -- GrozothProvider, Tooth and Nail, land folds, Terastodon, cost (integrator G3, 2026-12-25)
Commits on `grozoth-analysis` (local, not pushed): `df3e90bae` (a `cherry-pick -x` of `dcb982347` from the local
`costbar-065` branch: print-only `bottom_msec=` / `bottom_work=` per batch job, needed to read the cost bar; digests
unchanged; NOT G3's own work), `60dd61505` (the provider, folds, tests), `55dcbb646` (pool audit by interned pointer,
play-neutral). Unit tests: `test/unit/test_grozoth_provider.cpp` (in `mtg-test` and `mtg-test-karoo`).

| Item | Built | Evidence |
|---|---|---|
| Routing | `GrozothProvider` on `tutor_exact_mv` / `self_lose_defender_cost`, or two of {divinity put, `tap_mana_doubler`, first-noncreature counter, `dig_take_colorless`}; checked right before Last Stand | the deck routes (was AntiLifegain); a list swap keeps it; a stray Gargoyle in another list does not; `RequiredHeuristicGaps` empty |
| TutorHandPut (Q3) | Grozoth's ETB takes the full count | 5 MV-9 copies to hand |
| Fetch policy (Q7) | width 1, no hold, hand-aware: U/W pip deficit of the hand's nonland cards (+ transmute U) against lands/rocks in play and non-fetch lands in hand; Forest first under Fastbond with no untapper and no deficit; else Breeding Pool < Temple Garden < Forest | four order cases + width 1 |
| Winless certificate | `MTG_GROZOTH_WINLESS_CERT` (DEFAULT ON, heurarm slot; a proof, applied at every budget): two players, we are active, opponent alive / not decked / no poison / library > 1, our whole pool audited (the 26 names; definition-less non-haste creature tokens allowed). Proof iff the power of our creatures that did not enter / change control this turn (tapped and defender bodies included: an over-estimate) < opponent life. Nothing in the pool grants haste, pumps, double strike, or deals noncombat damage to a player | Apex 10 + Grozoth 9 (sick Winnower excluded): proof at 20, none at 19; unknown card / inactive player / poison / lever off: no proof |
| Tooth and Nail | `MTG_GROZOTH_TN_FOLD` (DEFAULT ON, slot), both modes and entwine stay searched: (F1) entwine with an empty put is rejected; (F4) a put set of < 2 that leaves out an uncontested available creature is dominated (available = hand creatures, + the library picks under entwine; contested = `PutFromHandContested` or a mandatory own-noncreature destroy ETB; a legend we control or already put never forces a slot; one copy counted); Q5/Q19 `PowerOnlyBodyFold` on the library picks (a pick is rejected while a dominating ability-less body has an unpicked library copy) | each fold case, lever off, the menu shrinks with all 3 modes kept |
| F3 land-entry commutation | `MTG_GROZOTH_LAND_ORDER` (DEFAULT ON, slot) through the adopted `MTG_FOLD_LAND_ORDER_SEEN` dedup (`LandEntryOrderClass`): Forest and Gemstone Mine class 0; a shock land class 0 only with exactly one untapper; everything else (Karoos, fetches) unfolded | class cases |
| F6 equivalent fetches | `MTG_GROZOTH_FETCH_FOLD` (DEFAULT ON, slot) via `LandPlayOffered`: a fetch is not offered while a name-smaller fetch with the same cost finds the same set over every land in the library | Heath + Foothills: one offered; a Mountain in the library: both; lever off: both |
| F5 second Azusa | `MTG_GROZOTH_REDUNDANT_LEGEND` (DEFAULT ON, slot): new hook `DecisionProvider::DuplicateLegendDominated` (base = `DuplicateLegendCastDominated`, byte-identical); Grozoth proves Azusa's tie on an audited pool, so the second hand copy is never cast (the copy-in-play half was already the base template prune) | 1 hand copy offered (2 with the lever off, 0 with a copy in play, an unaudited pool declines) |
| Terastodon (Q4) | projection verified: `ProjectEtbDestroyK` counts a defender only if it can lose defender itself (Grozoth counted, optimistic about {4}). Destroy-order proposal `MTG_GROZOTH_TERA_ORDER` (DEFAULT OFF, slot): Exploration / Fastbond with no land in hand, then a surplus Amulet, then Forest, Gemstone Mine, shocks, other, Karoo, Sol Ring, Mana Reflection | K=0 at opponent life 18 and K=1 at 21 on a Grozoth + Terastodon board; default order Forest before Sol Ring; proposal order |

**Deviations.**
- **Not built, as not strictly sound** (they change which cards stay in the library, i.e. future draws; candidate USER
  proposals): A-F3 "fewer T&N library picks is dominated" and A-F5 "a Grozoth in the put makes the other MV-9 picks
  redundant".
- **Two-Karoo ping-pong fold not built**: G3 did not finish a soundness proof for it (the brief asked for it only "if
  provable"); it is left for a later integrator.
- F3 is the adopted SEEN-dedup form (a class hook), not a new enumerator cut.

**Sanity + cost** (one pooled `mtg --batch`, `build/scratch/claude/grozoth/g3/cost_manifest.json`, binary = G3 minus the
Terastodon hook; default play identical: the G3 binary `60dd61505` replays the Grozoth d3 job to the same digest
`71403d2600d24ee0` and units 5,427,698, 4 threads, `MTG_PGO=0`, `MTG_RSS_CAP_GB=12`; shared box, load
~35-38 from other sessions, so wall is contended equally for every job; Grozoth with no profile and no value block =
d5 b20 + d3 b10, `ignore_play_profile`, seeds 2002+; Hinata = its suite shapes, 48 games each, same run):

| job | games | avg (won) | won | units | wall ms | bottom ms | bottom units | real ms/game | real units/game |
|---|---|---|---|---|---|---|---|---|---|
| Grozoth d5 b20 | 24 | 5.6667 | 22 | 8,074,556 | 4,036,374 | 3,005,051 | 4,844,633 | 42,972 | 134,580 |
| Grozoth d3 b10 | 24 | 5.6667 | 22 | 5,427,698 | 1,917,306 | 1,328,569 | 3,099,518 | 24,531 | 97,008 |
| Hinata d5 b30 (profile) | 48 | 5.4167 | 48 | 3,553,933 | 646,298 | 0 | 0 | 13,465 | 74,040 |
| Hinata d3 b10 | 48 | 5.4583 | 48 | 2,386,363 | 402,273 | 0 | 0 | 8,381 | 49,716 |
| Grozoth d5, G3 folds OFF | 24 | 5.7083 | 21 | 10,684,738 | 3,271,857 | 2,169,403 | 6,230,393 | 45,936 | 185,598 |
| Grozoth d3, G3 folds OFF | 24 | 5.7083 | 21 | 6,902,411 | 1,919,661 | 1,283,278 | 4,195,634 | 26,516 | 112,782 |

- **Cost bar: OVER.** Real-game cost (bottoming excluded) = **3.19x Hinata at d5** (2.93x at d3; units 1.82x / 1.95x),
  against the 0.65x bar. Mulligan and play settings were NOT changed. With bottoming included, d5 is ~168 s/game (12.5x).
  Peak RSS of the 4-thread batch 12.4 GB (past 3/4 of the cap several times); one game (seed 2007, gi 5) alone exceeds a
  4 GB single-game cap (aborted twice at 4 GB).
- **Win turns (d5):** 4,6,4,4,4,4,7,6,6,6,-,5,6,4,6,8,5,4,6,5,-,5,6,6 (gi 0-23). The two no-wins (gi 10, gi 20) are KEEPS
  of hands whose only lands are Karoos (a Karoo with no other land returns itself, so no mana until a non-Karoo land is
  drawn): a keep-policy matter for the mulligan stage, not a play defect (Q22).
- **The G3 folds, ON vs OFF (same seeds, same run):** win turns identical in 21 games, ON also wins gi 15 (T8) which OFF
  never wins; the other two no-wins are the Karoo keeps. Work: d5 -24.4% units (real game -27.5%, bottom trials -22.2%),
  d3 -21.4%. CPU did not fall with the units (d5 +2.9% cpu, d3 +7.8%): the removed nodes are cheap ones (units are not
  shape-neutral); the folds are sound, so by the collapse rule they stay ON.

**Where the work goes.**
- **Bottoming is 74% of d5 wall** (60% of units): before a keep table exists every mulligan's bottom plays out each
  candidate as a full game. Excluded from the bar; the mulligan stage removes it.
- **The real game: la_cand budget overrun.** gi 8 (seed 2010, no mulligan, 768,522 units, 79 s single-thread census,
  `g3/census2/g8.tsv`): 6 decisions; turns 1-4 each cost 4.1-14.5x the 18,000-unit budget, 78-94% in `la_cand` (the
  root lookahead candidate loop), 57K-239K candidates scored per decision (~2,000 per list, 125 lists on turn 2),
  memo hit 73-96%. Turn 2 board: Amulet, Breeding Pool, Sol Ring; hand Stirrings, Exploration, Mana Reflection,
  Gargoyle, Selesnya Sanctuary. The overrun guard in that loop is gated (`gate`), and nested lists are scored whole.
- **The per-unit cost: an unpriced odometer.** gi 12 (seed 2014, 1.27M units; census `g3/census2/g12.tsv`, 17.4 min
  single-thread, 250 MB): 97% of its units are bottom trials (96 trial decisions, 1,243,013 units, 1,027 s; the real game
  is 2 decisions, 31,678 units, 18 s). The trial decisions cost only 1.5-2.3x their budget in units but 60-73 s of wall
  each, because the enumeration odometer walks **5.4-6.2e8 positions per decision** (`space_odo`; 8.9e9 over the
  trials, ~7,200 positions per charged unit, against ~10 per unit in gi 8). Wall follows the odometer (~115 ns a
  position), and the units charged do not track those positions. Example: seed 2014 turn 3 of a trial, empty battlefield, hand
  Stirrings, Azorius Chancery, Azusa, Myojin, Selesnya Sanctuary, Tooth and Nail, Trinket Mage. The real game shows the
  same shape at ~4,000 positions per unit. This is the Hydras "flat odometer" class (`OdoFlatCut`) in a new shape, and
  it is the first lead for Q21.
- **gi 23** (seed 2025, 1.41M units; `g3/census2/g23.tsv`, 4.0 min single-thread): 93% bottom trials (a mulligan to 5:
  84 trial decisions, 1,311,016 units, 222 s); the real game is 4 decisions, 102,285 units, 18 s; ordinary odometer (~3
  positions per unit). **gi 5** (seed 2007, 1.12M units, 997 s in the batch) is the memory case below; its census died at
  the 4 GB single-game cap inside the bottom trials. Summary: of the four slowest d5 games, three are bottoming (gi 5, 12,
  23) and one is a real game whose decisions overrun their budget in `la_cand` (gi 8).
- **Memory: the selection walk.** For gi 5 (a bottom-trial game), first-touch page faults are 63% under
  `EnumeratePlansCoreOnBoard`'s selection walk (`eval_and_push` -> Plan copies/moves; 45% via
  `EnumeratePlansCrackFirst` / `EnumerateOrdinaryOrchardMenu`). The list never reaches the 10,000-plan
  `MTG_AXES_MEM_TRACE` point before 4 GB, so it is the walk itself, on hands that Grozoth's ETB / Myojin fill with big
  bodies and boards that Reflection / Amulet / Karoos make mana-rich. (perf, `/tmp/g3_pf5.data`, not kept.)

**Terastodon proposal** (`MTG_GROZOTH_TERA_ORDER=true`, same seeds, pooled batch `g3/tera_manifest.json`): d5 --
identical win turns in all 24 games (avg 5.6667); Terastodon was cast in 3 of the 23 traced games (gi 5, 16, 23).
d3 -- identical win turns in all 24 (avg 5.6667; Terastodon cast in the same three games). No measurable effect at this sample, so the USER's Forests-first order stays the default (Q4).

**Mana Reflection same-main credit (Q18): no evidence the line matters.** Reflection was cast in 5 of 23 traced d5 games;
in each, nothing castable was left that the doubled mana from the remaining untapped sources would have paid in the
same main (gi 1: Apex needs 9 with 1 untapped Pool; gi 8: Grozoth needs 9 with 2 untapped sources; gi 2 / 7 / 17: no
spell left). Default stays "wait".

**Byte-identity** (old = G2's binary, src `3517c3844`; new = `60dd61505`; G2's manifest: 81 decks, 162 jobs, 648 games;
one pooled batch per binary, 4 threads, `MTG_PGO=0`, `MTG_RSS_CAP_GB=12`): **identical** avg / digest / units and per-game
`.wins` / `.units` on every job but one number: Walls d3 gi 2 units (old 87,508, new 85,117; avg / digest / wins equal).
Standalone, BOTH binaries give 85,117, so the OLD binary moved in its pooled run: pool nondeterminism (same class as
Q20), not G3. Merfolk Turns did not wobble this time. `55dcbb646` touches only Grozoth's own audit.

**Tests.** `mtg-test-karoo`: 116 / 116 cases, 3,793 assertions (the G3 file: 10 cases, 459 assertions). Full `mtg-test` (src `55dcbb646`, `MTG_BUILD_JOBS=4`): **5,527 / 5,527 test cases, 3,899,682 / 3,899,682 assertions pass** (rc 0; `build/scratch/claude/grozoth/g3/mtgtest.out`).

### G3 USER questions (defaults taken; nothing blocked)
21. The deck is **over the cost bar** (real game 3.19x Hinata at d5 against 0.65x). By the suite rule it is not added
    and getting it into range is the first goal. The measured driver is the root lookahead candidate loop overrunning
    its budget 4-14x on Amulet / Karoo / Reflection boards, plus a memory-heavy selection walk. Start that performance
    work next (engine-side, not settings)? [yes]
22. The default keep keeps hands whose only lands are Karoos (2 of 24 sanity games never cast a spell). Keep policy is
    yours: leave it to the mulligan stage's keep table, or count a Karoo-only hand as land-less in the default keep now?
    [leave it to the keep table]
23. Two Tooth and Nail folds are not strictly sound because they change which cards stay in the library: "fewer library
    picks is dominated" and "a Grozoth in the put makes the other MV-9 picks redundant". Build either as a lossy lever
    to A/B? [no]
24. `MTG_GROZOTH_TERA_ORDER` (eat Exploration / Fastbond / surplus Amulets first, Sol Ring and Reflection last) showed
    no change on 24 + 24 games. Keep your Forests-first order and delete the arm, or keep the arm for a bigger sample?
    [keep your order; keep the arm OFF until a bigger sample]

## G4 -- real-game cost: the kill-only turn certificate fold (integrator G4, 2026-12-25)
Commits on `grozoth-analysis` (local, not pushed): `c09fb8b0c` (the fold, the per-game cost dump, the unit test) and the
ledger commits after it. Scratch (binaries, manifests, per-game logs): `build/scratch/claude/grozoth/g4/`.

**Where the real-game units went (verified, gi 8 = seed 2010, d5 b20, single thread).** G3's census showed 88% of the
game's 768,522 units spent after the decision budget was spent, 88% of them in `la_cand`. `MTG_LA_HIST` places them:
of 711,417 candidates scored inside rollouts, **695,441 sit in 223 TURN-5 lists** (avg 3,118 candidates, the largest
7,290) under `depth=1 fsnest=1 rnest=1` -- the per-turn solves of the FullSearchLine leaf rollouts (the T2-T4 lists
are 32-156 candidates). `MTG_BB_AXIS_CENSUS` on them: 95% cast Tooth and Nail, 78% are Karoo bounce variants, 57% drop
a Selesnya Sanctuary. And `[leaf-kill-only] armed_turns=219 candidate_rollouts_skipped=412,796 m1_cands=653,971`: they
are **kill-only turns** (`MTG_LEAF_KILL_ONLY`: the rollout's turn equals its cutoff, so only a kill this turn can change
its answer). Every one of those ~3,000 applies (unit + `GameState` copy + apply + combat) existed only to ask "does this
plan kill this turn?" -- on boards where nothing can attack (no creature in play before the turn; nothing in the pool
grants haste or deals noncombat damage), i.e. where Grozoth's certificate already PROVES the answer is no.

**The fold** (`MTG_GROZOTH_KO_CERT_FOLD`, DEFAULT ON, heurarm slot `GROZOTH_KO_CERT_FOLD`; new hook
`DecisionProvider::KillOnlyCertFold`, base false, `GrozothProvider` true). At the kill-only arming site in
`SimulateToEndImplBody`, when the provider opts in and `ProvenWinlessThisTurn` holds (and `MTG_WINLESS_CERT` is on), the
rollout returns `max_turns + 1` behind the `kInvalid` publish at once -- exactly what the played-out turn returns at the
next loop head (the cutoff test). Not for an extra-turn chain trial. Why it is an identity: the kill-only identity
already establishes that a non-killing turn ends this rollout with that no-win; the certificate proves no plan of the
turn kills (it covers the whole turn: main 1, combat, main 2, and the boundary -- the opponent's library > 1, no poison);
`FinishObservedContinuation` clears a no-win's continuation either way, and the leaf-table store sees the same return.
Under a finite budget it re-prices the units the turn's solve consumed (a play change, measured below); at an unlimited
budget it changes nothing the search returns. Opt-in per provider (the `NestedRoundWinStop` precedent), so the other
certificate decks (Beasts, Snow, Fungus, Gods, Maze's End) stay byte-identical until it is measured there (Q25).

Evidence:
- **`MTG_LEAF_KILL_ONLY_VERIFY=1`** (the reference fork is taken just above the fold, so every folded turn is replayed
  in full by the child and compared): Grozoth d5 b20 seeds 2002-2009 + d3 b10 seeds 3001-3008, bottom trials included,
  **12,336 verified rollouts, 0 MISMATCHES** (4,869 budget-cut pairs, all agreeing) (`g4/verify1/`).
- Unit test `Grozoth G4: a certified kill-only rollout turn returns its no-win without playing the turn`
  (`test_grozoth_provider.cpp`): fold ON -> no-win with the scope never armed; `=0` -> the same no-win with the
  kill-only solve run; certificate off -> played; the VERIFY reference agrees; a 10-power attacker into 10 life is not
  certified and the kill is found. `mtg-test-karoo` 117 / 117 cases, 3,852 assertions.
- **gi 8 single game**: 85.4 s -> **19.2 s**, la_cand candidates 676,778 -> 22,807, units 768,522 -> 110,076
  (decisions 25,089 / 33,153 / 23,477 / 10,355 / 18,000 / 2), same win turn (T6); 227 kill-only turns folded.
- **Byte identity, every other suite deck** (G2's manifest: 81 decks x 2 smoke rows, 162 jobs, 648 games; old = G3's
  binary `mtg.new2` = src `55dcbb646`, new = `c09fb8b0c`; one pooled batch per binary, 3 threads, `MTG_PGO=0`,
  `MTG_RSS_CAP_GB=12`): **identical** -- every job's avg / digest / units and every per-game `.wins` / `.units` file
  (`g4/bi_f1/`). No pool wobble this time (Walls / Merfolk Turns equal).
- Print-only harness addition: under `MTG_DUMP_UNITS` the batch also writes `<job>.gamecost` (`gi units bottom_units ms
  bottom_ms cpu_ms`), so the real-game cost (bottoming excluded) is readable per game.
- **Grozoth d5 b20 seeds 2002+ (24 games), fold ON vs G3 (the same seeds, fold absent):** win turns identical in 24 / 24
  (avg 5.6667, digest `9b9e6be2358f3802`); real-game units 134,580 -> 82,328 per game (-39%). Four games spent MORE
  units (gi 2, 7, 9, 17): a budget-bound decision spends the freed units deeper (re-pricing), as designed.

**Per-node fix: the T&N candidate predicate (`1791e50b2`).** The call-graph profile of gi 8 after the fold (1.7K
samples) is flat: `ApplyPlanDirect*` ~38% inclusive, `CollectActions` 17% (of which `ToothAndNailCandidateOk` 5.8%,
`GrozothPoolAudited` + `GrozothKnownCard` 4.8%: the pool audit ran on every T&N tuple the enumeration built, although
only an F1- or F4-shaped tuple can use it), `EnumeratePlansCoreOnBoard` 16%, `TapForCost*` ~10%. The audit now runs only
for a tuple F1/F4 can drop, and the power-only-body fold's tried set compares interned addresses instead of copying
every library name. Exact: Grozoth d5 seeds 2002+ replays to the same digest and the same per-game `.wins` / `.units`
files as `c09fb8b0c` (`g4/cost3/` vs `g4/cost2/`). Every other deck: the code is `GrozothProvider`-only.

**Cost vs Hinata after the fold and the predicate fix** (one pooled `mtg --batch`, `g4/cost3_manifest.json`, binary
`1791e50b2`, 3 threads, `MTG_PGO=0`, `MTG_RSS_CAP_GB=12`, peak RSS 6.4 GB; shared box, load ~24 from other sessions,
contending every job alike; Grozoth = d5 b20 / d3 b10 `ignore_play_profile` seeds 2002+, Hinata = its suite shapes, 48
games each; real game = total minus `bottom_msec` / `bottom_work`):

| job | games | avg | real ms/game | real cpu ms/game | real units/game | bottom ms | bottom units |
|---|---|---|---|---|---|---|---|
| Grozoth d5 b20 | 24 | 5.6667 | 17,598 | 17,561 | 82,328 | 1,065,080 | 4,164,451 |
| Grozoth d3 b10 | 24 | 5.6667 | 13,147 | 13,102 | 52,214 | 1,010,083 | 2,463,953 |
| Hinata d5 b30 (profile) | 48 | 5.4167 | 12,370 | 12,208 | 74,040 | 0 | 0 |
| Hinata d3 b10 | 48 | 5.4583 | 8,469 | 8,449 | 49,716 | 0 | 0 |

**Ratio as measured in that run: d5 1.42x (cpu 1.44x, units 1.82x -> 1.11x); d3 1.55x (units 1.95x -> 1.05x). RETRACTED
as a wall ratio -- see "The cost ratio, measured interleaved" below: a pooled batch runs every Grozoth game before every
Hinata game (job weights), so on this shared box the two decks were timed under different contention; the units column
stands.** Still over the 0.65x bar. What is left is no longer a branching defect of the kind the fold removed: units per game are
now within 5-11% of Hinata's, and units are set by the budget (18,000 per d5 decision; the decisions spend it, with the
overrun the 25x pass ceiling allows), so the remaining gap is mostly the cost PER UNIT (Grozoth 0.214 ms vs Hinata 0.167
ms at d5): a Grozoth turn-step applies longer plans (T&N tuples, Karoo bounces, Amulet untaps, fetches) than a Hinata
one. See Q26.

**The certified-floor wave skip (`2d8b4b509`; `MTG_GROZOTH_WAVE_FLOOR_FOLD`, DEFAULT ON, heurarm `GROZOTH_WAVE_FLOOR_FOLD`;
new hook `DecisionProvider::CertFloorWaveFold`).** Every deferred wave phase of `SolveWithLookahead` and `FSLineWin`
(breakpoint waves, group waves, Revelation package waves) takes a variant only on a STRICTLY earlier win turn than the
node's best. When the certificate proves the node's turn winless, no variant can win before turn + 1, so once the best
already wins by turn + 1 the phases cannot change the node's answer: they are not walked. (The existing exact tie prune
dropped each such variant only after its unit, its `GameState` copy, its apply and its combat.) Declined when the next
turn may share the round (extra / free turns). An identity for the node's result at every budget; under a finite budget
it re-prices.
- `MTG_CERT_FLOOR_VERIFY=1` (evaluates the predicate, walks the waves anyway and compares the node's best): Grozoth d5
  seeds 2002-2009 + d3 seeds 3001-3008, bottom trials included: **6,442 checked, 0 MISMATCHES** (`g4/fverify1/`).
- Unit test `Grozoth G4: a certified turn whose best wins next turn walks no strictly-better-only wave`: on / `=0` /
  certificate off give the same win turn (6); skips only when on; units on <= off. `mtg-test-karoo` 118 / 118.
- gi 8 (seed 2010) d5, single thread: units 110,076 -> 90,254, wall 16.4 s -> 11.0 s, same win turn (T6); wave rollouts
  pruned after their apply 18,013 -> 0; T1 decision 6.7 s -> 2.4 s.
- **Byte identity, every other suite deck** (162 jobs / 648 games, the binary with all three G4 commits against src
  `55dcbb646`): identical aggregates and per-game `.wins` / `.units` (`g4/bi_f3/`).

**Held-out paired A/B of the kill-only certificate fold** (seeds 4001+, 24 games per arm and depth; ON = `c09fb8b0c` /
`1791e50b2`, which replay identically; OFF = the same binary with `MTG_GROZOTH_KO_CERT_FOLD=0`; `g4/cost2/`, `g4/ab3/`):

| shape | avg ON | avg OFF | ON faster | ON slower | same | real units/game ON | OFF |
|---|---|---|---|---|---|---|---|
| d5 b20 | 5.2500 | 5.2917 | 1 (gi 1: T3 vs T4) | 0 | 23 | 100,747 | 128,474 |
| d3 b10 | 5.2917 | 5.2917 | 0 | 0 | 24 | 75,757 | 97,184 |

No slower game, so there is nothing to root-cause. Bottoming units fell too (d5 18.07M vs 18.77M; d3 8.69M vs 9.47M).
**The A/B's wall column is not usable:** the d3 ON job ran beside the OFF arm's 24-minute gi 11 (10.7M units, RSS
9-12 GB) and two of my builds, the OFF job ran at the end on a quieter box, and every ON game shows the same ~1.5-2x
per-unit inflation, including games where the fold barely fires. Interleaved single-thread re-timing of three light d3
games (gi 14 / 15 / 19, ON / OFF alternated, two reps): 4.17 / 4.06, 1.13 / 1.58, 3.75 / 3.63, then 4.26 / 4.18, 1.35 /
1.73, 3.61 / 4.19 s -- no ON penalty. Costs are compared only inside one pooled run (the cost tables above).

**The post-combat / horizon vouches (state-aware; `MTG_GROZOTH_POSTCOMBAT_INERT`, DEFAULT ON, heurarm
`GROZOTH_POSTCOMBAT_INERT`).** gi 4 (seed 2006) was the heaviest real game left (499,953 units, 64.6 s single-thread,
no bottoming, win T4): its T2 decision ran into the 25x pass ceiling (450,033 units, two aborted passes), and
`MTG_LA_HIST` put **253,178 of its 310,657 rollout candidates in SIX turn-8 lists** (42K each: T&N tuples x Karoo
bounces x land choices) -- the HORIZON turn, where the kill-only identity stands down because the no-win leaf is graded
there. The engine already has the identity for that turn (`MTG_HORIZON_M1_NO_REACH` / `MTG_HORIZON_M2_NO_REACH`,
Buyback perf): a deck that vouches no main-1 action can add the turn's damage (and nothing after combat can kill or move
the life-only grade) gets an idle horizon main 1. Its vouches were stateless; Grozoth's holds only on some states, so the
change adds STATE-AWARE forms (`DecisionProvider::PostCombatCannotKillHere` / `HorizonM2GradeInertHere` /
`HorizonM1GradeInertHere`, each defaulting to its stateless vouch, so every other deck is unchanged by construction) and
the four engine sites (`MTG_KO_M2_NO_REACH`, `MTG_FSL_EDGE_NO_REACH`, `MTG_HORIZON_M2/M1_NO_REACH`) read them.
Grozoth's: with an AUDITED pool nothing after combat deals damage, drains, poisons, mills, wins or grants an extra
combat; and main 1 can add damage only through an attack-capable Grozoth's "{4}: loses defender" (every other main-1
action adds summoning-sick bodies), so the main-1 vouch is withdrawn while one is on the battlefield.
- gi 4: **499,953 -> 177,124 units, 64.6 s -> 18.6 s**, same win turn (T4); 2,924 horizon main 1s idled; aborted passes
  2 -> 1 (waste 451K -> 23K units).
- Unit test `Grozoth G4: the post-combat / horizon vouches -- an idle horizon main 1 returns the same answer`: same no-win
  with the vouch on and off and fewer units on; a 10-power attacker into 10 life still kills on the horizon turn; an
  attack-capable Grozoth withdraws the main-1 vouch; a card outside the pool withdraws all three. `mtg-test-karoo`
  119 / 119.
- **`MTG_HORIZON_INERT_VERIFY=1`** (new diagnostic: at every fold, replay the horizon turn from the same state with the
  vouches withdrawn and as folded, unbudgeted, and compare the rollout's return and published grade): Grozoth d5 seeds
  2002-2009 + d3 seeds 3001-3008, **72,099 checked, 18 differ -- and in every printed case the FOLDED line is the better
  one**: the reference publishes own death (`kOwnDeath`) where the fold publishes a real grade. All printed cases are
  the same board: our life 1, Fastbond in play, a hand of Breeding Pool / Windswept Heath / Gemstone Mine. The horizon
  turn's plan there is the playout beyond the search window, which plays its lands into Fastbond / shock / fetch life
  payments and dies; the idle plan (the vouch's contract: "every main-1 plan scores AT MOST what the idle plan scores")
  survives. So this is not a byte identity on Grozoth: it replaces a self-killing horizon playout by the dominant idle
  line in 0.025% of folds, and never returns a worse leaf. Treated as a play change (A/B below).

**The cost ratio, measured interleaved (the only wall ratio in this section to trust).** The pooled cost batch orders
work by job weight, so every Grozoth game runs before every Hinata game; on this shared box (load 15-24 from other
sessions, varying through the run) the two decks were timed under different contention. Measured: Hinata's real ms/game
was 12,370 in `g4/cost3/` and 7,102 in `g4/cost5/` for the SAME games (identical digests and units). So the cost runs are
now INTERLEAVED: every game is its own single-game job (`seed = base + k`, `game_index = k`, the pairing contract, so each
game replays exactly as in its job -- checked: identical units), ordered G, H, H per depth by explicit descending
weights (`g4/cost6_manifest.json`, aggregator `g4/cost_il.py`), 3 threads, `MTG_PGO=0`, `MTG_RSS_CAP_GB=12`.

| binary | Grozoth d5 real ms/g | units/g | Hinata d5 ms/g | units/g | **d5 ratio** | Grozoth d3 ms/g | units/g | Hinata d3 ms/g | **d3 ratio** |
|---|---|---|---|---|---|---|---|---|---|
| G4 (`fa2c43b4f`) | 23,384 | 64,234 | 9,107 | 74,040 | **2.57x** (units 0.87x) | 13,344 | 41,916 | 6,523 | **2.05x** (units 0.84x) |

(The non-interleaved `g4/cost5/` run of the same binary agrees: 2.58x / 1.98x.) **Real-game units are now BELOW
Hinata's** (G3: 1.82x / 1.95x), but a Grozoth unit costs ~2.8x a Hinata unit (0.364 vs 0.123 ms at d5; 0.318 vs 0.131 at
d3). So the remaining gap to the 0.65x bar is per-node cost, not branching: by the collapse rule's own terminating
diagnosis ("whatever remains is not branching related"), the next step is allocation / evaluation profiling of a
Grozoth turn-step (the G4 call-graph profile, taken before the horizon vouch: `ApplyPlanDirect*` ~38%, `CollectActions`
17%, `EnumeratePlansCoreOnBoard` 16%, `TapForCost*` ~10%, `BpEnumEntryFor` 9%). The same interleaved measurement of the
G3 binary (the "before" under this method, `g4/cost7/`) died at the 12 GB RSS cap (rc 137, peak 12.6 GB, 3 threads)
after 36 of its 144 single-game jobs; see G5 for the paired subset it did produce.

**G4 USER questions (defaults taken; nothing blocks on them).**

25. Extend the two certificate identities (the kill-only turn fold and the certified-floor wave skip) to the other decks
    that implement `ProvenWinlessThisTurn` (Beasts, Snow, Fungus, Gods, Maze's End, Eldrazi Displacer Flicker)? Each is
    an identity on its certificate, but under a budget it re-prices, so it moves those decks' play and GT and needs their
    own A/B. [Grozoth only for now; each deck's opt-in is one override line plus its measurement]
26. Grozoth is still over the cost bar: real game 2.57x Hinata at d5 / 2.05x at d3 (interleaved), with real-game units
    now 0.87x / 0.84x of Hinata's. The remaining gap is per-node cost (~2.8x per unit). By the suite rule the deck is not
    added. Do you want to grant one of the "rare exceptions" (USER 12-23), or keep it out until per-node work closes the
    gap? [keep it out; per-node profiling of a Grozoth turn-step is the next step]

**Byte identity of the vouch change, every other suite deck** (`g4/bi_f6/`, binary `fa2c43b4f` vs src `55dcbb646`, 162
jobs / 648 games, one pooled batch, 3 threads): every aggregate and per-game file identical EXCEPT Maze's End d3 smoke
gi 2, units 7,691 -> 7,590 with the same digest and win turn. Not the change: the Maze's End job re-run alone (1 thread)
gives 7,691 with both the old and the new binary, four runs out of four. It is the pooled-run units wobble already known
on Walls d3 gi 2 and Merfolk Turns d3 (Q20), seen here on a third deck. (A pool nondeterminism is a defect in its own
right; this sighting is recorded for whoever takes Q20.)

## G5 -- per-node cost (integrator G5, 2026-12-25)
Scratch: `build/scratch/claude/grozoth/g5/`. Commits on `grozoth-analysis` (local, not pushed) are listed per item.

**The G3 "before" under the interleaved method (`g4/cost7/`).** The run of the G3 binary (src `55dcbb646`,
`g4/cost6_manifest.json`, 3 threads) died at the 12 GB RSS cap (rc 137, peak 12.6 GB) after 36 of 144 single-game jobs,
so there is no full-sample "before". What it did finish, paired game by game with the G4 run (`g4/cost6/`) on the SAME
games (win turns identical in every pair):

| job (games done) | G3 real ms/g | G3 real units/g | G4 real ms/g (same games) | G4 real units/g |
|---|---|---|---|---|
| Grozoth d5 (gi 0-4, 6) | 20,070 | 134,298 | 6,454 | 61,244 |
| Grozoth d3 (gi 0-4) | 20,989 | 94,398 | 6,959 | 51,345 |
| Hinata d5 (13) | 9,640 | 66,714 | 5,345 | 66,714 |
| Hinata d3 (12) | 4,826 | 34,194 | 2,638 | 34,194 |

Hinata replays the same games with the same units in both runs yet costs 1.8x more wall in cost7: the box was that much
busier (another session plus my profile build). Within each run, on this subset: G3 **2.08x** Hinata at d5 / **4.35x**
at d3; G4 **1.21x** / **2.64x**. The subset holds the light games (gi 0-6); the full-sample G4 figure is 2.57x / 2.05x.

**Where the per-unit gap comes from: a few games, not every node.** Per game (G4 binary, `g4/cost6/`), most real games
cost 0.06-0.15 ms per unit, the same range as Hinata (0.123 at d5). The average is carried by a handful of outliers:

| game (d5) | real ms | real units | ms/unit | what the census shows |
|---|---|---|---|---|
| gi 20 (seed 2022, no win: Karoo-only keep) | 178,067 | 223,724 | 0.80 | T6 and T7 main-1 decisions: 55 s and 49 s for 19,915 and 7,856 units; each ran a second ID pass that was ABORTED (17,844 and 5,075 units wasted) |
| gi 7 (seed 2009) | 28,247 | 104,909 | 0.27 | T4: 29 s, 61,345 units, 357K enumeration walks, 1.46M new-only checks |
| gi 11 (seed 2013) | 25,333 | 83,412 | 0.30 | T2: 23 s, 48,074 units; greedy-walk odometer 17.2M positions |
| the other 21 | 329,569 | 1,129,613 | 0.29 avg (0.06-0.15 typical) | |

gi 20 alone is 32% of the d5 real-game wall (178 of 561 s). Without it d5 would read 1.83x Hinata, still over the bar.
gi 20's two heavy decisions (`g5/g20c/census.tsv`, single thread, 201 s for the game) are FullSearchLine breakpoint
waves on an Exploration + three-Karoo board (hand Apex Altisaur, Azorius Chancery, Azusa, Breeding Pool, Fastbond,
Selesnya Sanctuary, Simic Growth Chamber; battlefield Exploration, Selesnya Sanctuary): `u_fs_bp_wave` 16,884 of the
T6 decision's 19,915 units, with 1.55M enumeration walks (78 per unit) and 2.31M new-only candidate checks behind them.
The units are not where the time goes. Each wave variant's apply reaches several breakpoints (Karoo bounces, the
Exploration drop), and each one derives a full continuation list. Units do not charge that, so a unit costs 2.8 ms
there instead of ~0.1. The second ID pass is then rolled back after ~45-50 s, and nothing from it is used. The abort
fits the priced per-decision ceiling (`MTG_DECISION_PRICED_X` = 100: 18,000 units x 25 us x 100 = 45 s priced); that
attribution is checked below.

**Profile of gi 20** (`./build.sh profile` at `fa2c43b4f`, `perf record -F 49 --call-graph dwarf`, 9.6K samples,
`/tmp/g5_g20_cg.data`, aggregated by `g5/tools/stk.py`). Inclusive: `BpEnumEntryFor` 40.0% (the breakpoint continuation
cache; its derivations `BpDeriveContinuationList` 30.3%), of which `BpCanonFront` (an unbranched breakpoint taking the
list's front) 26.4%. `EnumeratePlansWithLandUncached*` 52%: per land option, `EnumeratePlansCrackFirst` ->
`EnumerateOrdinaryOrchardMenu` -> `EnumeratePlansCoreOnBoard` 43.7%, and the Karoo land-first-under-an-untapper
enumeration (G1 D4) 15.5%. `PbAxesAndTwins` / `AppendSubdecisionAxes` 8.7%, `PlayLandByName` 8.5% (the Karoo legality
probe, which runs the bounce), `BpEnumBuildKey` 4.75%, `BounceSearchCandidates` 2.9%. Self time is flat: the top entry
is `CollectActions` at 8.1% (no hot loop: its hottest instruction is 0.5% of the game), then `operator new` 4.4%,
`EnumeratePlansCoreOnBoard` 4.0% and the `GameState` copy 3.3%. **No hot spot carries the gap. It is the VOLUME of
uncharged continuation derivations per charged unit** on Karoo / Exploration / Amulet boards. Every such derivation
enumerates the whole menu once per land option and Karoo bounce candidate.

Consequence for play-neutral work: a change that only makes an operation cheaper in wall keeps play byte-identical,
including when the priced ceiling binds, because the ceiling counts fixed integer prices, not wall. A change that
removes counted work (fewer derivations, enumerations or applies) moves the priced trip point. That is a re-pricing:
a play change, measured by A/B. Exact per-operation savings on a flat profile are worth a few percent at most.

**Exact per-operation cuts (`41a79d694`).** `BounceSearchCandidates` built a `std::string` fold key per candidate
inside every Karoo apply (`"T|<name>|<dep>"` / `"T*c"`); it now compares a value struct over the interned name
address. Interned names are canonical, so the equivalence classes are the same. The bounce-axis sizing's distinct-name
sets hold interned addresses, and Grozoth's redundant-legend fold compares Azusa's name by address. No counted work
changes, so play cannot move, even where the priced ceiling binds. Together these were ~1.5-2% of gi 20's samples, so
the wall effect is below the noise of a shared-box run.
- Byte identity, every other suite deck (G2's manifest, 162 jobs / 648 games, binary `g5/mtg.m1` against `g4/bi_f1`'s old
  arm = src `55dcbb646`, 1 thread, `MTG_PGO=0`): **identical** aggregates and per-game `.wins` / `.units`
  (`g5/bi_m1/`). The Maze's End / Walls / Merfolk Turns pooled wobble did not show up this time.
- `mtg-test-karoo` 119 / 119 cases, 3,970 assertions.
- Full `mtg-test` (src `74ce2b289` = `41a79d694`, `./build.sh release -- --target mtg-test`, `MTG_BUILD_JOBS=3`, run at
  `MTG_RSS_CAP_GB=4`): **5,530 / 5,530 test cases, 3,899,859 / 3,899,859 assertions pass** (rc 0; `g5/unit.log`).
- Grozoth: the final interleaved cost run below doubles as the replay check (same per-game jobs as `g4/cost6/`).

**Held-out paired A/B of the post-combat / horizon vouch (`MTG_GROZOTH_POSTCOMBAT_INERT`, `fa2c43b4f`).** Seeds 4001+,
24 games per arm and depth, binary `g4/mtg.f6` (= `fa2c43b4f`). ON is the default; OFF sets
`{"MTG_GROZOTH_POSTCOMBAT_INERT": false}`. Every game ran as its own single-game job (`seed = 4001 + k`,
`game_index = k`). The pooled 24-game jobs died at the 12 GB cap twice (`g5/ab1/`: seed 4012 = gi 11 in flight; `g5/ab2/`:
gi 23 both arms in flight). So gi 11 and gi 23 ran as 1-thread batches, one at a time, at the 12 GB cap (`g5/hv_*/`),
and everything else ran in `g5/ab2/` (d5, 2 threads) and `g5/ab3/` (d3, 1 thread, 8 GB cap):

| shape | avg ON | avg OFF | ON faster | ON slower | same | real units/g ON | OFF | all units ON | OFF |
|---|---|---|---|---|---|---|---|---|---|
| d5 b20 | 5.2500 | 5.2500 | 0 | 0 | 24 | 105,573 | 107,577 | 13.90M | 21.42M |
| d3 b10 | 5.2917 | 5.2917 | 0 | 0 | 24 | 87,554 | 89,357 | 6.58M | 11.42M |

No slower game, so there is nothing to root-cause. Win turns are identical in all 48 pairs. Total units fall 35% at d5
and 42% at d3, almost all of it in the bottom trials. gi 11 (seed 4012) at d5: ON 3.31M units / 1,134 s, OFF 10.38M
units / 864 s. Wall in that pair is contended differently (the runs did not overlap in time); the units are the
comparable figure. The vouch stays DEFAULT ON (a dominance identity, with the 18 verify differences all in its favour; see
G4 and `docs/design/horizon-playout-suicidal-land-plays.md`).

**Cost vs Hinata after G5, interleaved** (`g4/cost6_manifest.json`, binary `g5/mtg.m1` = `41a79d694`, 1 thread beside
my other 1-thread runs, `MTG_PGO=0`, `MTG_RSS_CAP_GB=12`, peak 6.1 GB; `g5/cost_m1/`). All 144 single-game jobs (24 + 24
Grozoth, 48 + 48 Hinata) replay to the SAME avg / digest / units as the G4 run `g4/cost6/` (`g5/tools/ident.py`), so the
G5 change is play-neutral on Grozoth too:

| binary | Grozoth d5 real ms/g | units/g | Hinata d5 ms/g | **d5 ratio** | Grozoth d3 ms/g | units/g | Hinata d3 ms/g | **d3 ratio** |
|---|---|---|---|---|---|---|---|---|
| G4 (`fa2c43b4f`, `g4/cost6/`) | 23,384 | 64,234 | 9,107 | **2.57x** | 13,344 | 41,916 | 6,523 | **2.05x** |
| G5 (`41a79d694`, `g5/cost_m1/`) | 16,860 | 64,234 | 6,720 | **2.51x** | 9,481 | 41,916 | 4,548 | **2.08x** |

The same, within the noise of a shared box. The absolute figures moved with the box load (Hinata's identical games are
26-30% cheaper in this run). **Still over the 0.65x bar.** By the suite rule the deck is not added. The remaining gap is
the structural one described above: decisions on Karoo / Exploration / Amulet boards spend far more uncharged
derivation work per unit, and the worst of them run into the priced ceiling. Closing it needs either fewer derivations
per unit (sound collapses of the continuation work; each re-prices under a budget, so each is a play change with an A/B)
or a different budget accounting for this deck (re-pricing; measure-and-report, see below). A few percent of exact per-operation savings
cannot close a 4x gap.

**Priced start gate measurement (`g5/gate1/`, finished 2026-12-26).** `g5/gate_manifest.json` pairs every Grozoth s2002
game (d5 + d3, 48 games) with the same game under `decision_priced_gate: true`, interleaved, binary `mtg.m1`, 1 thread. The
gate (`MTG_DECISION_PRICED_GATE`, default OFF) declines to START an ID pass whose projected priced cost does not fit the
decision's remaining priced allowance. **It never fired:** all 48 gated games have the same win turn, digest and units as
the ungated ones, gi 20 included (d5 avg 5.6667 both, real units/g 64,234 both; d3 5.6667 both, 41,916 both). The ungated
jobs are identical to `g5/cost_m1/` (`ident.py`: 48/48), so they double as a replay check. The gate cannot reach gi 20's
waste: its projection comes from the previous pass's priced cost, and gi 20's T6 depth-1 pass cost ~1e9 priced ns against
the depth-2 pass's 44e9 (G6 below). A lossy lever in any case, so it stays default OFF and measure-and-report.

**Queued after the bar (not in G5's scope):** extending the kill-only certificate fold and the certified-floor wave skip
to the other `ProvenWinlessThisTurn` decks (G4's Q25). Each is a sound fold, but each would move that deck's GT, so it
waits until Grozoth meets the bar.

### G5 USER questions
None. (Q27, on the re-pricing routes, was withdrawn: the standing rules settle it. A route that only re-prices a finite
budget, is inert at unlimited budget and stays searched-with-heuristics is allowed; "never change play settings" means
depth, budget and the mulligan / keep policy. A lossy route needs a held-out A/B and a USER decision and stays default
OFF. So the priced start gate and `MTG_PRICED_BUDGET` are measure-and-report.)

## G6 -- the bounce-land cycle rule, derivation census, gi 20's discarded pass (integrator G5 continuing, 2026-12-26)

### USER rulings received (verbatim)
- *"I see. I wonder if it makes sense not to count the bounceland cycle as a breakpoint. I think it does because the
  Bounceland is not a new card. It was in the hand originally and ends in the hand. Essentially we should be able to
  use the land drops there just as generators of mana."*
- *"Though I guess we need to be a bit careful to ensure we can multi-play those lands. If they were in hand
  originally and returned we should be able to play them again as part of the same plan or this won't work."*
- *"So that would be as true for the regular land you bounced as the bounce land you returned as-is."*
- On a land that started the turn on the battlefield: *"Yes, that simplifies things for now. We might want to try
  allowing replay of any bounced land without a breakpoint if skipping that more common breakpoint would be a notable
  saving. That could be particularly helpful for decks that don't have multiple land drops as they wouldn't even need
  to consider replaying."* and *"But this is a follow-up step."*
- Q27 (re-pricing routes) withdrawn by the coordinator: the standing rules settle it (re-pricing that is inert at an
  unlimited budget is allowed; lossy routes need an A/B and a USER decision).

### Confirmed by instrumentation: gi 20's discarded passes are the PRICED ceiling
`MTG_IDPROJ_TRACE` now prints `[idproj-abort]` with the predicate of `SearchBudget::OverrunQuiet` that tripped (print
only). Seed 2022 gi 20 d5 b20 (`g6/ab20/`):

| turn | pass | why | units (decision) | priced used / limit (ns) | the pass's own priced |
|---|---|---|---|---|---|
| T6 | d=2 | 0x8 priced ceiling | 19,915 / 18,000 | 45.006e9 / 45e9 | 43.95e9 |
| T7 | d=2 | 0x8 priced ceiling | 7,856 / 18,000 | 45.065e9 / 45e9 | 44.14e9 |

The unit overrun ceiling (452k) is nowhere near. The depth-1 passes cost ~1e9 priced; each depth-2 pass costs ~44e9
(2.3 ms priced per unit against the 25 us nominal), almost all of it breakpoint-continuation derivation. So T6 and T7
commit depth 1. The pass starts because the start gate is unit-based and the units fit; the priced start gate
(`g5/gate1`, above) never fires either. The cure is the derivation volume (next section), which is also task 1.

### Derivation census (gi 20, binary `g5/mtg.m1` + diagnostics)
`MTG_BP_USE_CENSUS`: 882k storable derivations, 437,654 distinct keys; canon lookups 1.85M hits / 478k derivations
(164 Gcyc), eligible 517k / 399k (101 Gcyc). Of the 478k entries the canon derived, 21k were ever read by a branching
consumer. New diagnostic `MTG_BP_REPEAT_WHY` (print only) classes each derivation by what happened to its key last
time:

| game | first | evicted (shadow-stored, then cleared at the 8,192 cap) | unstorable before | other |
|---|---|---|---|---|
| gi 20 (d5, s2022) | 445,519 (266 Gcyc) | 438,713 (202 Gcyc) | 8,356 (6 Gcyc) | 217 |
| gi 7 (d5, s2009) | 28,774 (15 Gcyc) | 268 | 25,988 (23 Gcyc) | 3 |

gi 7's unstorable repeats are all `read_cut` (`Cost::unstorable_why` 0x008, 32,428 derivations, 27 Gcyc): the
derivation read a SearchBudget predicate after the decision budget was exhausted, so nothing is stored and every lookup
re-derives (the Hydras P4 shape, but for SearchBudget readers, which the read-guard replay does not cover).

The repeats are COUNTED work: `[plan-ledger] muted_recomputes=0`, so every re-derivation is the priced ledger's
virtual cache (`pledger::t_bp`, capped at 8,192 and cleared when full) recomputing, not the real cache's residency.
Raising the cap (`MTG_BP_ENUM_CACHE_CAP=65536`, real and shadow) is therefore a RE-PRICING, not an exact memo: on gi 7
(ceiling never binds) units are identical (104,909 both), as the analysis predicts (storable derivations charge no
units, so the cap moves only `workctr::t_priced`); on gi 20 (ceiling binds) play changes (aborted passes 2 -> 1, waste
22,919 -> 5,780 units, wall 109 -> 128 s, RSS 0.44 -> 1.96 GB). Not adopted; measured only.

### The bounce-land cycle rule: built, and inert on the measured games (commit `d52d91df0`)
`MTG_BP_KAROO_CYCLE` (default ON, heurarm `BP_KAROO_CYCLE`): `SectionForgetHandExits` keeps a land that left the hand
onto the battlefield this section, so its return is not a hand entry. `mtg-test-karoo` 119 / 119, 3,970 assertions.

**It changes nothing on gi 20 or gi 7**: ON and `=0` give the same units (gi 20: 223,724 both) and the same section
census. Why: the old code already read the common cycle as old. The deferred Karoo is played AFTER
`SectionForgetHandExits`, so its own number is still in the snapshot when it returns itself, and a slot-played Karoo is
back in hand before the forget runs. The only case the rule adds is a land played from hand earlier in the SAME section
and then returned. With one land per plan, that case is rare.

Section-window armings by cause (`MTG_BP_SECTION_CENSUS`, searched applies; bit 0 hand entry, 4 extra drop, 5 every
gained card a land, 6 the plan's drop was a Karoo):

| mask | meaning | gi 20 | gi 7 |
|---|---|---|---|
| 0x00 / 0x40 | nothing fires | 52,214 / 0 | 4,495 / 1,452 |
| 0x10 / 0x50 | extra drop only | 15,602 / 52 | 4,515 / 2,957 |
| 0x71 | Karoo plan, returned land + extra drop | 34,196 | 3,971 |
| 0x31 | returned land + extra drop | 451 | 2,228 |
| 0x61 | Karoo plan, returned land, NO extra drop | 82 | 2,160 |
| 0x21 | returned land, NO extra drop | 75 | 3,074 |

So on Grozoth the site-10 continuation after a Karoo is driven by the EXTRA-DROP half (`LandDropNewlyOpen`, the
Exploration I3 rule): a drop is still open and a land is in hand, and that arms whether or not the bounce counts as a
hand entry. The returned lands that arm with no drop open (0x21 / 0x61: 157 on gi 20, 5,234 on gi 7) started the
section on the battlefield: the USER's follow-up case (queued, not built).

**Open for the next agent (in order, from `logs/grozoth/g6-handoff.md`):** in-plan replay of a regular land the Karoo
bounced (pin replay flag; design in the hand-off), the unit tests at d3 b0 / d8 b0, the held-out ON/OFF A/B, other
Karoo decks' byte identity. Then derivation caching and gi 20's pass. The real saving the USER's idea points at is in
the extra-drop half and in the follow-up (pre-existing land, no extra drop), not in the narrow rule.

## G7 -- the extra-drop half of the bounce-land rule (integrator G7, 2026-12-26)
Scratch: `build/scratch/claude/grozoth/g7/`. Commits on `grozoth-analysis` (local, not pushed) are listed per item.

### Coordinator clarification received (recorded as given)
G6 found the narrow rule inert on gi 20 / gi 7, because Grozoth's post-Karoo breakpoint comes from the EXTRA-DROP half
of site 10 (`LandDropNewlyOpen`: a drop still open with a land in hand). The coordinator's clarification of the USER's
intent: once in-plan replay works for both the Karoo returned as-is and a regular land it bounced, *"the extra-drop
breakpoint must ALSO not open when the only land(s) in hand that make it playable are ones that were in hand at the
plan root (or returned by the cycle and were in hand at the root) -- the plan already covers playing them."* Narrow
scope kept: a land that started the turn on the battlefield still opens a breakpoint when bounced (item 5, queued).
Same flag (`MTG_BP_KAROO_CYCLE`, default ON), same validation (unit tests at d3 b0 and d8 b0 against `=0`, held-out
A/B, other Karoo decks).

### Finding: the plan does NOT cover a second land from hand, so the literal reading is lossy
A `TurnSolver::Plan` carries ONE land drop (`TurnSolver.h`, the extra-drop twin's comment: *"a second / third land in one
main phase is reachable only through a re-solve after the first"*). The extra-drop breakpoint is that re-solve. So a land
that was in hand at the plan root but was NOT played by the plan (a Breeding Pool beside the Forest the plan played) is
playable this turn ONLY through it. Suppressing the breakpoint whenever every land in hand was in hand at the root makes
"Exploration: Forest, then Breeding Pool, then {G}{G}" unfindable at every budget. That breaks the completeness rule,
so it was not built. The guard is now a unit test (`Grozoth G7 guard`, both arms, d3 and d8, unlimited budget).

The sound sub-case is the parenthetical: every land in hand that makes the drop playable is one the cycle RETURNED
(played this section and back). Even there the plan covers it only partly. The Karoo self-loop pin replays the Karoo
inside the drop, but a deferred plan's replay comes after its casts, so "replay, then cast with that mana" still needs the
continuation. And Mana Reflection (in this deck) makes a cast-first order produce more mana than the land-first
enumeration (`G1 D4`) can express. Before building it, I counted how often it could fire.

**Census** (`MTG_BP_SECTION_CENSUS`, new print-only bits 7 and 8 at the section window, only when the extra-drop half
fires: 7 = every land in hand was in hand at the section root; 8 = every land in hand was played this section and is
back). Binary `g7/mtg.c1`, d5 b20, 1 thread; play identical to G6 (gi 20: 223,724 units both):

| game | extra-drop armings | bit 7 (literal reading would suppress) | bit 8 (sound sub-case) |
|---|---|---|---|
| gi 20 (s2022) | 50,301 | 15,654 (0x090 15,602 + 0x0d0 52) | **0** |
| gi 7 (s2009) | 13,677 | 7,472 (0x090 4,515 + 0x0d0 2,957) | **0** |

The bit-7 armings are exactly the multi-land turns the guard test pins: a non-Karoo land played (0x090), or a Karoo
played (0x0d0), with other lands from the root hand still in hand. The 0x071 / 0x031 armings (a Karoo returned a land that
started the section on the battlefield) are item 5's case, untouched. **The sound sub-case never fires on either game**,
so building it would be inert, and the literal reading is lossy. Neither was built. `MTG_BP_KAROO_CYCLE` stays as
committed in `d52d91df0` (the hand-entry half).

**1b, in-plan replay of a regular land the Karoo bounced.** Under the rule's section scope, "a land in hand at the plan
root that the Karoo bounces" must have been PLAYED in the same section first. A plan plays one land, so for a regular land
that needs a put-from-hand effect (Arboreal Grazer and the like). Grozoth has none. So the in-scope set on this deck is
the Karoo returning itself, which the G1b loop pin already replays inside the drop. The replay-flag design in the G6
hand-off is only useful under a TURN scope ("in hand at the start of the turn": a Forest played in an earlier section,
then bounced). That scope needs per-turn state in `GameState` (and in every state key), because the arming decision
feeds cached continuation lists. It belongs with item 5. Not built.

**Unit tests** (`test/unit/test_grozoth_amulet_karoo.cpp`, in `mtg-test-karoo`): the guard above, plus the Karoo lines
under both arms at d3 and d8, unlimited budget: (a) Amulet + two Explorations, hand Forest + Simic Growth Chamber +
Leatherback Baloth (the Forest from hand, the Karoo returning it or itself, a third drop, {G}{G}{G}); (b) G1 D1's
self-loop board (Serpent of Yawning Depths). Result below.
- `mtg-test-karoo`: **121 / 121 test cases, 4,574 assertions pass** (`g7/karoo_test.log`). Each line is found under
  both arms at d3 and d8 with an unlimited budget, and the guard passes under both arms (the committed rule does not
  touch the extra-drop half).

### Byte identity of the committed rule on every other suite deck (`g7/bi_c1/`)
G2's manifest (162 jobs / 648 games, 81 decks, including all 18 Karoo decks in the suite), binary `g7/mtg.c1` (src
`d52d91df0` + the print-only census bits) against `g4/bi_f1`'s old arm (identical to `g5/mtg.m1`), 2 threads,
`MTG_PGO=0`, 10.8 min: **161 of 162 jobs identical** in aggregate and per-game `.wins` / `.units`, every Karoo deck
included. The one difference: **`mill_smoke_d3_s1001` game 1, units 9,176 -> 9,036, same win turn and digest.** It
reproduces alone (1 thread, both binaries) and goes back to 9,176 under `MTG_BP_KAROO_CYCLE=0`, so it is the rule, not
pool noise. The cause is **Oboro, Palace in the Clouds** ("{1}: Return Oboro to its owner's hand"): a land played this
section that returns ITSELF is "a land played earlier in the same plan and returned", the rule's stated scope, so its
return no longer opens a site-10 breakpoint. Mill has no extra land drop, so the returned Oboro cannot be replayed this
turn, and the breakpoint it used to open re-decided nothing. Held-out A/B on Mill below.

Hazard noted (not seen in the suite): the rule assumes that a land back in hand is not a new option unless a drop is
open. A deck with a discard outlet or a hand-size reader, plus a self-bouncing land (Oboro) or a Karoo, could use the
returned land as discard fodder or as a hand count. The engine has no general "discard outlet" trait to gate on. No
suite deck combines them (the byte identity above). Same caveat as item 5's broad version.

### Held-out A/B of the committed rule (`MTG_BP_KAROO_CYCLE` ON vs OFF), in flight at hand-off
`g7/ab_main.json`: single-game jobs, Grozoth seeds 4001+k gi k (k = 0..23 except the heavy gi 11 and gi 23, which run
after it at 1 thread from `g7/ab_heavy.json`), d5 b20 and d3 b10, plus Mill 48 games at d5 b20 and d3 b10 (the deck
whose units moved). Binary `g7/mtg.c1`, 2 threads, 12 GB cap. **Partial result at hand-off: 27 Grozoth pairs (22 d5,
5 d3), win turn and units identical in every pair** (`python3 g7/abcmp.py g7/ab_main/logs`). The main batch then
finished (rc 0, 280/280, peak RSS 4.1 GB):

| shape | pairs | same win turn | faster / slower | pairs whose units moved | units ON | units OFF |
|---|---|---|---|---|---|---|
| Grozoth d5 b20 | 22 | 22 | 0 / 0 | 0 | 5,686,120 | 5,686,120 |
| Grozoth d3 b10 | 22 | 22 | 0 / 0 | 0 | 3,503,472 | 3,503,472 |
| Mill d5 b20 | 48 | 48 | 0 / 0 | 6 | 1,192,585 | 1,193,525 |
| Mill d3 b10 | 48 | 48 | 0 / 0 | 6 | 885,909 | 886,467 |

No slower game, so nothing to root-cause. On Grozoth the rule is inert on the held-out seeds, as on gi 20 / gi 7. On
Mill it saves units (Oboro) and never moves a win turn. The heavy pair (gi 11, gi 23) and the full `mtg-test` are
running in chain `g7/chain2.sh` (the next agent's first item, `logs/grozoth/g7-handoff.md`).

### G7 questions
- **Q28 (USER).** Should a Plan be able to carry several land drops? Without that, the extra-drop breakpoint cannot be
  removed soundly (the coordinator's reading of the bounce-land rule). Default taken: not built. The rule stays the
  hand-entry half only (`d52d91df0`).

## G8 -- the bounce-land rule's soundness guard, the A/B, derivation work (integrator G8, 2026-12-26)
Scratch: `build/scratch/claude/grozoth/g8/`. Commits on `grozoth-analysis` (local, not pushed) are listed per item.

### Soundness guard for `MTG_BP_KAROO_CYCLE` (commit `135df09fb`)
G7 flagged the hole: the rule keeps a land played from hand this section in the section snapshot, so its return is not
a hand entry. That assumes a land back in hand matters only as a land drop (which the extra-drop half,
`LandDropNewlyOpen`, arms on anyway). With a discard outlet, a hand-size reader, a put / reveal from hand, or a land
with an ability usable from hand (cycling, transmute), the returned land IS new material: fresh fodder, a larger
count, an option the plan root did not have. Not counting it could make a line unfindable at every budget.

The guard follows the repo's audited-whitelist convention (the Overlord / Herald's Horn / Forgotten Ancient premises in
`CardDatabase.cpp`, fails closed, a param invented tomorrow is unaudited): new byte `CardDefinition::land_return_inert`,
audited card by card for the Grozoth list plus the Karoo / Oboro lands, and `TurnSolver::KarooCycleReadersAbsent`,
which scans the controller's battlefield, hand (staged included), graveyard and staged cards. The keep applies only
when every card there is audited; a token (no definition) fails closed; a land that is also a creature (Dryad Arbor) is
never kept, because a put-creature reader (Myojin of Life's Web, which IS in Grozoth) could put it. The scan runs only
when the keep would apply (lazily, once per section forget). A library card that arrives later comes through its own
hand-entry or draw breakpoint, whose re-solve sees the returned land.

Deck scan (`g8/deckscan.py`, `g8/auditscan.py`, mirroring the C++ lists): 25 deck folders hold a land that returns to
hand (a Karoo, Oboro, Maze's End, Talon Gates). Real readers sit beside one in Recursion (Faithless Looting, Cathartic
Reunion, Firestorm, Fateful Showdown, Conflagrate), Minotaur (Burning-Fist Minotaur, Neheb), Melira Pod (Celes),
Bruna (Troyan's loot), Donate / Buyback (Brainstorm), Maze's End (Manabond, Burgeoning), Landfall Elementals (Risen
Reef), Mill (Fractured Sanity cycles itself only) and Eldrazi Displacer Flicker (Cloud of Faeries' cycling). With the
whitelist as audited, **Grozoth is the only deck whose every card is audited**, so the rule is live on Grozoth and
falls back to the pre-rule reading on every other deck whenever an unaudited card is in its zones. Widening the
whitelist to another deck is a per-card audit (follow-up, together with the broad bounced-land exemption).

Pre-existing reading, unchanged and noted: G6 found the OLD code already reads a deferred Karoo returning ITSELF as old
(its number is still in the snapshot at the forget). The guard covers only what the rule added (`keep_played_lands`).

Unit tests (`test/unit/test_grozoth_amulet_karoo.cpp`, in `mtg-test-karoo` and `mtg-test`): every Grozoth card audited,
Brainstorm / Faithless Looting / Neheb / Lonely Sandbar / Dryad Arbor not; the guard keeps a played Forest (and Oboro)
on a Grozoth board and drops it with Faithless Looting in hand, Brainstorm in the graveyard, Neheb on the battlefield,
a cycling land as the returned land, a token, or Dryad Arbor beside Myojin.

### Heavy A/B of the committed rule (gi 11, gi 23; `g7/ab_heavy/`, binary `g7/mtg.c1`, 1 thread)
Completes G7's A/B (the 44 lighter pairs are in G7's section). `kc1` (rule ON) vs `kc0` (`MTG_BP_KAROO_CYCLE=0`):

| game | depth | win turn ON / OFF | units ON = OFF | digest |
|---|---|---|---|---|
| gi 11 (s4012) | d5 b20 | 6 / 6 | 3,308,763 | same |
| gi 23 (s4024) | d5 b20 | 3 / 3 | 4,905,747 | same |
| gi 11 (s4012) | d3 b10 | 6 / 6 | 763,628 | same |
| gi 23 (s4024) | d3 b10 | 3 / 3 | 2,310,223 | same |

So **all 48 Grozoth pairs are identical** in win turn, digest and units; the wall differences (gi 23 d5: 875 vs 1,473 s)
are box contention, not work. No slower game, so no d8 b0 recovery check is owed. (The guard, `135df09fb`, was not in
this binary; on Grozoth it is meant to be identical, checked by the identity batch below.)

### Full unit suite, byte identity of the guard, and the shadow-clear census (HEAD `47997e253`; `g8/`)
- **Full `mtg-test`** (built and run on `47997e253`, which holds the guard): **5,534 / 5,534 test cases, 3,900,930
  assertions pass** (`g8/unit.log`; 5,530 + G7's 2 + G8's 2). `mtg-test-karoo` 123 / 123, 5,041 assertions.
- **Byte identity of the guard** (binary `g8/mtg.g8` = `47997e253` Release, one pooled batch `g8/bi_g8.json`, 1
  thread, `MTG_PGO=0`, 64 min, peak RSS 3.3 GB):
  - Grozoth: the 44 `kc1_*` jobs of the main A/B (d5 b20 + d3 b10, seeds 4001+k gi k), **88 / 88 `.wins` / `.units`
    files identical** to the pre-guard rule-ON run (`g7/ab_main/logs/`). The guard is inert on Grozoth, as designed
    (every card audited; no Terastodon-token state reached a keep on these games).
  - Suite (G2's 162 jobs, 81 decks): **161 / 162 identical** to the pre-guard rule-ON run (`g7/bi_c1/`). The one
    difference is the expected one: `mill_smoke_d3_s1001` gi 1 goes back to **9,176** units (pre-guard 9,036), the
    pre-rule value (`g4/bi_f1/wins_old/`). Mill's spells are not audited, so its Oboro return is a hand entry again.
    Same win turns and digest. So against the PRE-RULE binary the whole suite is now byte-identical.
- **Shadow-clear census (G7 item 3a; `MTG_TIER1_STATS`, `bp_shadow_clears=`, print-only):** which games reach the
  8,192-entry clear of `pledger::t_bp`:

  | jobs | games that clear | clears |
  |---|---|---|
  | Grozoth `kc1_d5` (22 games) | 11 | 68 |
  | Grozoth `kc1_d3` (22 games) | 7 | 35 |
  | suite: `buyback_smoke_d3` | 2 | 7 |
  | suite: `donate_smoke_d3`, `edf2hg_smoke_d5`, `landfall_smoke_d3` | 1 each | 1 each |
  | every other suite job (158 jobs, ~630 games) | 0 | 0 |

  So a better replacement policy for the shadow (two generations, same bound) or a cap tied to the provider would move
  Grozoth plus five suite games. Per the USER's Q28 ruling, **multi-land plans come first**: they should remove most of
  Grozoth's extra-drop continuations, so re-run this census after them before building any cache change.

## G9 -- multi-land plans (integrator G9, 2026-12-26)

USER: *"Are single plans not able to play multiple land drops? That seems kind of suboptimal if they cannot for any
decks that have cards that allow more than one."* and *"Yeah, I can't see a great reason for the additional breakpoints
on additional lands. We could potentially even allow additional lands when an exploration or fastbond is played in the
line. But yes, the question is whether doing it this way is an actual positive."*

### What was built (`MTG_MULTI_LAND_PLANS`, heurarm slot `MULTI_LAND_PLANS`, default ON)

* `TurnSolver::Plan::pre_lands` (`std::vector<PreLand>`; name, fetch target, face, entry pin): lands played land-first,
  in order, BEFORE the plan's own `land_to_play`. The applier (`ApplyPlanDirectBody`, the ONE applier the executor and
  the search share) plays them at the start of the land block; the breakpoint continuation (`bp_play_searched_land`)
  plays and records each; `LivePlaybackPlan` folds a second recorded `PlayLand` into `pre_lands`.
* Generation (`EnumeratePlansWithLandUncached`): the prefix options are the PREFIX-ELIGIBLE lands (`IsLand &&
  !IsCreature && !bpput_land_reader`: basics, shocks, plain Guildgates, City of Brass, Overgrown Tomb; not Karoos,
  fetches, Gemstone Mine, chosen-colour Gates, Gateway Plaza) the list offered as idle plans, read before the provider
  filters, and ONLY when every land in hand is prefix-eligible (otherwise no plan of that root can be covered, and the
  composites would be the breakpoint's own lines searched twice: the first, ungated build measured +2..10% units on
  Blood Sun with zero covered drops). For each X with a drop still open after it, every land-playing plan of the post-X board
  (`EnumeratePlansWithLand(copy)`, recursive, so a plan carries every open drop) is appended with X prefixed. The
  one-land plans stay ("do nothing more" with the drops is still a plan).
* Sound order fold: between two UNPINNED eligible lands, both land-first with nothing between, only the non-increasing
  name order is kept (identical boards; the twin is built from the twin prefix option on the same board).
* Site 10's extra-drop breakpoint is suppressed (mark and arming in lockstep: `PlanOpensBreakpoint` via
  `MultiLandCoversDropAtRoot`, the section window via `MultiLandCoversDrop`, census bit 0x200) ONLY when the plan list
  provably held the two-land lines: no drop opened in-line, the plan's own land eligible and land-first, every cast a
  non-reader `CastFromHand` that grants no static drop, every hand land eligible and in hand at the section root, deck
  without landfall. Anything else (a land that entered hand mid-line, a Karoo or fetch in hand, an Exploration cast
  in-line) keeps the breakpoint exactly as before.
* Live only where `deck_has_static_land_drops && !deck_has_landfall` (and not in human play): byte identity holds by
  construction on every other deck and on the OFF arm.
* Enummemo fix: `EnumeratePlansWithLandBase`'s second-visit store re-finds its iterator, because the nested
  sub-enumerations insert into the same memo.

### Not covered in v1 (owed / explained)

* Drops opened IN-LINE (Exploration or Fastbond cast earlier in the plan): the breakpoint stays (sound, no saving). The
  USER's "allow additional lands when an exploration or fastbond is played in the line" is the v2 item.
* Ineligible lands (Karoos, fetches) as a prefix: they read the board or the library, so the commute fold and the
  "the list held every line" proof do not hold; they keep the breakpoint.

**Ungated build, Blood Sun only (12 paired games d5 b20, s4001+k gi k, before the run was stopped for the gate):**
12/12 same win turn (10 wins each, 44 summed turns each), units 5,165,634 ON vs 4,969,842 OFF = **1.039x**, 11/12
games' units moved -- the composites' cost with nothing covered. Superseded by the gated build below.

### Why the cover is narrow on Maze's End and Blood Sun (census, `MTG_BP_SECTION_CENSUS`, one ON game each, d5 b20)

`[bp-section] multi-land why=<r>` counts every extra-drop firing by the test that refused the cover (0 = covered,
1 not live, 2 the plan's land is not land-first or carries a scry/bounce/top/exile choice, 3 the plan's own land or a
pre-land is not prefix-eligible, 4 a non-cast action, 5 a reader cast, 6 a non-eligible land in hand, 7 a hand land not
in hand at the root, 8 a drop opened in-line):

| deck (s4001 gi0) | why=2 | why=3 | why=5 | why=6 | why=8 | covered |
|---|---:|---:|---:|---:|---:|---:|
| Grozoth   |   0 |    0 |   0 |   0 |   45 | 0 |
| Maze's End|   0 | 4650 | 295 | 337 | 1099 | 0 |
| Blood Sun | 376 | 2382 |   0 |  44 |  419 | 0 |

The plans' own lands are mostly READERS by the reviewed whitelist: Maze's End's lands are 10 plain Guildgates of 38
(Maze's End, Gond Gate, the chosen-colour Gates, Gateway Plaza, Thran Portal, Basilisk/Black Gate, Planar Nexus...
are readers); Blood Sun's are City of Brass and Overgrown Tomb, 5 of 38 (Lotus Vale, Scorched Ruins, Lotus Field,
the fastlands, Graven Cairns and the Karoos are readers); Grozoth's are Forest, Breeding Pool and Temple Garden, 6 of
25. The second cause is drops opened in-line (why=8: Exploration / Burgeoning / Manabond cast in the line).

### v2 design (owed, not built): what it takes to cover those

1. **A reader as the PREFIX.** The prefix does not need to commute with anything: a composite plays X first, exactly
   as the one-land plan did, and the sub-list is enumerated on the real post-X board. What it needs is that X's
   application is REPRESENTABLE by a `PreLand` (no other land-choice field on its idle plan: `sac_pins` for Lotus
   Vale, `land_search_pins` for a fetch, `bounce_choice` for a Karoo, `etbdig_choice`, `etbcounter_choice`,
   `crossing_land_choice`, ...). Generation can test that generically (idle plan == the canonical plan rebuilt from
   its PreLand). The COVER cannot re-derive it at apply time without an enumerated field list (fragile: a new field
   fails open, i.e. a lost line). The sound shape is to have generation say so: mark the base-list plans whose land
   part produced composites, and have the cover read that mark -- which needs the mark kept out of (or folded into)
   every plan-identity site and cache.
2. **The continuation land Y after the casts.** The cover's "every hand land eligible" is what makes "X, C, Y" equal
   "X, Y, C" (the composite is land-first). A reader Y (a fastland counts lands, a Karoo bounces one, a chosen-colour
   Gate fans a choice) needs either a reviewed "commutes with non-land casts" byte (narrower than the bpput reader
   byte: a fastland and a chosen-colour Gate commute with a cast that reads no land; a Karoo does not) or the
   slot-fanned sub-plans (`land_slot` > 0) in the composite list.
3. **Drops opened in-line** (the USER's "allow additional lands when an exploration or fastbond is played in the
   line"): the composite would branch AFTER the opener's cast inside the line, i.e. a mid-plan land, which the Plan's
   one-land-slot shape cannot express without a cast-indexed land list. That is the larger change.

### The held-out paired A/B (gated build `66cc2feed`, `g9/ab_main.json`, seeds 4001+k gi k, 2 threads, 2 h 37 min)

ON = `MTG_MULTI_LAND_PLANS` default, OFF = `false` on the same binary. No-wins count 0 turns in "summed turns".

| deck | cell | pairs | same | faster | slower | units ON / OFF | ratio | wins ON / OFF | summed win turns ON / OFF |
|---|---|---:|---:|---:|---:|---|---:|---|---|
| **Blood Sun**   | d5 b20 | 24 | 24 | 0 | 0 | 8,660,950 / 8,660,541 | **1.000** | 19 / 19 | 88 / 88 |
| **Blood Sun**   | d3 b10 | 24 | 24 | 0 | 0 | 6,984,745 / 6,984,543 | **1.000** | 19 / 19 | 88 / 88 |
| **Maze's End**  | d5 b20 | 24 | 24 | 0 | 0 | 802,398 / 798,642     | **1.005** | 24 / 24 | 126 / 126 |
| **Maze's End**  | d3 b10 | 24 | 23 | 1 | 0 | 584,939 / 605,840     | **0.966** | 24 / 24 | 126 / 127 |
| Grozoth         | d5 b20 | 22 | 21 | 1 | 0 | 5,715,586 / 5,686,120 | 1.005 | 22 / 22 | 116 / 117 |
| Grozoth         | d3 b10 | 22 | 22 | 0 | 0 | 3,476,458 / 3,503,472 | 0.992 | 22 / 22 | 118 / 118 |
| Buyback         | d5 b20 | 12 | 12 | 0 | 0 | 827,601 / 827,822     | 1.000 | 12 / 12 | 69 / 69 |
| Enchanted Evening | d5 b20 | 12 | 12 | 0 | 0 | 5,035,373 / 5,035,154 | 1.000 | 12 / 12 | 75 / 75 |
| Green Stompy    | d5 b20 | 12 | 12 | 0 | 0 | 108,647 / 108,647     | 1.000 | 12 / 12 | 60 / 60 |
| Keep Mana       | d5 b20 | 12 | 12 | 0 | 0 | 110,563 / 110,692     | 0.999 | 12 / 12 | 67 / 67 |
| Last Stand      | d5 b20 | 12 | 12 | 0 | 0 | 6,550,194 / 6,548,302 | 1.000 | 12 / 12 | 66 / 66 |
| Storage Lands   | d5 b20 | 12 | 12 | 0 | 0 | 216,324 / 216,326     | 1.000 | 12 / 12 | 76 / 76 |

* **Faster:** Maze's End d3 s4002 gi1 (5 vs 6), Grozoth d5 s4013 gi12 (5 vs 6). **Slower: none** (0 of 224 pairs), so
  there is no slower game to root-cause.
* The OFF arm reproduces G7/G8 exactly (Grozoth 5,686,120 / 3,503,472 units), so OFF is byte-identical to G8.
* Wall (2 threads on a shared box, noisy): per-cell ON/OFF 0.93-1.10, no consistent sign (Grozoth d5 1.087, Maze's
  End d5 1.075, Maze's End d3 0.960, Blood Sun d5 1.028 / d3 0.988).
* **Verdict for the USER:** a small positive (2 faster, 0 slower; units -3.4% on Maze's End d3, -0.8% on Grozoth d3,
  +0.5% on Grozoth / Maze's End d5), and **neutral on Blood Sun** (units moved in 10 of 48 games, by <0.01% in total).
  As the cover census predicted, v1 barely reaches Blood Sun and Maze's End: their lands are mostly readers. The v2
  items above are what those two decks need. The flag stays ON (USER ruling: default ON once validated).

### Byte identity and the shadow-clear census (`g8/bi_g8.json`, `MTG_TIER1_STATS`, 35.6 min at 2 threads)

179 of 206 jobs identical to G8's run (digest AND units). Every deck without static extra drops is identical. The 27
moved jobs are all on static-drop decks: 26 Grozoth `kc1` rows (3 digest changes, units 7,663,836 -> 7,666,288,
+0.03%) and Buyback's smoke d3 row (same digest, units 762,734 -> 761,971). Maze's End, Keep Mana and Storage Lands
smoke rows are identical. Shadow clears (`bp_shadow_clears`, summed): G8 113 -> G9 110.

### Status at the G9 handoff (2026-12-26)

A/B and identity recorded above. `mtg-test-karoo` 128/128; the full `mtg-test` has not been run on G9 source yet.
Interleaved cost vs Hinata and the Grozoth re-profile are next (`logs/grozoth/g9-handoff.md`).

## G10 -- the cover's soundness, cost, v2 (integrator G10, 2026-12-26)

### The three changed Grozoth digests (G9 identity run), explained

* `kc1 d3/d5 s4004 g03` (same win turn 6): T4 holds Forest + Breeding Pool with an Exploration out. OFF plays
  "Breeding Pool, Forest, Tooth and Nail" (the breakpoint route); ON plays the composite "Forest, Breeding Pool, Tooth
  and Nail" -- the order fold keeps the non-increasing name order of two commuting lands. Same board, different
  battlefield order. On T5 Terastodon's land targets then tie-break by battlefield order (OFF destroys the Forest,
  ON a Breeding Pool); both reach the same win turn. A cosmetic consequence of the fold, not a lost line.
* `kc1 d5 s4013 g12` (6 -> 5): the A/B's faster Grozoth game; faster games need no root cause.
* Buyback (smoke d3, same digest, units 762,734 -> 761,971): Buyback HAS static extra drops, so the lever is live
  there; the units move is the composites' cost on its board, as on the other static-drop decks.
* (A G10 probe on the PRE-GATE binary `mtg.g9diag` gave s4013 ON a different digest; that binary lacks `66cc2feed`'s
  gate. The shipped `mtg.g9b` reproduces the G9 numbers; no nondeterminism.)

### The breadth-cap caveat was a real hole -- now closed by verification (`fe8e5594f`)

G9's cover was a STATIC test (lands eligible, casts non-readers) plus an argument that the list held "these lands + Y,
then the casts". Generation does not guarantee that: the composites come from the post-X board's own list, which
`CapGroupsBySituationalRank` (count cap and plan-space cap) can trim differently from the root's, and a group-wave
tranche builds no composite at all (`MultiLandPrefixOptions` returns nothing when `tranche_rank >= 0`) while the
cover still fired on the tranche's plans. The cap is active at every budget (tranches restore dropped ranks at the
ROOT, never the post-X composites), so a line "X, C, Y" with C in a capped group was unfindable at unlimited budget.

Fix: `Plan::ml_cover`, a derived bit set by `MultiLandVerifyCover` at the end of `EnumeratePlansWithLandUncached`
(after every appender) only when the finished list really holds, for every land option Y left in hand (the root's
prefix options), a plan equal in every non-land field with the land tuples "mine + Y". The mark and the arming both
require the bit (lockstep). Anything not found keeps the breakpoint (the superset route); a plan built elsewhere has
false. Census: `[bp-section] multi-land verify claims= verified=`, why=9. Unit test: removing the composite by hand
turns the cover off.

### G10 status at the agent handoff (2026-12-26)
- The cover now has three layers, all required before the extra-drop breakpoint is suppressed: the static test
  (G9); VERIFICATION that the finished list holds "my lands + one more land Y, then exactly my casts" for every
  distinct remaining hand land Y (`9b15b8d2f`/`c30d72ae2`: Y matched by NAME because its entry pin is fanned on the
  post-X board; breakpoint variants are never covered); and a COMPLETE enumeration (no group-cap drop, condemnation
  or truncation anywhere, including memo-replayed sub-lists). Without the last layer, the continuation casts a
  breakpoint would have reached after Y could be missing from the list.
- The composites are built and the base plans pre-verified in the enumeration body right before
  `AppendBreakpointVariants`, so the mark (PlanOpensBreakpoint) and the arming read the same bit. A base plan
  whose bit turns false in the final verification opens its breakpoint with no wave-0 variants, and the deferred
  wave phase fans it (bp_wave0 false). That is sound at unlimited budget.
- v2 (`90709512a`, `MTG_MULTI_LAND_V2`, default ON pending its A/B): composites over COMPOSABLE lands, i.e. lands
  whose reviewed JSON keys commute with the turn's other plays (`ml_commute_land`: Gates, Maze's End, fastlands,
  City of Brass ...; sac lands, karoos, fetches and Gateway Plaza are excluded). A land that reads the board is
  offered only when its idle plan is identical to the canonical composite plan. The order fold stays bpput
  non-reader only, so both orders of Blooming Marsh + Forest are searched.
- Tests: `mtg-test-karoo -tc='Grozoth G10*'` 4/4 on c30d72ae2. The v2 A/B (Blood Sun, Maze's End, Grozoth,
  G9 seeds), the identity batch, the interleaved cost probe and the full mtg-test are running as one chain
  (`logs/grozoth/g10-handoff.md`).

### G10 results (chain4 on c30d72ae2, 2 threads, binary `mtg.v2b`)
**v2 A/B** (MTG_MULTI_LAND_V2 ON vs OFF, both with MTG_MULTI_LAND_PLANS; G9's seeds; one pooled batch):

| deck / depth | n | faster | slower | units ON/OFF | sum of win turns ON/OFF |
|---|---|---|---|---|---|
| Blood Sun d3 | 24 | 0 | 0 | 1.008 | 133/133 |
| Blood Sun d5 | 24 | 0 | 0 | 1.009 | 133/133 |
| Maze's End d3 | 24 | 1 | 0 | 1.046 | 125/126 |
| Maze's End d5 | 24 | 1 | 0 | 1.023 | 125/126 |
| Grozoth d3 / d5 | 22 / 22 | 0 | 0 | 1.000 (byte-identical) | same |
| Buyback, Evening, GStompy, Keep Mana, Last Stand, Storage d5 | 12 each | 0 | 0 | 1.000 (byte-identical) | same |

The faster game is Maze's End s4005 g04, turn 6 -> 5 at both depths. There is no slower game, so nothing needs a d8 b0
recovery. **Is v2 a positive for the USER's two difficult decks?** Maze's End: one game faster, for 2-5% more units.
Blood Sun: no win turn changes, and the census shows why. Its turns are built on karoos and sac lands (Golgari Rot Farm,
Rakdos Carnarium, Lotus Field, Lotus Vale, Scorched Ruins: excluded from `ml_commute_land`, since a karoo bounces a land
and a sac land eats one). One of them in hand blocks every cover at that root (why=6). Its casts of
Exploration / Fastbond / Burgeoning (why=5) and the drops those open in-line (why=8) are not covered either. Over two
probe games: 489 static claims, 280 verified. So helping Blood Sun needs the in-line drop (v2 item 3) and the
bounced-land follow-up, not more lands.

**The verification + completeness alone** (v2 OFF on G10 vs G9's ON arm): no win turn moves anywhere. Units +0.0-0.4%
(Maze's End +0.4%, Keep Mana +0.3%, Grozoth +0.1%). Those are the covers G9 claimed that the finished list did not
actually hold.

**Identity** (bi_g8 jobs vs G9): 198 same, 8 moved. All 8 keep their digest and win turn (units only), and all are on
decks with static extra drops (Grozoth kc1 x6, Buyback smoke d3, Maze's End smoke d3).

**Tests:** `mtg-test-karoo` 132/132; G10 cases 4/4. The full `mtg-test` result is still to come.

**Cost** (`suite_gate.py --cost --probe`, costbar-tool rule, interleaved in one batch, mulligan-bottom trials excluded):
PRIMARY Grozoth d5 b20 vs Hinata d5 b30 = **0.830x in units (gated)**, 2.78x in ms. Secondary d3 b10: 0.791x units,
1.86x ms. **FAIL against the 0.65x bar.** Grozoth's wall per unit is 3.3x Hinata's (546 vs 163 us), so per-node cost
is the next target (re-profile).

### G10: the composites no cover needs are dropped (MTG_ML_DROP_UNCOVERED, default ON; c96db7f9c)
A composite (lands T, then casts) only carries the continuation of a plan whose extra-drop breakpoint the cover
suppresses. When no kept, covered plan has land tuples equal to T minus one land, every such plan keeps its
breakpoint, and that breakpoint's continuation reaches the composite's line on the same board. The fold keeps exactly
the composites the verification can match, deciding by size so that a dropped composite never keeps a larger one
alive. The kept bit is decided in MultiLandPrepare, before the composites are appended. A/B (drop ON vs v2 ON, same
seeds and decks): **no win turn moves anywhere**. Units: Maze's End d3 -1.2%, d5 -1.3%; Grozoth -0.1%; Keep Mana
-0.2%; Blood Sun 0.0%. That takes back about half of v2's Maze's End cost (net about +1%, with the faster game kept).
karoo 132/132.

### G10 re-profile (Grozoth d5 s2002 g17: 228 s of real play for 38K units; perf, mtg.v2b)
Real cost per game is very uneven. Units under-charge two kinds of work: breakpoint-continuation derivations are
enumerations and charge no unit (the comment at MTG_BP_DERIVE_PRICED_STOP); g17 refused 8.9M derive subset visits. The
same holds for the Tooth and Nail tuple enumeration. Profile, inclusive: CollectActions 27%;
EnumeratePlansWithLandUncached 24%; PbAxesAndTwins / AppendSubdecisionAxes 13%; BpDeriveContinuationList 9%;
BpUnbranchedCanon 7%; GrozothProvider::ToothAndNailCandidateOk 8% (GrozothPoolAudited 3.7%, GrozothKnownCard 3.4%,
CardDatabase::Lookup by string 3.2%); MultiLandBuild only 1.8%. The multi-land machinery is NOT where Grozoth's wall
goes. First per-node fix: the pool audit is computed once per T&N tuple loop (ConstStateScope, an exact scope on the
unchanged state; byte identity checked on 88 Grozoth jobs). Per-node work does not move UNITS, so the gated 0.830x
needs search-side reductions. Next: a per-turn unit breakdown of the dear games (g20 224K units in a 9-turn game, g04
177K).

## G11 -- where the units go (integrator G11, 2026-12-27; binary `mtg.hoist` = src 0c5cbbf1e, scratch `g11/`)

### The per-decision instrument already exists (the G10 "gap" was a misread)
`MTG_DECISION_PROGRESS=1` DOES print on Grozoth's route: the `[dprog]` block in `AIEngine::TakeTurn` wraps both the
`FullSearchLineHybrid` call and the no-line FALLBACK `SolveWithLookahead`, so `units=` is the hybrid's own budget and
`work - units` is the fallback's. G10's `g10/prof/g20.err` holds all eight lines. The full per-root split (site, unit
kind, wall, board) is the existing `MTG_TURN_CENSUS=<tsv>` census, whose `root` column tells the hybrid (2) from the
fallback (1); its units sum exactly to the batch's real units (1,474,207 on the 24 cost-probe games, both counts). So
nothing was built. Single-thread census of all 24 Grozoth d5 b20 cost-probe games: `g11/cen24/{A,B}.census.tsv`,
aggregator `g11/cenagg.py`.

### The breakdown (24 games, d5 b20, real-game units only; bottom trials excluded)
| regime | decisions | units | share |
|---|---:|---:|---:|
| hybrid, OVERRAN the 18,000-unit budget (> 22K) | 17 | 651,610 | **44.2%** |
| hybrid, pinned at the budget (16.2-22K) | 22 | 421,006 | 28.6% |
| hybrid, finished under budget (< 16.2K) | 70 | 289,500 | 19.6% |
| fallback lookahead (hybrid returned no line) | 18 | 112,091 | 7.6% |

By unit kind (all roots): the hybrid's horizon LEAF -- the 1-ply `SolveWithLookahead` the heuristic leaf runs on every
simulated turn (`EffectiveFdLeafDepth() == 1`) -- is ~62% (`rollout_step` 19.6%, `greedy_fallback` 15.4%, `la_cand`
14.7%, `la_bp_wave` 12.2%); breakpoint children / waves in the window `fs_bp_node` 12.5% + `fs_bp_wave` 10.4%; the
window's own nodes `fs_pre` 5.6%; the fallback 7.6%.

What that means for a fold: **only the 70 finished decisions (19.6%) and the overrunning passes convert saved work into
fewer units.** A pinned decision spends its whole budget whatever the work per node (a fold there buys depth -- the
collapse rule's "budget spent better", worth having, but not a unit reduction), which is why G9-G10's multi-land folds
moved Grozoth's units by 0.1%.

### The overruns are pass 1 of the heuristic leaf on Karoo / tutor boards (`MTG_P16_TRACE`, `g11/p16/`)
`H1:31780/31751` reads "pass at depth 1, 31,780 units, 31,751 of them inside horizon rollouts". Every big overrun is a
pass the start gate cannot refuse -- pass 1 -- or a pass 2 admitted off a cheap pass 1:
* s2006 (g04) T1 H1 31,780 (all leaf); **T2 H1 122,150 (120,691 leaf)**; T3 H1 23,192 (fs_bp_node).
* s2013 T2 H1 48,074; s2011 T2 H1 29,041; s2010 T2 27,230; s2002 T2 25,122; s2009 T3 24,142 -- all H1, all leaf.
* s2009 T4 H2 60,519 after H1 813; s2011 T4 H2 41,878 after H1 1,413 (both fs_bp_node-heavy; the gate's c_k^2/c_(k-1)
  estimate was off ~50x).

g04 T2 in detail (`MTG_FSW_TRACE=1 MTG_FSW_TURN=2`, `g11/dd/g04fsw.err`; board Amulet, Exploration, Gemstone Mine,
Temple Garden; hand Simic Growth Chamber, Azorius Chancery, Trinket Mage, Azusa): the depth-1 pass scored **549
breakpoint children** (735 node-dupes, 92 post-apply dupes) against **7 base plans**. The children are the continuations
of the Karoo bounce and of Trinket Mage's tutor (both KNOWN cards to hand), mostly land plays with Azusa's drops. 541 of
the 549 return no win (tail 9) under best 5 or 4. The T4 line (Simic Growth Chamber + Azusa, then the EMPTY arm) is
child #713 of 1,383: the higher-value Trinket Mage bases and their ~420 children are scanned first, under cutoff 4, at
~220 units a child (each child's leaf is a T3 1-ply solve over ~170 candidates; `[cand-census]` 135 candidates per leaf
list, 1.43x post-apply duplication, and the duplicates' rollouts are already free memo hits -- `MTG_CAND_DEDUP=1` moves
no unit).

### The no-line fallback is a second search on the same position (7.6%; nearly all g20)
g20 (s2022, a no-win game, 224K units = 15% of the 24 games' total): every turn the hybrid returns `phases=0` (it ranks
only by win turn and nothing wins by T8) and the executor then pays a FRESH 18,000-unit `SolveWithLookahead` on the
identical position. T1: the hybrid completed all five rungs (H1-H5, 5,402 units, no truncation) and the fallback still
spent 18,183. This is the "second search on the same information" shape of the USER's 2026-12-26 ruling, already
measured fleet-wide in `docs/design/per-decision-work-census.md` ("the hybrid falls through on 9.4% of phases").

### The gate on a paired 48 + 48 sample (`g11/cost48/`, one pooled interleaved batch, 2 threads, `mtg.hoist`)
The 24-game probe's ratio carried a large sampling error (0.830 +- 0.187, one SE; Grozoth sd 50K, Hinata sd 77K per
game). Grozoth games 24-47 (seeds 2026-2049, the seeds Hinata already plays) were added, interleaved with all 48
Hinata games. Hinata is byte-identical to G10's run (48 / 48: units, win turn, digest).

| | games | real units / game | ratio |
|---|---:|---:|---:|
| Grozoth d5 b20 (g00-23 from `cen24`, g24-47 from `cost48`) | 48 | 63,050 | **0.852x (+- 0.166, 1 SE) -- FAIL vs 0.65x** |
| Hinata d5 b30 (shipped profile) | 48 | 74,040 | |

The new half alone averages 64,674 (the first half 61,425), so the larger sample does not move the verdict.
Wall (interleaved games only, contended, reported beside units): Grozoth 21,117 ms / game vs Hinata 14,005 = **1.51x**;
327 vs 189 us per unit. Needed: about 24% fewer units per game.

### What G11 concluded about routes (nothing built)
* **Sound folds inside the window will not reach 24%.** 48% of units sit in pinned or finished decisions where a fold
  either buys depth (pinned) or saves a slice of 19.6%. The unit mass is in the overrunning first passes, and inside
  them in the heuristic leaf under the children of KNOWN-card breakpoints (Karoo bounce, Trinket Mage's tutor). Folding
  those children into the plan is the breakpoint roadmap (USER: LAST) and the bounced-land exemption (USER: a
  follow-up step).
* **Order, not removal, is the cheapest unit lever in pass 1.** In g04 T2 the T4 line sits behind ~700 children that
  are scanned under cutoff 4; scanned after it, they would run under cutoff 3, where the leaf's first turn is the kill-only turn and the
  Grozoth certificate (`ProvenWinlessThisTurn`) can answer it without a rollout (expected, not measured). Getting the low-value base's EMPTY arm ahead of the high-value bases' ranked children
  crosses the node-hosted child loop (children are scored when their base is applied), so it is not a MoveOrderLess
  tweak. It is an ORDER heuristic (nothing removed at any budget) but it changes equal-win tie choices, so it needs a
  held-out A/B and the USER. Unbuilt.
* **The fallback** (7.6%) would go if the hybrid ranked its own no-win lines (it already sees graded leaves); a play
  change for every deck that falls through. Unbuilt.
* **Billing observation, reported, not changed** (unit calibration is the USER's): in the leaf's candidate lists 30%
  of candidates are post-apply duplicates whose rollouts are free memo hits, yet each is still billed one `la_cand`
  unit (g04: 14,861 of 49,463 candidates, ~8% of the game's units).

## G12 -- duplicate candidates, the no-win fallback (integrator G12, 2026-12-27; scratch `g12/`)

### Why `MTG_CAND_DEDUP=1` moved zero units although 30% of the leaf's candidates are duplicates (not a contradiction)
Re-run on g04 (s2006 gi4, d5 b20, `mtg.base` = src 0c5cbbf1e): OFF and ON are byte-identical -- digest
`bfaab536d590718e`, 177,124 units, and even `[solve-memo] hits=11397 misses=28355` in both. The census
(`MTG_CAND_CENSUS` + `MTG_DEDUP_CENSUS`): 49,463 candidates, 34,602 distinct post-apply states, 14,861 duplicates (30.0%).
The two facts fit: a duplicate is RECOGNISABLE only by its post-apply `BuildDedupKey`, so it has already paid its
`la_cand` unit, its GameState copy and its apply when any post-apply dedup can see it, and everything a dedup skips
after that point is already free (axis variants are skipped post-apply by the live `bp_seen_states` / `LandTwinDup`
path; base-plan duplicates' combat / second main / leaf rollout are memo hits: the per-decision solve memo and the
leaf TT, both unbilled per-search memos -- not the SHARED cache whose "hit charges what a miss would"). So
`MTG_CAND_DEDUP` removes only free work. What the duplicates cost (14,861 units = 8.4% of g04) is the unit + copy +
apply, and only a fold that declines a candidate BEFORE its charge and apply can remove it. That needs a pre-apply
proof of identity, which the post-apply key cannot give.

### What the duplicates are (g04, `MTG_DUP_DIFF` + a G12 field-level diag, `MTG_DUP_DIFF_SAMPLES=N` prints pairs)
| class (dup vs the first candidate that reached its state) | dups | mechanism |
|---|---:|---|
| transmute twins `A+{Grozoth\|k14\|ttIona} B+{Grozoth\|k14\|ttX}` (+ `PL[bp]` copies, + `B+{}`) | ~6,000 | the plan's transmute never ran (Grozoth still in hand after the apply), so its found-card name was never read |
| `PL[tutor] SAMEACTS {bp_wave0,tutor}` | 1,668 | Grozoth's ETB "any number of MV-9 cards" fan: every `tutor_choice` resolves to the same take-all |
| `SAMEACTS {lslot}` / `{bgrp,lslot}` | 1,380 / 791 | positioned-land twins (`Plan::land_slot`), already skipped post-apply (`PlanDupSkippable`) |
| `PL[bp] SAMEACTS` | 1,797 | breakpoint variants landing on another plan's state |
| `PL[bounce] SAMEACTS` (`bounce_choice` 64/65/66) | 652-1,444 | Karoo SELF-LOOP pins (`n*kKarooLoopStride + k`), whose final pick clamps onto one land |

None of these is a plain repeat: `dedup_exact NON-BP repeats=0` (no two base plans are the same plan). Every class is
an axis whose pin / target the apply never read, so the only exact pre-apply fold is the repo's established witness
shape (SummitTwinFold / EtbcFold / BounceFoldMemo): a twin is declined before its charge when an EARLIER sibling's
CLEAN apply proves the differing field was never read.

### Built: the transmute-twin fold (`MTG_TRANSMUTE_TWIN_FOLD`, default ON, SOUND identity fold; commit below)
`TransmuteTwinFold` in TurnSolver.cpp (SolveWithLookahead's la_cand loop, beside SummitTwinFold). Twins = the same Plan
except ONE transmute action's `tutor_target`. A base licenses a skip only when its apply was clean (EtbcFold's witness:
no unit, no breakpoint, no truncation / drop / bind / suppression) and ran exactly ONE transmute step, UNPAID (new
thread-local counters at ApplyPlanDirect's Channel branch); nothing before the step reads the target, and the failed
payment never reaches `ApplyTransmute`. `MTG_TRANSMUTE_TWIN_FOLD_VERIFY=1` applies instead and compares post-apply key +
breakpoint deltas. Only Grozoth, Prevent Damage (Dimir House Guard via Living Wish), Coin Flip (Muddle the Mixture) and
Blood Sun (Dimir Machinations) hold a transmute card; every other deck's lists never arm it.

g04: verify **268 ok / 0 MISMATCH**; ON 177,124 -> 176,864 units (-0.15%), same digest. It folds 268 of 14,196 matched
twins: for 11,284 the base's apply ran NO transmute step at all (why is NOT yet established -- the leading guess is
that the apply stops at a pending hand-entry node before its trailing pass, in which case the twins are identical
states whose continuations still carry different targets, i.e. not provably one line; owed), and 2,644 bases hit a
breakpoint.

**24-game A/B (`g12/ab24/`, the 24 cost-probe games, ON vs `MTG_TRANSMUTE_TWIN_FOLD=0`, two 1-thread processes side
by side, `mtg.ttf`):** play byte-identical on 24 / 24 (same digests, win-turn sum 116 both); real units 1,474,207 ->
1,473,823 (**-0.03%**; the OFF arm equals G11's census total exactly). 1,788 twins folded of 68,726 matched; 61,046
bases ran no single unpaid step, 5,892 hit a breakpoint. So the fold is sound and nearly inert on Grozoth's units:
the duplicate mass this fold targets sits behind bases it cannot prove. Owed before landing: verify mode + an
identity check on the other decks it can reach (Prevent Damage, Coin Flip; Blood Sun is not in the suite).

### The no-win fallback: what it computes that the first search does not (investigated; NOT built in G12)
* **What the fallback adds is the no-win RANKING.** `AIEngine::TakeTurn` runs `SolveWithLookahead` on a fresh
  `DecisionBudget()` whenever `FullSearchLineHybrid` returns `phases=0`. SolveWithLookahead ranks candidates by (win turn,
  then the graded no-win leaf quantity `leafeval::t_tb` -- `MTG_LEAF_GRADE_NOWIN`, default ON since 2026-08-23 -- then
  `plan.value`). FSLineWin ranks by win turn alone: `best.phases` is written only on a strict `tail.win_turn <
  best.win_turn`, so a decision with no win anywhere returns an empty line, and the search keeps no grade to rank with.
* **G11's "the first search finished all five depths without truncation" holds only at g20 T1.** `g11/dd/g20p.err`:
  T1 H1..H5 = 381 / 2 / 3 / 4 / 5,012 units, trunc_events 0. T2..T5: H1..H(k-1) cost 1 unit each (answered by the
  game-persistent no-win memo from the previous decision) and the last pass OVERRAN and truncated (trunc_events 42-55,
  20.6K / 19.8K / 20.5K / 20.3K units against 18K). So on most fall-through decisions the completed passes are memo
  answers, and the graded values were never computed in this decision.
* **Why the grades are not available to reuse.** (1) The no-win memo hits (`gamelc`, `inwin`, the local FSLine memo)
  return a constructed `SearchLine{max_turns + 1, {}}` -- no-win entries carry no line, by design (they are shared
  across hand permutations). (2) A no-win stored under a bounded cutoff is a partial search; a leaf rollout under a
  cutoff below `max_turns` publishes `kInvalid` (the frame rule).
* **The design that makes the first search produce it (owed).** Carry a grade in `SearchLine` (TurnSolver.h: `long long
  nowin_tb`, the minimum graded leaf of the subtree; `kInvalid` = ungraded), set it at the depth-0 leaf from
  `leafeval::t_tb`, keep the best no-win child's phases at the ~5 best-update sites in FSLineWin and ~15 in FSLineTail
  under (win turn, then `nowin_tb`, then the existing order), store and replay it in every no-win memo (the ~15 hit /
  store sites listed by `grep -n "SearchLine{ max_turns + 1, {} }"` in FSLineWin), and count a grade only from a
  FULL-cutoff (`max_turns`) no-win, so an entry stored under a smaller bound (which can never answer a full-cutoff
  query: `nowin_bound`) cannot make the grade depend on cache contents. Then `FullSearchLineHybrid` returns the graded
  no-win line, and the executor commits its current turn exactly as it already does for an unverified line. Decks whose
  leaves do not grade (value-leaf decks without `MTG_LEAF_VALUE_RES`) would get `kInvalid` everywhere; they keep the
  fallback until their leaf grades. It is a play change on every falling-through phase (9.4% fleet-wide,
  `per-decision-work-census.md`), validated as one (scenarios, units, identity census, held-out A/B, d8 b0 recovery).
  Needs a TurnSolver.h change (wide rebuild).

### The gate on 100 + 100 real games (task 4; `g12/gate100/`, one pooled interleaved batch, 2 threads, `mtg.ttf`)
Grozoth d5 b20 (no profile) vs Hinata shipped (d5 b30), seeds 2002-2101, real-game cost (bottoming excluded), read with
`g12/gate.py` (G11's method). Hinata games 0-47 are byte-identical to G11's cost48 (48 / 48). All 200 games finished (rc=0).

| | games | real units / game | ratio (units, 1 SE) | real ms / game | ratio (ms, contended) | top-5 games' unit share |
|---|---:|---:|---:|---:|---:|---:|
| Grozoth | 100 | 63,992 | **0.934 +- 0.134 -- FAIL vs 0.65** | 23,669 | 2.26 +- 0.51 | 20.6% |
| Hinata | 100 | 68,490 | | 10,493 | | 23.7% |

Avg win turn: Grozoth 5.110, Hinata 5.340 (tail share added in G13).

The wider sample does NOT tighten the verdict much: both decks have heavy tails (Grozoth g96 423K units), so the SE
stays ~14% of the ratio at n = 100. Grozoth's mean is unchanged from G11 (64.0K vs 63.1K); Hinata's games 48-99 are
cheaper than 0-47, which is what moved the ratio from 0.852 to 0.934. Needed: ~30% fewer Grozoth units per game.

## G13 -- bounce-fold soundness, transmute landing checks, the graded no-win line (integrator G13, 2026-12-27; scratch `g13/`)

### Bounce fold on Karoo self-loop pins: NO hole (task 1)
G12 flagged `BounceFoldMemo::SiblingOf` clamping `bounce_choice` with `min(bounce_choice, width - 1)` while a loop pin is
`n*64 + k`. Reading the code: the fold acts only on plans with `bounce_group != 0`, and the self-loop axis stamps every
loop variant `bounce_group = 0` explicitly (TurnSolver.cpp, the KAROO SELF-LOOP AXIS block: "Loop variants carry no
bounce_group: the bounce fold's index memo describes the plain pins only"), before the fan's group is stamped on the base
and its plain clones. The one other source of loop pins, `land_first` (untapper boards: probe-play the Karoo, enumerate the
casts on that board), overwrites `bounce_choice` on plans from ONE inner enumeration, so any inner group they inherit
holds plans that are identical after the overwrite (they differed only in the overwritten pin): a fold among them is an
exact identity. Empirical check, g04 (s2006 gi4, d5 b20, `g12/mtg.ttf`, `MTG_BOUNCE_FOLD_VERIFY=1 MTG_BOUNCE_STATS=1`,
1 thread, RSS cap 4): **`fold verify ok=420 bad=0`**, digest `bfaab536d590718e` unchanged (units 177,277 in verify mode,
which applies the would-be folds). No fix needed; no deck moves.

Side note (not a soundness issue for the fold, not pursued): in `land_first` the outer overwrite also replaces the inner
plan's own `land_to_play`; an inner plan that played a second land from hand (extra drops) loses it in the copy. G9's
multi-land fields may carry it; unverified.

### Transmute-twin fold landing checks on Prevent Damage and Coin Flip (task 2; `g13/tt/`)
The smoke rows of both decks (pd d3 25 / d5 100, pd2hg d5 25, coinflip d3 10 / d5 40, coinflip2hg d5 20; d0 skipped, no
search window) were run fold ON vs `MTG_TRANSMUTE_TWIN_FOLD_VERIFY=1`. Verify declines nothing, so its play is the fold-off
play. Two 1-thread processes, `g12/mtg.ttf` (src = HEAD src), RSS cap 12.
* **Play identical on all 6 jobs**: same digests, same avg win turns, and all 6 `.wins` files byte-identical.
* **Verify: 310 ok / 0 MISMATCH** (10,590 twins matched). ON skipped 311.
* **Units: Prevent Damage unchanged** on every row (pd d5 3,597,902; pd2hg 1,314,089; pd d3 509,949). The fold matches
  there but never folds, so PD's GT does not move. **Coin Flip units move, play does not**: coinflip d5 5,608,920 ->
  5,608,754 (-166); coinflip2hg 2,451,752 -> 2,452,487 (+735, freed budget re-spent in pinned decisions); d3 unchanged.
  So the **Coin Flip smoke GT units (`gt_logs` `.units`) move** with identical outcomes. Its regression rows are expected
  to behave the same; they were not run, because d5 costs 140-225K units/game.
* As on Grozoth, most matched bases ran no single unpaid step (10,274 `base_paid_or_not_one_step`). The WIP build splits
  that counter into zero-step vs paid.

## G14 -- the graded no-win line compiled and validated, the EMPTY-first order, the gate (integrator G14, 2026-12-27; scratch `g14/`)

### Review of the G13 WIP (`9e728c431`) before building, and the two fixes (`cfdab5f27`)
* **Win selection, the cut and the early exits are untouched.** Every graded update is an `else if` behind the existing
  strict win test; it writes `best.nowin_tb` and `best.phases` only, never `best.win_turn`, the cut (`FsChildCut` reads
  `best.win_turn`), a horizon exit, a store or the idh / order-oracle bookkeeping. `GradeBetter` requires BOTH lines to be
  no-wins, so once a win is adopted no grade can displace it. In the single-main boundary fan the graded adoption
  (`graded_upd`) suppresses the first-verified-win exit. The memo stores keep the refutation only (`NowinStoreLine`), so
  with `MTG_NOWIN_LINE=0` every store writes exactly what it wrote before (a no-win `best` had no phases).
* **Fix 1 -- the leaf graded under a different predicate from the node.** The depth-0 leaf graded under
  `leafeval::Active()` (= GradeNoWin OR ValueRes) while the node's graded-hit rule keyed on `GradeNoWinEnabled()`; with
  ValueRes on and GradeNoWin off a leaf could grade at a node whose memo hits were not restricted (grade = f(cache)).
  Both now use `GradeNoWinEnabled()` (the default arms are unaffected).
* **Fix 2 -- a pass ROOT taking a graded memo hit.** A memo stores a no-win without its phases (by design: a memo is
  shared across hand permutations), so a root hit would hand the executor an EMPTY line where a miss hands it the graded
  line: the decision would depend on the memo's contents. The root never reads the game cache (`g_fsline_nest > 0`
  gate) and its per-decision key is new each pass, so only the fill-in re-run could meet its own root entry; the root
  now refuses every no-win hit at a graded node (`nowin_hit_ok`: `g_fsline_nest > 0 && graded && same order`). Below
  the root a stripped replay only empties phases of LATER turns, which the executor never commits for a no-win line
  (an unverified line keeps the current turn only); the current turn's main-1 plan, its breakpoint actions and its
  boundary pins all come from the root's own children and FSLineTail, which are never memo answers.
* Checked, no change needed: a graded line always carries its full current turn (a grade propagates only along
  adopted phases, and FSLineTail pushes its main-2 phase whenever its result is adopted); `best.truncated` is only set
  by order-free WIN reuse or budget breaks, neither of which a graded adoption needs to carry; the TT's rollout memo
  replays `leaf_tb` on a hit (TranspositionTable.h `NoWinEntry`), so a rollout hit grades exactly as a miss.
* Residual (pre-existing, inherited): a no-win refutation stored after a budget-gated prune that books no truncation
  (twin-reuse gate, group-wave tranche bound, m2-fix skip) is partial; a graded hit on it replays that partial grade.
  Same exposure as the no-win bound itself has always had; unbudgeted play is exact.
* Unit cases (in `test/unit/test_leaf_kill_only.cpp`): a no-win decision returns its graded line (main 1 + main 2) and
  `=0` the empty line; a warm game cache returns the same graded line as a cold one; a reachable kill returns the same
  line arm on / off.

### Quick check (`g14/q1/`, `mtg.nwl` = src `cfdab5f27`, 1 thread per arm, d5 b20)
| game | arm | win | units | digest | FALLBACK lines |
|---|---|---:|---:|---|---:|
| g20 (s2022) | off | none (9) | 223,724 (= G11) | 6b1dddf7 | 6 |
| g20 (s2022) | **on** | none (9) | **104,207 (-53%)** | 7de9db9c | 1 (T8: the last turn, no leaf below it, so no grade) |
| g04 (s2006) | off / on | T4 | 176,864 / 176,864 | bfaab536 / bfaab536 | 0 / 0 |

Every pass of g20's decisions costs exactly the same units on and off (T1 5,402, T2 20,601, ...): the saving is the
fallback re-search alone. `memo_refused=0`, `memo_replayed=8`, `graded_leaves=1,018`. The one remaining fallback is the
final turn of a no-win game (nothing can win; the search reaches no leaf to grade).

### Identity census 1: G8's census manifest, both arms in one pooled batch (`g14/bi/`, 412 jobs, 2 threads, 60 min)
`g8/bi_g8.json` (every suite deck's smoke d0 + d3 rows, the 2HG profile-driven rows, Grozoth's 22 d5 + 22 d3 held-out
games) x {`MTG_NOWIN_LINE` on, off} via per-job `"flags"`. **Play moved on NO job: 206 / 206 digests identical** --
the graded line picks exactly what the fallback picked wherever these games fell through. Units moved on 8 decks only
(every other deck byte-identical, units included):

| deck (rows) | units new/old | ms new/old |
|---|---:|---:|
| Grozoth kc1 (44 games, d5 + d3) | **0.926** | 0.904 |
| Storage Lands | 0.788 | 0.835 |
| Fluctuator 2HG | 0.853 | 0.890 |
| Buyback | 0.869 | 0.846 |
| Gods | 0.935 | 0.995 |
| Accomplished Alchemist | 0.973 | 1.093 |
| Coin Flip | 0.999 | 1.121 |
| Keep Mana | 1.0015 | 1.054 |

Whole census: 0.945x units. ms is contended (box load ~25) and reported only beside units. Keep Mana's +0.15% with
identical play is the refused-hit cost G13 predicted (a no-win any-depth / leaf-free / permuted answer recomputed at a
graded node); it is the only deck where it outweighs the removed fallback in this census.

### Identity census 2: every smoke d5 row (1-head + 2HG, shipped profile and budget), 3 games each (`g14/bi5/`, 300 jobs)
Census 1 had no single-head d5 rows, so the suite's play-setting rows were added: `regression_cases.sh` SMOKE d5 rows,
games 0-2 of each, both arms pooled. **Play moved on NO job: 150 / 150 digests identical.** Units moved on 17 rows;
whole census 0.966x. Decreases: Sea Creatures 2HG 0.556, Buyback 2HG 0.689, Creatureless Burn 2HG 0.762, Fluctuator
0.852 (and 2HG), Buyback 0.861, Alchemist 2HG 0.977, Mirrorwing 2HG 0.998, Coin Flip 0.999 (and 2HG). **Increases
(identical play): Hydras 2HG +1.65%, Maze's End +0.55%, Beasts 2HG +0.43%, Keep Mana +0.25%, Storage Lands 2HG +0.22%,
Wellwisher Elves +0.05%, Maze's End 2HG +0.04%.** Every other deck byte-identical, units included (value-leaf decks and
Hinata among them, as expected: the committing pass of a value-leaf deck never grades).

Over both censuses play is identical on 356 / 356 pairs: wherever these games fell through, the graded line chose what
the fallback chose. The increases are the price of keeping a grade independent of the memos (a graded node recomputes an
any-depth / leaf-free / permuted no-win answer instead of taking it); see the refusal counters below.

### The first-pass ordering heuristic `MTG_BP_EMPTY_FIRST` (G11 route 1): wired, default OFF (`619bebebb`)
FSLineWin's breakpoint-node child loop moved, unchanged, into a lambda (`bp_node_children`). With the flag ON the base
loop scores only each pending base's EMPTY continuation (phase A) and stashes the base (plan, prefix snapshot, node_vals
slot); after the base loop, every stashed base's ranked children run in base order (phase B), stopping before the EMPTY
arm. Nothing is removed at any budget: the same children are scored, in another order. With the flag OFF the code path
is the old loop (g04 / g20 byte-identical to `mtg.nwl`, units included).

Held-out A/B on Grozoth's 44 kc1 games (seeds 4001+k gi k; ON in the `g14/c3` pooled batch vs the default arm of census
1, same defaults):

| rows | games | play moved | slower | faster | units ON / OFF | ms ON / OFF |
|---|---:|---:|---:|---:|---:|---:|
| d5 b20 | 22 | 15 | 0 | 0 | **1.286** | 1.156 |
| d3 b10 | 22 | 15 | 0 | 1 (-1 turn) | **1.195** | 1.096 |

**It costs units (+25% over the 44 games) for no win-turn change.** g04 alone was the case G11 read (98,279 vs 176,864
units, -44%, same T4), but on the sample the order loses: (1) when the winning line is a RANKED child of an early base,
the old order reached it (and its horizon exit) before the later bases' subtrees; EMPTY-first first pays every pending
base's EMPTY subtree; (2) the EMPTY pre-skip (`BpNodeEmptySkip`: EMPTY is a guaranteed duplicate of a ranked child) and the
node put-back fold need child 0's apply, which phase A no longer has, so EMPTY arms the old loop skipped are scored.
No slower game, so no d8 b0 recovery is owed. Default stays OFF; the call is the USER's (see the closing questions).

## G15 -- the held-out NOWIN A/B, the slower games' mechanism, EMPTY_FIRST deleted (integrator G15, 2026-12-27; scratch `g15/`)

### Held-out NOWIN A/B (`g14/c3`, mtg.bpef, 14 decks x 1-head/2HG x 32 games, seeds 8008001+gi, both arms pooled)
Read with `python3 g14/tools/abcmp.py g14/c3/logs old g14/c3/logs new` (no-win = 99).

| deck | moved | slower | faster | sum(new-old) | units new/old |
|---|---:|---:|---:|---:|---:|
| Buyback | 3 | 0 | 0 | 0 | 0.7125 |
| Buyback 2HG | 6 | 0 | 1 (gi22 no-win -> T6) | -93 | 0.6299 |
| Coin Flip / 2HG | 0 / 0 | | | 0 | 0.9999 / 0.9698 |
| **Creatureless Burn** | 1 | **1 (gi31 T8 -> no win)** | 0 | +91 | 0.8661 |
| Creatureless Burn 2HG | 2 | 0 | 0 | 0 | 0.8602 |
| Gods / 2HG | 0 | | | 0 | 0.9969 / 0.9981 |
| **Keep Mana** | 1 | **1 (gi1 T8 -> no win)** | 0 | +91 | 1.0305 |
| **Keep Mana 2HG** | 1 | **1 (gi1 T8 -> no win)** | 0 | +91 | 0.9967 |
| Storage Lands 2HG | 0 | | | 0 | 0.9723 |
| Hydras 2HG, Sea 2HG, Wellwisher Elves / 2HG | 0 | | | 0 | 1.0003, 1.0014, 1.0019 / 1.0038 |
| Alchemist, Beasts, Fluctuator, Hydras, Maze's End, Mirrorwing, Sea, Storage Lands (1-head), their 2HG rows not listed | 0 | | | 0 | 1.0000 |

Three rows are net worse until the slower games recover at d8 b0 (`g15/rec`, running at handoff).

### Repro check (task 1): seed 8008002 gi1 IS game 1 of the 32-game job
`BatchRunner` shuffles game k of a job on `seed + k` with global index `game_index + k` (BatchRunner.cpp ~2611), so
`--seed 8008002 --game-index 1` reproduces it. Confirmed by units: `g15/repro` (mtg.bpef, d5 b20 via the profile,
FD trace) gives Keep Mana old 22,358 / new 57,716 and Creatureless Burn identical units to c3. G14's recovery manifest
covered only the 1-head Keep Mana game; G15 added the 2HG game and Creatureless Burn gi31 (`g15/rec/rec.json`).

### Mechanism, Keep Mana s8008002 gi1 (game logs `g15/repro/trace_*`, root dump `g15/t1/tb.err`)
* First divergence T1. Old: Breeding Pool + **suspend Search for Tomorrow** (not logged as an action: card 51 leaves the
  hand, the Pool is tapped, the Forest arrives T3), Nature's Lore T3, wins T8. New: Breeding Pool, pass; never
  suspends Search, one land through T3, no win.
* T1 runs two ladders. The ungraded one (tb=-1 everywhere) ends on a beyond-horizon T7 estimate. In the graded ladder
  every root child at every depth grades tb=18,000,000 and every plan has val=0; the ONLY discriminating result is
  **d5: "Breeding Pool + Search for Tomorrow" win=8** (a beyond-horizon tail estimate). The **d6 pass** (not aborted:
  an overrun abort rolls back to the previous pass) returns no-win for every child, the ladder adopts it (deeper pass
  overrides an unverified estimate, by design), all children tie, and the first-reached child (Breeding Pool, pass) is
  the graded line. Old: phases=0 -> the executor's fallback SolveWithLookahead on a FRESH budget picked the suspend.
  So the old arm did not rank better; it won because a second, separately budgeted search reconsidered the turn.
* Whether that is a budget bound (recovers at d8 b0) or a defect of the d6 pass (trunc_events=88 are budget-gated cuts
  inside passes; the Search subtree may be among them) is what `g15/rec` decides. If it does NOT recover, the next
  question is why the d6 tail of the suspend child loses a T8 win that the d5 tail and the real game both reach.

### A real defect found on the way: the graded line dropped the fallback's third key (FIXED, `9b13b4441`)
The full scenario run on mtg.bpef (`g14/scen.log`) had ONE failure, `cyclone_putback_unusable_before_redraw`: PASS with
`MTG_NOWIN_LINE=0`, FAIL with it on (no T1 Brainstorm). SolveWithLookahead ranks candidates by win turn, then the graded
leaf where it differs, then **plan.value**; the graded FSLine update (`GradeBetter`) kept the FIRST-REACHED child on an
equal grade, which in a no-damage horizon is the idle pass. `GradeBetterP` adds the third key (equal valid grade ->
higher plan.value; the incumbent's plan is the front phase of `best`) at the nine node sites; the single-main boundary
fan (crossing variants, no node plan, no fallback analogue) keeps first-reached. Ungraded pairs never tie-break, so
`MTG_NOWIN_LINE=0` is byte-identical. On mtg.tb the scenario PASSES; Keep Mana gi1 and Creatureless Burn gi31 are
byte-identical to mtg.bpef (their tied children all have val=0, so the third key is inert there).

### Creatureless Burn s8008032 gi31
First divergence T2. Old idles (keeps the drawn Mountain), then T3 Mountain + Magma Jet + Fireblast. New does that on T2.
Both reach opponent 11; the scry's timing changes every later draw (new draws Ensnaring Bridge, then stalls). Root
cause not yet dumped (next: `MTG_FS_ROOT_DUMP=2` on mtg.tb) -- read it only if the d8 b0 recovery fails.

### `MTG_BP_EMPTY_FIRST` census and deletion (`9b13b4441`)
Every smoke d5 row, 3 games, ON (`g14/c3` `__ef`) vs default (`g14/bi5` `__new`), read with `g15/tools/efcmp.py` (G14's
regex missed rows carrying `free_avg=`). **No deck faster; one slower job (Cyclone, +1 turn over 3 games).** Units on
moved rows 1.08x (Donate 2HG 2.32, Donate 1.35, Beasts 2HG 1.24, Cyclone 1.18, Edf 1.11, Storage Lands 1.11, Mill 1.10;
lower: Buyback 0.89 / 0.93, a few 0.98-0.99). With Grozoth (+28.6% / +19.5%, one d3 game -1 turn) the fleet's net
win-turn change is 0. Dead agent lever -> deleted (enum slot, name, flag reader, phase-A/B code; `bp_node_children`
keeps the plain loop, default-identical by construction).

### d8 b0 recovery (`g15/rec`, mtg.tb, both arms): ALL THREE RECOVER
| game | old d5 | new d5 | d8 b0 new | d8 b0 old | units (new = old) |
|---|---:|---:|---:|---:|---:|
| Keep Mana s8008002 gi1 | T8 | no win | **T8** | T8 | 10,859 (digests equal) |
| Keep Mana 2HG s8008002 gi1 | T8 | no win | **T8** | T8 | 10,881 |
| Creatureless Burn s8008032 gi31 | T8 | no win | **T7** | T7 | 109,105 |

The slower games are budget-bound: at an unlimited budget the graded search finds the win. At d5 b20 the old arm won
them only because the fallback re-searched the turn on a fresh budget (the USER's "a bug if we have to open main 2 just
to reconsider options" shape), not because its ranking was better. The aggregate bar still reads +91 on those three
rows at 32 games (one no-win each, scored 99) -- on mtg.bpef; the A/B's NOWIN arm must be re-run on mtg.tb (the
tie-break moves play wherever a tie had unequal plan values).

## G16 -- NOWIN on the tie-break binary, the bounced-land exemption (integrator G16, 2026-12-27; scratch `g16/`)

### Unit + scenarios on mtg.tb (src `9b13b4441`)
* Scenarios (G15 chain6, `g15/scen.log`): **797 / 797 pass** (the Cyclone put-back fixture included).
* `mtg-test-g14`: 146 / 147 at first. The failing case, "a no-win decision returns its graded line", had never run:
  its fixture (`NoKillBoard`, 20 life) reaches a T8 kill from T6 at depth 2, so BOTH arms return win_turn 8. Fixed
  in the test (60 life, a genuine no-win window). That exposed the memo case: cold 4 phases, warm 2. Not a decision
  change: a no-win memo stores the refutation without phases (`NowinStoreLine`), so a warm hit below the root
  returns a shorter TAIL, and the executor keeps only this turn's main 1 + main 2 of an unverified line
  (AIEngine ~5971). The committed prefix is identical cold and warm; the case now compares that prefix. **147 / 147**
  (`c47ddd4d7`).

### The bounced-land exemption (`MTG_BP_BOUNCED_LAND`) and the widened readers audit (`MTG_LAND_RET_WIDE`)
USER 2026-12-27: "3. Let's try them out." (the roadmap and the bounced-land exemption, moved ahead of "last").
* **Rule.** At the section window (ApplyPlanDirect, the one site both worlds use), the hand half stands down when
  EVERY gained card is a non-creature land that was on our battlefield when the section opened (a 128-bit mask of
  card numbers taken with the other section snapshots and reset with them), NO land drop is open, and the readers
  guard holds (`KarooCycleReadersAbsent`). With no drop and no hand reader the returned land is no option for the rest
  of the phase. An open drop keeps the breakpoint (the land is one the root could not play); a drop a later cast
  opens arms that section's extra-drop half. Census bit 10 (0x400) counts the stand-downs.
* **Why it is a sound fold.** The plan's own bounce choice is part of the plan, so the root already evaluated the
  line with the land returned; the breakpoint could only add continuations the returned land makes possible, and
  with no drop and no reader there are none.
* **Widened audit.** `CardDefinition::land_return_inert_wide` = the G8 whitelist plus the keys of the Blood Sun and
  Maze's End lists (CardDatabase.cpp lists each key and why). Two read a land in hand but never inside our main phase:
  Burgeoning (an opponent's land play) and Manabond (our end step). Talon Gates of Madara (`hand_put_self_cost`) is
  NOT audited: a returned Talon Gates can be put again from hand. Both levers default ON as sound folds; `=0` per job.

## G17 -- p1 read (NOWIN on mtg.tb), the exemption build (integrator G17, 2026-12-27; scratch `g17/`)

### p1 (`g16/p1/`, mtg.tb = src `9b13b4441`, 592 jobs / 3006 games, 2 threads, 11:04-14:1x, rc=0)
**Held-out NOWIN A/B, per game** (`g14/tools/abcmp.py`, no-win scored 99). c3 = 14 decks x 1-head/2HG x 32 games
(`g14/c3` `__old` vs p1 `__tb`); ab2 = games 32..127 of the same series for Keep Mana / Creatureless Burn (+2HG),
both arms in p1.
| deck | games | moved | slower | faster | sum(new-old) | units new/old |
|---|---:|---:|---:|---:|---:|---:|
| Keep Mana | 32 + 96 | 1 + 0 | 1 | 0 | **+91** | 1.031 / 0.991 |
| Keep Mana 2HG | 32 + 96 | 1 + 0 | 1 | 0 | **+91** | 0.997 / 1.000 |
| Creatureless Burn | 32 + 96 | 1 + 1 | 1 | 1 | **+90** | 0.866 / 0.981 |
| Creatureless Burn 2HG | 32 + 96 | 2 + 4 | 0 | 1 | -1 | 0.860 / 0.872 |
| Buyback | 32 | 3 | 0 | 0 | 0 | 0.713 |
| Buyback 2HG | 32 | 6 | 0 | 1 | -93 | 0.630 |
| the other 22 rows | 32 each | 0 | 0 | 0 | 0 | 0.970-1.004 |
The three slower games are the same three as G15 (Keep Mana s8008002 gi1, Keep Mana 2HG s8008002 gi1, Creatureless Burn
s8008032 gi31), byte-identical between mtg.bpef and mtg.tb; all three recover at d8 b0 (G15 table, run on mtg.tb).
The 96 extra games per deck add no slower game and two faster ones.

**Identity census** (`g17/tools/census.py`: g14 `bi` + `bi5` `__old` vs p1 `__tb`/`__tb5`, 356 jobs incl. Grozoth kc1 44
and every smoke d5 row x 3 games): **0 digests moved, 0 turn changes.** Units-only changes on 16 rows (total 0.9944x;
Sea 2HG 0.556, Creatureless Burn 2HG 0.762, Storage Lands 0.929, Fluctuator 0.85, Beasts 2HG **1.249**, Hydras 2HG 1.017).
Grozoth kc1 identical (1.0000).

**Gate** (`g17/gate.py` = G14's with `new` -> p1): Grozoth d5 b20 vs Hinata shipped d5 b30, 100 + 100 games, seeds
2002-2101: **units 0.955 +- 0.130 (1 se)** vs the 0.65 bar (G12 gate100: 0.934 +- 0.134); ms 2.16 +- 0.48 (contended);
win turns Grozoth 5.110, Hinata 5.340; top-5 unit share 20.3% / 21.7%. Grozoth vs G12 gate100: 1 game's play moved, no
slower/faster, units 0.980. Hinata identity vs G12 98/100 (NOWIN moves two Hinata games' digests, not their turns).

**Verdict by the bar.** Clause 1 (every slower game recovers at d8 b0): MET. Clause 2 (every deck net <= 0 on the larger
sample): **NOT MET** on Keep Mana, Keep Mana 2HG, Creatureless Burn (+91 / +91 / +90 over 128 games, one no-win game
each). Mechanism: NOWIN acts only at a phase whose first search returned no line, so each divergence is necessarily a
fell-through phase where the old arm's fallback `SolveWithLookahead` re-searched on a fresh budget (Keep Mana gi1:
traced in G15 -- the d6 pass, budget-truncated with trunc_events=88, returns no-win for every child and overrides d5's
"Breeding Pool + suspend Search" win=8 estimate; the fallback found the suspend). Creatureless Burn gi31's root dump was
never taken (G15 deferred it behind the recovery, which passed). So the old wins are the second search's, which the
USER calls a bug in the first ("2nd search helping by RECONSIDERING"); but the strict bar leaves this a **USER
decision**. Recommendation: NOWIN ON, and fix the first search's real defect -- a budget-truncated deeper pass whose
children all read no-win overriding a shallower pass's win estimate -- as the follow-up (it is what the fallback was
masking). The WIP keeps `MTG_NOWIN_LINE` default ON on this local branch; the parent must not land it ON without the
USER's ruling.

**GT movers from NOWIN** (for the parent's landing accept): the census moved no smoke-row digest at 3 games per row;
the c3 held-out moves are on Buyback (+2HG), Creatureless Burn (+2HG), Keep Mana (+2HG). Expect those six to be the
candidates in smoke/regression; the census cannot rule out others on rows with more games than 3.

### The exemption binary (`g17/mtg.bl`, src tree `d1afa6fa`, = commit `082de6cd7`'s src)
WIP `082de6cd7` compiled cleanly as written (no edits). `mtg-test-g14` **150 / 150** (the three G16 cases included;
`g17/unit.log`); full scenarios on mtg.bl **797 / 797** (`g17/scen.log`). p2 launched 14:58 UTC from `g17/chain1.sh`
(PID 1545742; `g16/p2/p2.log`, DONE marker `g16/p2/DONE`).

### p2 (`g16/p2/`, mtg.bl, 468 jobs / 1440 games, 14:58-18:3x, rc=0): the bounced-land exemption measured
Arms: `__bl` = both levers ON (NOWIN ON) vs p1 `__tb` (NOWIN ON, levers absent = old behaviour); Blood Sun both arms in p2.
Read with `g17/tools/pair.py` (per game) and `g17/tools/census.py` (per job).
| rows | games | play moved | slower | faster | sum turns | units bl/tb |
|---|---:|---:|---:|---:|---:|---:|
| Grozoth gate (d5 b20, seeds 2002-2101) | 100 | 5 | **3** (g00 5->6, g22 6->7, g25 4->5) | 0 | **+3** | 1.009 (per game 0.68-**4.54**, g25) |
| Grozoth kc1 (G8 census) | 42 | 4 | 0 | 0 | 0 | 1.019 (max 1.32) |
| identity `__id0` (levers =0) vs p1 | 6 | 0 | 0 | 0 | 0 | **1.0000** (digests equal) |
| Maze's End 1-head / 2HG | 32 / 32 | 0 / 0 | 0 | 0 | 0 | 0.9986 / 0.9994 |
| Blood Sun 1-head / 2HG (b20, profile) | 32 / 32 | 0 / 0 | 0 | 0 | 0 | 0.9999 / 0.9999 |
| every smoke d5 row x 3 games (bi + bi5) | ~300 jobs | 0 outside Grozoth | 0 | 0 | 0 | 1.0031 total; Walls 2HG 1.0015 units-only |
So the exemption fires almost only on Grozoth, and there it COSTS: +0.9% / +1.9% units and three games a turn slower,
none faster. On Blood Sun and Maze's End (the decks the USER hoped it would help) it is inert: no play change, units
-0.01% / -0.1%. ms ratios are contention noise (the identity arm reads 1.8x ms on equal units).
**GT movers from the exemption:** Grozoth only (Walls 2HG units-only, no digest).
Next: `g17/probe` (site/census counts per deck x arm) and `g17/rep` (d8 b0 + d5 traces of g00/g22/g25).

### Roadmap probes (`g17/probe/`, mtg.bl, `MTG_BP_PROBE=1 MTG_BP_SECTION_CENSUS=1`, 6 games/deck, seed 9009001, d5 b20)
One process per deck x arm (the counters are process-global, printed at exit; diagnostic exception to the pooled-batch
rule), 1 thread each, two at a time. Summaries: `g17/tools/probesum.py`.
| deck (arm) | site 10 section notes | hand gain (all lands) | 0x400 stand-downs | breakpoint sites: put_in_hand / deferred_cantrip / post_entry_act (class B) | real units |
|---|---:|---:|---:|---|---:|
| Grozoth (off) | 278,475 | 125,146 (73,358) | 0 | 969,817 / 269,960 / 639 | 267,007 |
| Grozoth (bl) | 243,672 | 111,786 (63,472) | 8,725 | 923,892 / 264,500 / 560 | 265,546 |
| Blood Sun (off) | 418,717 | 45,938 (15,037) | 0 | 445,279 / 633,471 / **0** | 289,233 |
| Blood Sun (bl) | 418,706 | 45,926 (15,025) | 4,264 | 441,007 / 633,472 / **0** | 289,233 |
| Maze's End (off) | 37,560 | 12,139 (9,235) | 0 | 46,655 / 23,408 / 7,479 | 205,840 |
| Maze's End (bl) | 37,491 | 11,151 (8,247) | 783 | 45,281 / 23,408 / 7,434 | 205,695 |
Reading: (1) the exemption stands down 1-4% of section notes and moves units by -0.5% / 0 / -0.07% on these samples; it
is not a lever of any size on any of the three decks. (2) **Class B (post-entry activations, roadmap step 2) has no
headroom on Grozoth (~0.05% of breakpoint firings) or Blood Sun (none at all); on Maze's End it is ~10% (7.4K of 76K).**
(3) The firings are dominated by put_in_hand (class C/D: a cast that put a card in hand) and deferred_cantrip (class D,
unknown cards, must stay). So by the roadmap's own condition, class B is worth prototyping, if anywhere, only for Maze's
End; class C (known cards to hand: tutors, bounces) is where the counts are, and it is the USER's to approve (step 3:
"present the counts and the expected saving before building anything").

### The exemption's slower games (`g17/rep/`, mtg.bl, one pooled batch, 2 threads)
| game | d5 b20 tb / bl (units) | d8 b0 tb / bl | d8 b0 units |
|---|---|---|---:|
| g00 | T5 (397K) / T6 (625K) | T5 / **T5**, digests equal | 12.46M / 12.35M |
| g22 | T6 (51K) / T7 (93K) | T6 / **T6**, digests equal | 4.98M / 4.97M |
| g25 | T4 (16K) / T5 (74K) | T4 / **T4**, digests equal | 3.4K / 3.4K |
All three recover at d8 b0 (clause 1 met); Grozoth stays net +3 over 100 games (clause 2 NOT met), and the exemption
costs units where it moves play. g25's first divergence (`g17/tools/firstdiv.py`): T2 main 1, both arms play Gemstone
Mine, Trinket Mage, Breeding Pool, the second Exploration; the exemption arm then plays the second Selesnya Sanctuary
bouncing the just-played Breeding Pool (third drop, none left open, so the hand half stands down). The old arm's
breakpoint re-solved the post-bounce state and kept the Sanctuary; old T3 = Amulet + Sanctuary + Myojin + Apex
Altisaur (T4 win), new T3 = two Pools + Amulet (T5). So at a finite budget the breakpoint was not redundant: its
re-solve evaluated the post-bounce state more deeply than the root's plan tail did. That is the "second search
reconsidering" shape inverted -- the exemption removes a reconsideration and exposes the root's mis-valuation of the
Karoo-bounces-a-fresh-land line.
**Verdict: `MTG_BP_BOUNCED_LAND` DEFAULT OFF pending the USER** (roadmap: "default ON once validated"; "a step that does
not pay is reverted and recorded here"); `MTG_LAND_RET_WIDE` stays ON (a sound audit; with the exemption on it moved
no play on Blood Sun / Maze's End, and alone it only widens the existing Karoo-cycle readers guard -- not separately
measured, see the open item below). Open for the USER: keep the exemption code (default OFF) or delete it.

### p3 (`g17/p3/`, `g17/mtg.off` = src after `c160f4779`, shipped defaults: NOWIN ON, BOUNCED_LAND OFF, LAND_RET_WIDE ON)
Unit 150/150 on the rebuilt test binary. 360 jobs / 1270 games, every p2 row except the gate, no lever flags.
* vs p1 `__tb` (smoke rows, kc1, Maze's End): **349 jobs, 0 digests moved**, units 0.9993 total.
* Blood Sun 1-head / 2HG vs p2 `__old` (both levers 0): 0 moved, units 1.0000 / 1.0000 -- LAND_RET_WIDE alone is
  play- and unit-identical on Blood Sun; on Maze's End units 0.9996 / 1.0000, no play change.
So the shipped defaults move NO GT beyond NOWIN's own movers.
* Side observation (not ours to fix here, flagged): Beasts 2HG smoke s1001 gi1 is digest-identical in every binary but
  its units read 27,168 on mtg.tb and mtg.bl versus 14,253 on mtg.nwl and mtg.off (gi0 24,033 vs 24,256). The
  binaries differ only in code paths Beasts does not reach (and in BOUNCED_LAND, which mtg.tb does not even contain),
  so this looks like units depending on pool/cache history -- the "caches must not change units" class. Single-job
  repro queued after the root dumps.

### Why the exemption COSTS units and turns (coordinator's question; `g17/rd/`, g25, `MTG_FS_ROOT_DUMP=2`, `_SIM=1`, FD trace)
* **The flipped decision.** T2 root, plan "Gemstone Mine: Trinket Mage". Every bp-child reads the same in both arms
  (rank 0 = [Breeding Pool, Exploration, Selesnya Sanctuary@2nd drop] win 5; ranks 1-3 and the empty arm win 9). The
  ONLY root difference is the **chain-slot tail** (`bp=kBpChainChoice`, the continuation that itself opens a
  breakpoint, = [Breeding Pool, Exploration] keeping Sanctuary in hand): **old win 4, new win 9**. Both start that tail
  from the same board; inside it the T3 node (d1) of the old arm reaches the Amulet + Sanctuary + Apex Altisaur child
  (T4 kill, Myojin cast T4), while the new arm's T3 node rolls out 13 children whose T3 plans are Karoo-bounce land
  sequences (e.g. "Sanctuary[bounce] + Amulet + Apex Altisaur" with Myojin left in hand) and none reaches T4. So the
  root falls back to rank 0 (win 5) and the real game plays the Sanctuary bouncing the fresh Pool at T2 (T5 kill).
* **Where the "freed" budget goes: nowhere -- none is freed.** The old arm's early win=4 sets `cutoff=4` for every
  later rollout under the root, so they stop at T4. The new arm never finds T4, so every rollout runs to cutoff 9:
  **3,161 rollouts vs 685** under the T2 root, T2 decision **27,880 units vs 6,578** (4.2x), game 73,807 vs 16,252.
  Both arms complete only d1 at T2 (`searched_depth=1`). The unit increase is the lost alpha bound, not extra
  breakpoint work.
* **Why the T3 node loses the line (mechanism, partly inferred).** With the exemption, a Karoo bounce whose land
  cannot be replayed no longer opens the site-10 hand breakpoint, so the bounce composites become plain leaf plans
  ranked by static value and evaluated by their own greedy tails; the old arm's breakpoint re-solve after the bounce
  re-decided the REST of the turn on the post-bounce state (here: what to do with the Amulet mana and Myojin / Apex).
  The rule's premise ("the returned land is no option for the rest of the phase") holds; what it misses is that the
  breakpoint also re-decides every other action after the bounce -- the "second search reconsidering" shape, so the
  defect it exposes is in the first search's valuation of the post-bounce remainder (Myojin's post-entry activation is
  class B, `post_entry_act`, which the plan does not fold in). Not yet proven card-by-card: the T3 node's candidate
  ranks were not dumped (`MTG_FS_ROOT_DUMP` covers only the outermost node).
* **Proposed amended shapes (none built):**
  1. **Stand down only when the bounce leaves nothing to re-decide**: the bounced-land check AND no action of the plan
     follows the bounce AND nothing the section landed has a pending activation (the site-9 class). Then the stood-down
     re-solve could only have offered the inert land, which is the exemption's own soundness argument made true at a
     finite budget, not only at unlimited.
  2. **The root fix the USER's rule points at**: fold post-entry activations into the plan (roadmap class B; Myojin of
     Life's Web is exactly that card) so the plan's own valuation sees Myojin -> Apex; then re-measure the exemption.
     The census counts class B low on Grozoth (560-639 firings per 6 games) but this game shows the count is not the
     value.
* **Beasts 2HG unit oddity, resolved as a units-determinism defect (flag for the parent/USER).** The same job run ALONE
  gives 51,844 units on both mtg.bl and mtg.off (gi1 14,253); inside the pooled p1/p2 batches it read 64,759 (gi1
  27,168), inside p3 / g14 bi5 52,067. Digests equal everywhere. So units depend on POOL HISTORY (what the thread ran
  before), not on the binary -- the "caches must not change units" class; it adds noise to every unit A/B and to the
  gate. Not investigated further here.

## G18 -- the units-history carrier (fixed), the cut-pass override (MTG_TRUNC_PASS_KEEP), the amended exemption (integrator G18, 2026-12-27; scratch `g18/`)

### Task 1: units depended on batch history -- carrier FOUND and FIXED (`0b6aad051`)
* **Minimal repro** (`g18/h/`, `mtg.off` = HEAD src, `--threads 1`, each scenario its own process; a chunk job needs
  BOTH `seed = base + k` and `game_index = k`): Beasts 2HG smoke game 1 (seed 1002) is **14,253 units alone**, and
  14,253 after Beasts 2HG game 0, Beasts 1-head game 2, Angels, or Hinata 2HG -- but **27,168 after Beasts 1-head
  game 1 or Beasts d3 game 1** (the SAME seed 1002, another job). Game 0 likewise 24,033 alone vs 24,256 after
  Beasts 1-head game 0. Digests equal; only the meter moved. So the carrier is state keyed on the game SEED that
  survives the game, and the suite's 1-head / 2HG / d3 / d5 rows all play the same seeds (the pool's LPT order puts
  same-profile jobs next to each other on a worker).
* **Carrier: the `_pab1` aspiration bound** (TurnSolver.cpp, the `_pab` block of `FullSearchLine`'s pass loop):
  `s_pab_seed / s_pab_win / s_pab_turn` were function-static `thread_local`s, never cleared per game. Pass 1 of a
  top-level decision is bounded at "the previous committing decision's win turn" when `s_pab_seed ==
  state.game_seed`. The sparse ladder (mode 4, the shipped `value_play` default on most decks) turns `_pab1` on, so
  the previous job's same-seed game handed its LAST decision's win turn to the next game's T1 pass 1. The bound
  changes which passes are bounded and therefore the units the start gate reads -- i.e. the budget, i.e. potentially
  play. Not in `docs/design/cache-unit-neutrality-audit.md` (not a cache) nor in the 2026-10-14 thread_local audit
  (it predates `_pab1`, HO3 2026-11-25). The bottoming trials share the real game's seed too (the reason `_pabt`
  exists); the post-bottoming `ClearPerGameCaches(false)` now also drops a trial's commit.
* **Fix**: the three values are `p18ab::` namespace state, cleared in `ClearPerGameCaches` and swapped by the
  observer isolation. Repro on `mtg.f1` (`g18/h/f1`): every scenario now equals its alone value (14,253 / 24,033).
* **Owed (running, `g18/big`):** the per-game invariance check at scale -- smoke rows as 1,098 one-game jobs in a
  random order at 2 threads (`__s0`, TPK off = the fix-1 binary's play) vs the same games in `g18/inv/r1`
  (`mtg.f1`, p3's manifest, default order, 1 thread; PAUSED with SIGSTOP while `big` runs) vs the alone repros;
  and the play A/B of the fix = `r1` vs `g17/p3` (old binary, same manifest, 2 threads) per game (`g18/tools/pg.py`).

### Task 2: the cut deeper pass overriding a completed pass -- `MTG_TRUNC_PASS_KEEP` (default ON, `b808a00f6`)
* **Defect.** `FullSearchLine`'s ladder adopts every pass that was not overrun-aborted, even one that met budget cuts
  inside (`g_fs_trunc_events` / `budgetbind::t_binds` moved). A cut subtree reads as no win, so such a pass is
  pessimistic-only, exactly like the aborted pass the anytime commit already handles. **Fix:** a pass that met a
  cut and reads a strictly later win (or no win) than the last completed pass's win -- or, both no-win, a strictly
  worse graded no-win (`GradeBetter`) -- keeps that pass's line. Equal or better: adopted as before. Re-prices
  only: at an unlimited budget nothing binds (beam truncations aside) and the kept line is one this decision found.
* **The three slower games** (`g18/t2`, `mtg.b3`, 1 thread, d5 b20 shipped profile, NOWIN on, TPK 1 vs 0):
  | game | TPK=0 | TPK=1 | units 1 / 0 | what fired |
  |---|---|---|---:|---|
  | Keep Mana s8008002 gi1 | no win | **T8** | 10,191 / 57,716 | T1 d6 cut pass (no win) vs d5 win 8 (suspend Search) |
  | Keep Mana 2HG s8008002 gi1 | no win | **T8**, digest = the NOWIN=0 arm's | 10,196 / 57,820 | T1 d6 cut pass graded every child 24M vs d5's suspend child 5M |
  | Creatureless Burn s8008032 gi31 | no win | no win (identical) | 16,144 / 16,144 | nothing: T1/T2 searched only d2 (start gate), no cut pass |
  Creatureless Burn's root dump (`g18/t2/q2.err`, game 2): T1 every child graded 1,000,000 at d1 and d2 (Boltwave
  val 300 wins the tie on plan.value); T2 the same shape. The old arm won T8 only because the fallback re-searched on
  a FRESH budget (deeper than the d2 the play budget affords). This game is budget-bound (recovers at d8 b0, G15:
  T7), and no cut-pass override is involved; the TPK rule cannot and should not touch it.
* Held-out A/B (c3 + ab2, arms k1 / k0 / old) and the smoke census (s1 vs s0) are in `g18/big` (running).

### Task 3: the amended bounced-land exemption -- `MTG_BP_BOUNCED_STRICT` (default ON; inert while `MTG_BP_BOUNCED_LAND` is off)
* Amended shape 1, as built: the hand breakpoint stands down only when the bounced-land check holds AND
  `!AnyHandCastableNow(state)` AND `!PostEntryActivationPending(state, pre_plan_keys)` -- i.e. the re-solve could
  offer nothing but the inert land. G17's "no plan action follows the bounce" clause is implied for the site-10
  re-solve, which runs after the plan's whole cast list (a deferred Karoo plays after the casts); what the
  re-solve re-decides is the REST of the phase on the post-bounce mana, which is exactly what the castable test
  guards (g25: Amulet of Vigor untapping the Karoo funds Myojin / Apex).
* Measured in `g18/big`: Grozoth gate (100) + kc1 (44) + Maze's End / Blood Sun 1-head + 2HG (32 each), arms `bs`
  (amended), `bg` (G16 shape), `b0` (off), TPK on in all three.

## G19 -- the verdicts of `g18/big`, the second units carrier (fixed), the TPK root cause (integrator G19, 2026-12-28; scratch `g19/`)

### Task 1 invariance (g18 `S/inv/r1` = mtg.f1, 1 thread, default order; `S/big` s0 = b3 TPK=0, 2 threads, shuffled one-game jobs)
* `pg.py big:__s0 inv/r1logs`, 1,071 smoke games: **0 digest / 0 turn diffs, 1 units diff** (WW Elves smoke d5 gi0,
  1,276 shuffled vs 1,258 default order). `pg.py g17/p3 inv/r1logs` (the fix's pooled A/B, old binary vs f1): 1,243
  games, 0 digest / 0 turn diffs, 1 units diff (Beasts 2HG gi0 24,256 -> 24,033, the `_pab1` carrier). So in this tier
  the `_pab1` leak moved units only, no play.
* Alone check (`g19/al`, b3, 1 thread, each game its own process): 9 s0 games sampled across decks/depths all equal
  their s0 units; WW Elves d5 gi0 alone = 1,276 (TPK on or off).
* **Second carrier FOUND and FIXED (`3b1b13a35`).** The same game run twice in one process reads 1,276 then 1,258
  (`g19/x/E_d5prof.json`); a different-seed predecessor does not carry. No cache toggle (`MTG_*CACHE*`/`*MEMO*` =0, 54
  flags) changed it. Found by a gdb call-path diff on the symbol build (break on `AppendSubdecisionAxes`,
  `BpUnbranchedCanon`): game 1 calls `ElvesBaseProvider::ArrangeCastOrder -> ElvesOrderShortfall -> ApplyPlan`
  where game 2 does not. `t_elves_short_memo` (DecisionProviders.cpp, thread_local, keyed on board + game_seed) was
  never cleared per game, and a hit skips the trial apply and its units. Now cleared in `ClearPerGameCaches`. After the
  fix: E_d5prof reads 1,276 / 1,276, X1 1,276.
* Re-check on the fixed binary (`g19/inv`, mtg.f2 = HEAD src, TPK on, 1 thread, default order, 312 smoke jobs / 1,098
  games) vs `big` s1 (b3, TPK on, 2 threads pooled): **1,069 of 1,071 identical**; the 2 that differ are exactly the
  fixed carrier (WW Elves d3 gi0 2,525 -> 2,543 and d5 gi0 1,258 -> 1,276, both now their alone values).
* Open (not fixed, flagged): the memo still serves a hit at zero units WITHIN a game, which is not "the hit charges what
  a miss would"; making it charge would move Elves play (budget), so it is a play change for the USER's queue, not a
  determinism fix.

### Task 2 verdict: `MTG_TRUNC_PASS_KEEP` FAILS the bar on held-out (`g18/big`, b3, 2 threads; abcmp, no-win scored 99)
* **k0 -> k1 (NOWIN on both, TPK off -> on), 28 c3 rows x 32 + the KM/CB ab2 rows (96 more each):** moved only
  Buyback (units -0.8% / -2.2%, no turn moved), Gods **+185** (3 slower, 1 faster; units 0.822), Gods 2HG **+93** (3/1;
  0.684), Keep Mana **+185** (4/1; 0.815), Keep Mana 2HG **+467** (13/2; 0.785), WW Elves units +0.3/+0.45% (the Elves
  carrier, not TPK). Every other deck byte-identical. Several slower games are a win turned into NO win
  (Gods s8008023 gi22 7 -> none; KM 2HG gi39/47/60/71/78; KM gi25/71/78).
* old -> k1 (the full proposal vs the shipped tree): Keep Mana +276, Keep Mana 2HG +558, Creatureless Burn +90, CB 2HG -1.
  old -> k0 (NOWIN alone): KM +91 and KM 2HG +91 (gi1, the G15 game), CB +90 (gi31), CB 2HG -1 -- the G15 picture.
* Smoke census (s0 -> s1, 1,071 games): 23 units / 10 digest diffs; Gods and Gods 2HG gi2 6 -> no win, Keep Mana and KM
  2HG gi2 8 -> 7.
* **Root cause** (`g19/tr`, mtg.f2, MTG_TRACE=search, Gods s8008023 gi22 TPK 1 vs 0): at T1 pass 1 (d1) reads win 5,
  passes 2, 3 and 4 all read 6, all three met a cut, and TPK kept the d1 line every time; the game never won (36,617
  units vs 515,372 for the TPK-off game that won T7). The premise "the completed pass's win was proven" is false: the
  completed pass is SHALLOWER, and its win is a horizon-leaf / playout estimate (the uncut ladders show the same thing
  -- T1 readings 5, 6, 6, 5 across passes with no cut). Keeping it whenever a deeper cut pass disagrees systematically
  selects the most optimistic shallow estimate.
* **Narrower probe `__tpkn`** (`a74a06404`, job-name key, default unchanged: the win clause fires only when the cut pass
  reads NO win at all, the G15 shape; grade clause unchanged), measured in `g19/p1` (f3, 1 thread). vs k0: Buyback
  identical turns, Gods **+93** (gi28 6 -> none), Gods 2HG **+93** (gi9 6 -> none). Still fails: even an all-no-win cut
  pass is not evidence that the shallower win is real on Gods. (Keep Mana rows: see below.)

### Task 3 verdict: the bounced-land exemption arms (`g18/big`, b3, TPK on in all three; abcmp vs `b0` = exemption off)
| deck (games) | `bs` amended (STRICT 1): moved / slower / sum / units / wall | `bg` G16 shape (STRICT 0): moved / slower / sum / units / wall |
|---|---|---|
| Grozoth gate (100) | 0 / 0 / +0 / 0.9986 / 0.964 | 5 / 3 / **+3** / 1.0094 / -- |
| kc1 (44) | 0 / 0 / +0 / 0.9988 / 0.991 | 4 / 0 / +0 / 1.0175 / -- |
| Maze's End (32) | 0 / 0 / +0 / 0.9997 / 1.070 | 0 / 0 / +0 / 0.9990 / -- |
| Maze's End 2HG (32) | 0 / 0 / +0 / 0.9999 / 0.979 | 0 / 0 / +0 / 0.9994 / -- |
| Blood Sun (32) | 0 / 0 / +0 / 0.9999 / 1.020 | 0 / 0 / +0 / 0.9999 / -- |
| Blood Sun 2HG (32) | 0 / 0 / +0 / 1.0000 / 0.987 | 0 / 0 / +0 / 0.9999 / -- |
* The amended shape is **play-neutral** (no digest moved anywhere) and saves 0.1% units on Grozoth/kc1; wall moves are
  noise (2-thread shared box). It does not help Blood Sun or Maze's End (nothing moved there in either shape).
* The G16 shape is +3 on the Grozoth gate (g00 5 -> 6, g22 6 -> 7, g25 4 -> 5) and +0.9% / +1.8% units: the defect G17
  diagnosed; the amendment removes it.

* Gods d8 b0 replays: these are slower games of TPK, which goes to the USER as an adoption decision, so they are OWED (queued as `g19/p4`, chained after p3), not dropped. Only gods2hg gi9 and gi11 are done (both recover, T6).

### Codex continuation: viewer static audit (2026-12-28)
`audit_viewer_decisions.py --no-sweep` initially failed the self-guard on nine new Grozoth card params. The audit
manifest now maps Myojin's divinity spend to the existing `dragon` multi-pick (plus its board activation) and
Grozoth's `{4}` defender unlock to a main-phase board activation. The other seven params are classified as automatic
state or filters on already-surfaced choices: the divinity entry counter, indestructibility, Nullstone's mandatory
counter, Mana Reflection's replacement, exact-MV tutor filter, and Ancient Stirrings' colorless/optional dig details.
The static audit now exits 0, with the existing Apex Altisaur goldfish-inert target advisory. The seven inert
classifications received **USER Stage 6a sign-off on 2026-12-29** after the full per-card list was presented.
The user stressed that Nullstone Gargoyle also counters our own noncreature spells. Its mandatory own-spell
counter is implemented and tested (`test_grozoth_cards.cpp`: the first Sol Ring is countered, the second
Amulet resolves). The goldfish opponent casts no spells, so its intended disruptive use does not arise there.
The dynamic sweep and targeted board-activation repros are reported below.

The first dynamic sweep (`build/scratch/claude/grozoth/g19/viewer_audit.out`, seed 22001, 2 games,
targeted escalation 40 games/card) exited 1: Azusa's legend keep and Myojin's divinity spend surfaced, but
the targeted search cast Terastodon without seeing a separate `target` frame. This is a state-gated
expectation: the count K is offered in the cast menu; the victim board pick occurs only for K > 0
when more legal permanents remain than forced picks. K = 0 or exactly K legal permanents has no
target choice. `test/unit/test_terastodon_k.cpp`'s human victim tests exercise the chooser with a
mixed board and verify that every noncreature permanent is offered and the pick changes the result.
The audit's `STATE_GATED_TYPES` now records this exact condition and those tests; it does not treat
the missing short-sweep frame as an engine wiring failure. Re-run the dynamic sweep and a focused
protocol repro after p4 frees Grozoth's one-core lane before claiming viewer readiness.

The second dynamic audit (`build/scratch/claude/grozoth/g19/viewer_audit2.out`, 2026-12-28,
same seed 22001/two-game sweep and 40-game targeted escalation) exited **0: Stage 5h PASS**.
Azusa's `legend_keep` and Myojin's `dragon` prompts were verified by targeted play;
the Terastodon `target` expectation was the documented state-gated case. The focused
human-chooser fixture on the existing Release `mtg-test` binary passed **4/4 cases,
51/51 assertions** (`-tc='*Terastodon victims (human)*'`): its mixed-board test
offers every legal noncreature permanent and honors a non-default victim, while
the forced-pick test asks no question. This validates the conditional chooser
behind the viewer protocol; the targeted seed driver did not reach a positive-K
board, so that specific live JSON frame remains unobserved in this sweep.
Stage 6a sign-off and the cost gate were completed later on 2026-12-29; see the continuation below.

### Codex latest-origin verification (2026-12-29)
The rebased Release build on shared origin `65d037567f` passed the merged Panglacial,
Blood Sun, Karoo and Grozoth scenarios. Its dynamic viewer audit at
`build/scratch/codex/grozoth-rebase/viewer.out` exited 0: the five broad-sweep
decision types surfaced, Azusa's `legend_keep` and Myojin's `dragon` were
verified by targeted games, and the tested Terastodon `target` condition was
reported as state-gated. The audit concluded `All expected viewer decisions
surfaced. 5h PASS.` The later 2 GiB cache cost gate passed and the Stage 6a
classifications received user sign-off; suite admission still needs the
deck-scoped tier results and matching ground truth.

### Latest-origin wall-cost diagnosis: breakpoint plan-pool thrash (2026-12-29)

Exact shipped-play seed 2005, game index 3 (depth 5, budget 20), wins on turn 4
with the same play digest and 55,920 units on the old G11 binary and rebased
Release binary. Yet the rebased default-pool replay took 238–271 seconds versus
30 seconds on G11. `MTG_TURN_CENSUS` pins the unmetered work: on turn 3, G11
enumerated 418,894 odometer positions and 213,403 plans; the rebased build
enumerated 23,319,512 and 12,877,700. Breakpoint enumeration cache hits/misses
changed from 57,914/2,493 to 16,615/43,792. Scored walk entries and game units
hardly moved, so this was repeated derivation rather than better search.

The same rebased binary with `MTG_PLAN_CACHE_KB=1048576` (1 GiB global pool)
restored turn-3 hits/misses to 57,948/2,459 and odometer positions to 408,404.
The instrumented game took 20,444 ms, still with the same win, digest, and
55,920 units. `MTG_PLAN_POOL_STATS=1` measured a 1,048,422 KB high-water mark,
one refused store, zero residual bytes, and all resident bytes in breakpoint
continuation lists. The default one-worker pool is 100 MB; this game needs far
more residency to avoid wall-clock recomputation. Turning off the separate
`MTG_ODO_PAYER_SUPPLY` correctness flag only reduced the default-pool replay to
200,653 ms, confirming it is not the primary bottleneck and is not a shipping
lever. The full 20+20 paired Hinata cost probe with a 1 GiB pool is underway at
`build/scratch/codex/grozoth-rebase/cost20_cache1g.*`; no gate result or shipped
memory policy has been accepted yet. The larger pool needs memory validation
across the suite and viewer before adoption.

#### Is a 2 GiB pool a further wall fix?

An exact two-game screen on the rebased binary, same Grozoth profile and
shipped d5 b20 settings, compared the full-probe 1 GiB arm against a 2 GiB
global pool (`build/scratch/codex/grozoth-rebase/cache2g_g07_g09.*`). Both
games kept their win turn, play digest, and metered units byte-identical:

| game | real wall at 1 GiB | real wall at 2 GiB | units |
|---|---:|---:|---:|
| g07 | 142,962 ms | 142,172 ms | 104,896 |
| g09 | 70,659 ms | 64,506 ms | 104,219 |

The 2 GiB pool does not explain g07's high wall per unit and improves g09 only
modestly. Keep the 1 GiB full paired probe as the current diagnostic; do not
raise a shipped default to 2 GiB on this evidence. The full probe's engine
was paused during this screen and resumed afterward, with no overlapping
active Grozoth engines or OOM event. If the full 1 GiB gate fails, profile
g07 and other high wall-per-unit games for a non-cache bottleneck.

### Complete latest-origin 2 GiB cache cost gate (2026-12-29)

The completed one-worker 1 GiB 20+20 paired probe failed the exact wall gate:
Grozoth 81,172.2 vs Hinata 78,854.9 real ms/game, **1.029x**. The same
latest-origin Release binary, deck/profile, shipped d5 b20, seeds and 20+20
manifest was rerun with a 2 GiB shared plan cache (`MTG_PLAN_CACHE_KB=2097152`,
`MTG_RSS_CAP_GB=4`, `MTG_PGO=0`), output
`build/scratch/codex/grozoth-rebase/cost20_cache2g.{out,err,DONE}`. All 40 jobs
finished, `rc=0`, with no OOM. `scripts/suite_gate.py --cost --probe` returned
**PASS**: Grozoth **35,499.1** vs Hinata **68,353.4** real ms/game, **0.519x**
against the 0.65x limit. Real units/game were 50,962 vs 240,517 (0.212x).
Mulligan-bottom trials were excluded by the gate. The expensive g17 stayed
T4 with the same digest and 38,351 units at 2 GiB, taking 256,410 ms wall;
at 1 GiB it took 1,151,504 ms. This is cache residency, not a play-setting
reduction.

The current primary viewer process has 24 CPUs in its affinity mask, so the
engine's existing `workers × 100 MB` default gives its shared plan cache about
2.4 GiB, above this measured 2 GiB condition. A one-worker suite batch would
derive only 100 MB unless its runner explicitly gives it the same 2 GiB pool;
the suite and viewer execution paths still need validation before admission.

### User strategy clarification for Tooth and Nail (2026-12-29)

Actual players commonly use Grozoth to find Myojin of Life's Web, then cast
Myojin from hand and use its divinity ability to deploy the searched creatures
and constrain an active opponent. This 20-life goldfish has no relevant opponent
actions, so compare lines by the resulting win turn. With
entwine and a next-turn attack available, Void Winnower (11 power) plus Apex
Altisaur (10 power) supplies 21 power. Putting Myojin directly with Tooth and
Nail does **not** give it a divinity counter: the counter requires a cast from
hand. Grozoth entering can fetch Myojin to hand for that later cast.

The USER also considers put-from-hand alone useful when it sets up a win; the
search-only mode is generally poor unless a second Tooth and Nail can follow
and needs threats in hand. Preserve those legal modes in the search and viewer.
The current autonomous variant score gives one card-value unit per library
find and scores each put creature by `EvalCard`, which is primarily projected
combat power; entwined find-and-put receives both contributions. Thus it tends
to rank a high-power entwined pair first, but there is no explicit
Grozoth/Myojin strategic prior. Audit actual play traces for any inferior
choice before changing the ordering, then measure any proposed heuristic on
paired seeds. Do not add an unsound mode prune from this preference.

The Codex-play sweep found a viewer text error in Ancient Stirrings' `dig`
prompt: it said the pick was mandatory and `-1` selected the AI's choice.
`ResolveLookTakeN` already implements the optional choice correctly: `-1`
clears the pick. `src/main.cpp` now gives the optional `take up to 1` prompt
its own note before the mandatory multi-pick case. Rebuild the viewer binary
and replay that prompt to verify the displayed text before landing.

The first two manual play seeds give a concrete exception to the search-only
Tooth preference: on seed 93401, a turn-3 search-only Tooth found Void
Winnower and Terastodon, then the player cast Myojin from hand and spent its
divinity counter to put those creatures and Grozoth from hand. Grozoth's ETB
searched its mana-value-9 cards and the attack won on turn 5. This is a useful
search-only setup even without a second Tooth. The autonomous same-seed run
also won on turn 5. On seed 93404, the manual Tooth line put Apex Altisaur and
Void Winnower from hand on turn 8 but had not won by the eight-turn cap; the
autonomous same-seed run won on turn 7. These traces establish that both
styles remain playable. They do not justify a Grozoth/Myojin priority in the
passive-opponent evaluator.

Initial suite smoke sizing was too large for this pre-keep-table deck: the five
play-depth games took 1,052,606 ms on one worker, and the first two d3 games
took 63,829 and 188,943 ms. A separate d0 ten-game probe took only 80 ms.
The staged ENTRY rows now use smoke d0 1000/d3 2/d5 5/2HG d3 2;
regression d0 1000/d3 3/d5 5 on each of two seeds; overnight d0 4x2000,
d3 5, d5 4x15. The slow d5 game index 4 remains in smoke for future coverage.
The first smoke was stopped after timing the d3 row; the resized deck-scoped
smoke rerun completed after a UI reload interrupted its d0 row. The resumed
batch preserved the d5×5 (avg5.4, digest `56554e684eab94ef`), d3×2
(avg5.5, `0f01c70c8741a085`), and 2HG d3×2 (avg5.5,
`af7952e36d589ab6`) results, and finished d0×1000 (avg7.448,
`4ed835ade6069fef`). All 860 source scenarios passed; the tier reported
four NEW ground-truth keys and no changed-game baseline. The complete d5
per-game `.wins` is byte-identical to the saved pre-reload run (SHA256
`1025e53baeb6e59ee67c040c9129b6964ceeb27df7599143076ff0fc01a7491d`).
The d5 row alone took 964,280ms and exceeds the suite's 15-minute smoke
case target. The staged matrix now splits the same five games into seed1001
indices0–2 and seed1004 indices3–4 using the harness's explicit `game_index`
field. A fresh split smoke is running; compare its concatenated per-game
results byte-for-byte to the saved five-game log before accepting scoped GT.

During the resized smoke's slow d5 game index 4, a 12-second user-CPU `perf`
sample (`build/scratch/codex/grozoth-rebase/smoke_live_perf.data`, 581 samples,
none lost) showed time spread through plan enumeration and allocation:
`operator new` 9.12%, hashing 6.54%, the enumeration lambda 4.99%, plan moves
4.82%, `memcmp` 4.30%, `memmove` 3.96%, and subdecision-axis construction
3.61% exclusive. The 2 GiB plan pool was nearly full and RSS remained below
the 4 GiB cap, with no cgroup OOM event. This short sample suggests broad
enumeration cost rather than one isolated helper; it does not establish a
safe optimization or replace the completed-game timing.

### Split smoke accepted (2026-12-29)

The fresh split run completed `rc=0`: 1,009 deck games, all 860 scenarios
passing, five NEW keys (four Grozoth, one 2HG), and no existing changed-game
baseline. The seed-1001 three-game and seed-1004 two-game depth-five `.wins`
concatenate byte-for-byte to the original unsplit five-game result (SHA256
`1025e53baeb6e59ee67c040c9129b6964ceeb27df7599143076ff0fc01a7491d`).
The two split cases retain game indices 0..4 and each completed under nine
minutes of its own game wall time. After reviewing the audit, the deck-scoped
smoke acceptance created exactly these five GT keys and per-game logs, plus
five `job_cost.tsv` entries; it did not alter another deck's GT. The current
source `mtg` and six-source regression-unit build is in progress separately.
Next run the deck-scoped resumable regression tier, then overnight; audit and
accept each before landing.

### Final Codex-play correctness sweep (2026-12-29)

The same-type Codex-play sweep completed 15 distinct manual seeds with no
unresolved illegal action, state-transition contradiction, or missing viewer
decision. Fourteen d5 b20 same-seed autonomous baselines completed: **seven
equal, seven autonomous earlier, zero manual earlier**. One autonomous baseline
(seed 93419) was censored at the agreed 30-minute runtime cap, so it has no
quality comparison; its manual turn-five game remains correctness coverage.
The final seed 93414 was unwon by turn eight in both manual and autonomous
play. Grozoth ETB/transmute choices, all three Tooth and Nail modes,
Myojin's cast-from-hand divinity, Ancient Stirrings's optional decline, and
the other deck-specific viewer prompts were exercised. A replay against the
rebuilt current-source `mtg` confirmed that Ancient Stirrings now displays
`or -1 to take nothing` and choosing -1 advances correctly. Exact per-seed
choices, comparisons, and artifacts are in `docs/design/grozoth-codex-play-handoff.md`.
No further source fix follows from this sweep; regression, overnight, and
primary-viewer landing gates remain in progress.

### Deck-scoped regression accepted (2026-12-29)

The current-source deck-scoped regression finished `rc=0`: 1,013 games,
all scenario and strict viewer checks passed, four new Grozoth GT keys,
and no changed existing baseline. The new searched rows are d3 seed2002
3 games (avg5.0), d5 seed2002 5 games (avg4.6), and d5 seed3003 5 games
(avg5.8); d0 seed2002 is 1,000 games (avg7.412). One d5 seed3003 game,
index2/seed3005, was unwon by the eight-turn goldfish cap. An exact d8/b0
replay also remained unwon (`-1`); the batch `avg=9` for this one game is
the harness's unwon penalty, not a turn-nine victory. This is a new result,
not a regression against an existing GT game. The 15-seed Codex-play sweep
also had one game unwon by turn eight in both manual and autonomous play.
A full current-binary trace of seed3005 is running to check the line for a
specific fixable choice; it is an additional quality audit.

That full trace finished `rc=0` and reproduced the regression game's exact
`2 -1 5f21c89f68e092b4` per-game result. The mulligan rejected a seven-card
hand with no lands, then a six-card hand with one Forest, four bounce lands,
and two nine-drops. It kept five cards containing Amulet of Vigor, Selesnya
Sanctuary, Simic Growth Chamber, Trinket Mage, and Mana Reflection after
bottoming Terastodon and Nullstone Gargoyle. With only bounce lands in hand,
the first land that could develop the board was a turn-six Gemstone Mine.
Turn seven added Azusa and Trinket Mage; turn eight attacked for three and
left the opponent at 17 life. The traced game spent about 1,054,424 of its
1,219,117 ms in mulligan bottoming. This is a poor opening/keep outcome in
the deck's current pre-keep-table profile; the trace shows no missing legal
play or card-resolution fault. Mulligan-profile generation is a separate
late stage and is not required to make the verified deck viewer-runnable.

After inspecting the new keys and confirming zero existing changed-game
baseline, `--regression --deck=grozoth,grozoth2hg --accept` promoted exactly
four GT keys/per-game logs plus four `job_cost.tsv` rows. The post-accept
`test/check_gt_logs.py` reports 1,957 consistent logs, zero stale or missing.
The deck-scoped overnight tier and its audit remain before landing.

### Final integrated-source regression digest audit (2026-12-29)

The later integrated source `c065545f1f` completed the scoped regression
game batch, 915/915 selected scenarios, and strict 1,163-reference replay
(471 ok, 691 repaired, 1 beaten, zero drift/divergence/gap); require-beat
passed 2/2. Relative to the previously accepted Grozoth GT, searched d3/d5
seed2002 results are exact. D5 seed3003 has one T5→T4 improvement (gi1) and
one same-score changed digest (gi2, still unwon by turn eight); d0 seed2002
has eleven earlier wins, zero later wins, and five same-turn digest changes.
The old and new searched gi2 traces are both legal and remain unwon. They
have the same opening hand, mulligan decisions and draws through turn seven.
The old line fetched Amulet of Vigor with Trinket Mage and deployed Azusa on
turn seven; the new line fetched Sol Ring, deployed Azusa on turn eight and
developed its mana differently. Neither reached a turn-eight win, and no
missing choice or state-transition error appears in the compared actions.
The exact new trace is
`build/scratch/codex/integration-20261229/final_groz_seed3005_gi2_trace-log/`;
the old accepted trace is
`build/scratch/codex/grozoth-rebase/loss_trace_s3003_g2-traces/grozoth_regression_s3003_g2_d5_trace_gi2.json`.
For a direct single-game CLI replay the seed is 3005 (batch seed3003 plus
index2) with `--game-index 2`; an initial seed3003/index2 trace is irrelevant
and was discarded. This completes the searched same-score digest audit.
After that audit, `--regression --deck=grozoth,grozoth2hg --accept` promoted
exactly the two changed Grozoth GT fingerprints/per-game logs (d0 seed2002
and d5 seed3003), refreshed the four scoped job-cost rows, and left the two
searched seed2002 rows unchanged. The GT header updated to the audited
source commit; `test/check_gt_logs.py` reports 1,957 consistent logs, zero
stale/missing. The final integrated-source overnight tier remains active;
audit its per-game changes before accepting its GT.

### Final integrated-source overnight accepted (2026-12-30)

The scoped overnight run completed all nine Grozoth jobs (8,065 games) with
915/915 selected scenarios passing. All nine keys were new, so there were
no existing overnight per-game baselines to move or explain. Every `.wins`
file contains the expected unique game indices; the searched d3 row has
five games, and the four d5 rows have 15 each. The overnight comparison
reported zero failures and nine new keys. The combined wrapper's `rc=1`
reflects its earlier regression comparison against the old GT before the
two audited regression keys were accepted; its regression fingerprints now
match the accepted GT exactly. The overnight stage itself ended `rc=0`.

After that review, scoped `--overnight --deck=grozoth,grozoth2hg --accept`
recorded precisely nine new fingerprints, nine per-game logs, and nine
job-cost rows. The global `test/check_gt_logs.py` check reports **1,966
consistent, zero stale, zero missing**. This completes Grozoth's exact
tiers; source, viewer, and cost checks remain as recorded above.

### Landing quality correction (2026-12-30)

The combined full-smoke attempt on landing source `3f319b19ce` stopped after
16/349 rows because `gods2hg_smoke_d5_s1001` game index 2 changed from a
turn-six win to unwon. This is the exact Gods 2HG smoke case reported in G19's
held-out `MTG_TRUNC_PASS_KEEP` census: enabling the cut-pass override changed
turn six to no win. A current-binary single-game replay with
`MTG_TRUNC_PASS_KEEP=0` restores the accepted turn-six line and result; a replay
with both it and `MTG_NOWIN_LINE` off is identical. The unmodified current
binary still loses deterministically, while the earlier c8468a2dad source wins.
The exact pre-upstream integration source at 1b4b00f278 also loses both Gods
2HG cases (indices 2 and 3) under its defaults; this is a pre-rebase local
experiment regression, not a change introduced by the upstream integration.
The G19 held-out table also records large losses on Gods and Keep Mana, so the
experimental `MTG_TRUNC_PASS_KEEP` default is now OFF; `=1` remains available
for investigation. Exact outputs are
`build/scratch/codex/final-landing/{gods_tpkoff_probe,gods_flags_probe}.out`.
Full smoke and the final Grozoth cost gate remain to be rerun on the corrected
default source before landing.

The corrected Release binary's paired 20 Grozoth +20 Hinata cost run completed
in `build/scratch/codex/final-landing/quality_defaults_cost40.out` with
`rc=0`. All 40 games preserved the previous final-cost **win turn and play
digest**; only five work-unit rows changed. `suite_gate.py --cost` reports
Grozoth **19,940.0** versus Hinata **60,519.2** real play ms/game, **0.329x**
against the 0.65x bar (CPU 0.331x; work units 0.226x). Mulligan-bottom time
is excluded on both sides. Both decks' real-play wall/CPU ratios were 1.01,
so the overlapping full-smoke run on disjoint cores did not visibly deschedule
the paired workers. This is a PASS on the corrected default source. Full
smoke remains in progress at this checkpoint.

The final rebased source includes the conservative multi-land composite guard
for large Maze states. Its fresh paired 20+20 Grozoth/Hinata probe completed
with **40/40 identical win-turn and play-digest rows and 40/40 identical work
units** relative to the corrected-default probe above. The exact-source
`suite_gate.py --cost` check passed at **0.358x** Hinata real wall time
(43,547.4 versus 121,559.6 ms/game; CPU 0.339x, units 0.226x). That run had
wall/CPU ratios of 1.82/1.75 because one cost worker initially shared a
physical core with the unit build; its affinity was corrected midrun. The
quiet-host 0.329x measurement above remains the cleaner wall estimate, and
the identical work units show that the multi-land guard did not alter these
40 games' search work. The fresh full smoke and full unit check are still in
progress before landing.

The latest-origin Release binary's dynamic viewer audit finished at 21:21 UTC
and reported **“All expected viewer decisions surfaced. 5h PASS”** for
Grozoth. All four Grozoth smoke rows on this rebased source have completed
with per-game `.wins` identical to committed ground truth. The wider fleet
smoke and full unit check remain in progress before landing.
