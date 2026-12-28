# DRAFT cleanup-discard bucket policy: Coin Flip

**Status: DRAFT, 2026-12-28. USER review pending. Discard buckets are USER-owned; every rule here needs the USER's
review.** Nothing is built. No engine run was made for this draft (the box's engine slot was taken). The evidence is
the deck ledger (`docs/design/analysis-Coin Flip.md`), the provider source (`CoinFlipProvider` in
`src/ai/DecisionProviders.{h,cpp}`), the baseline profile's `card_scores`, the 2026-12-10 discard-analysis outputs, and
the USER's own mulligan bottoms in `references/Coin_Flip/` (10 games, 8 with a bottom, 12 picks). The worked examples
and the reference table were computed with a scratch Python port of both rankings (not engine code).

Why: USER 2026-12-27/28, every deck gets an AI-drafted discard-bucket policy for USER review, and discard heuristics
are BUCKETS, never a full order. On this deck the USER asked: *"Why not just define a good bucketed discard
heuristic?"* Coin Flip already has `MTG_COIN_SMART_DISCARD` (`CoinFlipProvider::CoinCleanupRanking`, DEFAULT ON since
2026-12-10, USER: *"It is fine to just turn on without blind search."*). It is a role-aware numeric ranking. Most of its
structure came from the USER's own 2026-12-10 rulings, and this draft keeps all of them. It restates the ranking as
buckets and a ladder, and fixes the defects listed below. Once approved, the same buckets drive bucket bottoming
(`docs/design/bucket-bottoming-test-lever.md`): bottoming N cards = discarding down to 7-N on an empty pre-game board.

Doctrine (analyze-deck 5i; the format of `discard-bucket-drafts-costly-suite.md`):
* The keep set is built quota-first.
* Quotas for permanents are netted against our board.
* For a combo deck, the per-piece roles take the place of the threat catch-all.
* Enablers sit behind the pieces.
* The overflow is shed from the bottom of the ladder.
* Inside a bucket, cards tie by the engine's existing order unless the bucket names a preference.

Every rule reads visible information only: our hand, board and graveyard, and the opponent's public board and life. No
rule reads library order, coin-flip outcome sequences, Gamble's random-discard seed, or the opponent's spawn schedule
(USER: no gates on hidden opponent information).

Terms:
* **Ours** = on our battlefield. A phased-out Frenetic Efreet counts as ours: it phases back in at our next untap. The
  engine keeps phased-out Efreets in `GameState::phased_out_permanents`, not in `battlefield`.
* **Pre-game** = the bottoming state: empty battlefields, turn 1, no land played.
* The **ladder** lists slots from most protected to least. A discard or a bottom sheds from the BOTTOM up.

---

## List and how the deck wins

List (60): 4 Tavern Scoundrel, 4 Frenetic Efreet, 4 Braingeyser, 4 Muddle the Mixture, 2 Imperial Recruiter,
2 Gamble, 4 Krark's Thumb, 4 Stitch in Time, 4 Fiery Gambit, 3 Chance Encounter, 1 Krark, the Thumbless, 1 Yusri,
Fortune's Flame, 7 Mountain, 3 Island, 4 Sulfur Falls, 4 Steam Vents, 2 Shivan Reef, 1 Cascade Bluffs,
2 Forbidden Orchard (23 lands).

Card facts that the rules below depend on (from `cards.json` parameters and oracle text):
* **Main line.** Tavern Scoundrel (`coin_win_treasure: 2`) and Frenetic Efreet (`frenetic_coin_ability`) on our
  battlefield. Efreet's `{0}` activations are stacked, and every won flip makes two Treasures. That is unbounded mana.
  Braingeyser (`{X}{U}{U}`, `draw_target_player`) then targets the opponent for their whole library. Efreet's ability
  has no tap symbol, so it works the turn Efreet enters. Once the activations are on the stack, the sacrifice on a lost
  flip does not matter (USER: *"for Frenetic Efreet the sacrifice doesn't reallly matter"*).
* **Backup line.** Chance Encounter (`{2}{R}{R}`, `upkeep_win_luck: 10`) plus Efreet: ten won flips, then the game is
  won at the next upkeep.
* **Tutors and what each can reach:**
  * Muddle the Mixture: transmute `{1}{U}{U}` for a mana-value-2 card. That is Braingeyser (X = 0 in the library),
    Tavern, Krark or Thumb, never Efreet.
  * Imperial Recruiter: `tutor_max_power: 2` reaches Tavern, Efreet, Krark, Yusri or another Recruiter.
  * Gamble: `tutor_to_hand` for any card, then `discard_random_after_tutor`.
* **Flip support.**
  * Krark's Thumb is legendary (`coin_flip_double`). It matters for single or few flips: Stitch in Time's one flip,
    Fiery Gambit's three, Yusri's five, and Krark's triggers. It does nothing for the Efreet stack, which can always
    stack more activations. `CoinFlipProvider::ComboCardValue` already values a Thumb with none of those partners at 0.
  * Fiery Gambit needs a creature target when cast. The engine lets it target our own creature
    (`FindSurvivingOwnCreature`). Forbidden Orchard makes an opponent Spirit on every committed tap, so a tap made
    before the cast creates a target.
* **Mana.** Braingeyser and Muddle need UU, Chance needs RR, and every other spell needs one of U or R. The lands:
  * 7 Mountain (R) and 3 Island (U).
  * Steam Vents, Shivan Reef and Sulfur Falls give U or R. Sulfur Falls enters tapped without an Island or Mountain.
  * Forbidden Orchard gives any colour.
  * Cascade Bluffs gives `{C}`, or filters if it is fed {U} or {R}, so on its own it is colourless.

## Classification: how much discarding matters here

Discarding matters **moderately to highly, mostly through the search.** This deck really does shed, unlike
Firebreathing or Green Stompy.
* **Real cleanup sheds are common but outcome-neutral in the labelled evidence.**
  * The 400-game d3 evidence pass (2026-12-10, `build/scratch/claude-coin/discard2.log`) recorded **384 real cleanup
    decisions, about 0.96 per game**: 294 at a hand of 9+ and 90 at 8. Its status quo was the generic max-MV rule,
    because the smart discard was still default OFF.
  * The labeller found every one **multi-optimal** (rate 1.0), with status-quo regret 0. Verdict: STATUS_QUO_OK.
  * Large hands come from self-cast Braingeyser, Fiery Gambit's draw-nine and Yusri's draws. The USER's 2026-12-10
    Braingeyser menu draws the maximum whenever the kill is not affordable (*"When we are low on mana just draw the
    maximum"*), so the shipped menu (`MTG_COIN_GEYSER_MENU`, default ON) makes big hands more frequent than in that
    evidence run.
  * An earlier 10-game probe (`discard_t.json`) is the warning sign. When the labeller offered **Braingeyser**, shedding
    it was never optimal (14 offers, mean regret **1.29 turns**). Frenetic Efreet: 10 offers, regret 0.40. These are
    the cards the policy must protect.
* **Rollout and search sheds matter most.** On the cost gate's 165 games, the smart discard alone cut units from
  84.61M to 68.65M (**0.81x**). Average win turn moved on three of the four rows: d5 s3003 4.500 -> 4.417, d5 s2002
  4.100 -> 4.067 and 2HG 4.133 -> 4.100, with d3 level. With the Braingeyser menu the cut was 0.64x and all four rows
  were faster. The ranking therefore decides what the search believes after every big draw, so it has to be high
  quality. The USER on calibration: *"Only actual discards or other heuristics that hook into this policy need it to be
  very high quality."* This deck has both.
* **Bottoming is the largest single cost.** Mulligan-trial (probe) games were:
  * 58% of units in the 2026-12-10 d5 b20 census (20 games);
  * 51% of units in the gate rows;
  * 72% of wall in the 2026-12-09 census.

  Coin Flip has no mulligan profile, and none can start until every outstanding deck has landed (USER 2026-12-27). So
  bucket bottoming is this deck's near-term CPU saving. If its effect matches Cantrips (bottoming ms 0), it would
  remove roughly half to three quarters of the cost. That is a projection, not a measurement.
* **No other ranking reads this policy.** Gamble's random discard, Fiery's stop count, Efreet's stack size and the
  tutor targets are separate provider hooks.
* **Clairvoyant labels cannot judge this policy.** In every one of the USER's 12 bottom picks, the viewer marked
  *every* hand card `win_optimal`, meaning no single bottom changed the clairvoyant earliest win. The shed labeller
  found the same (multi-optimal 1.0). This policy must be judged blind or confounded, as in the bucket-bottoming
  design.

## What the current ranking gets right, and what it gets wrong

**Right** (keep all of it; much of it is USER rulings from 2026-12-10):
* The roles: the kill, Tavern and Efreet. Each is filled by the piece itself, or by one tutor that can fetch it.
* Gamble ranks below the specific tutors but fills any remaining gap (*"Gamble should be prioritized below other tutors
  because of the random effect, but should fill in any remaining gaps."*).
* Stitch in Time ranks below the third land and the combo (*"these go below hitting 3 mana and the combo"*).
* Chance Encounter is a backup kept at 4 mana while Tavern or Braingeyser is missing.
* Fiery Gambit ranks below the first Thumb (*"you almost require thumb to succeed on all 3 flips"*).
* Extra Efreets are surplus.
* It reproduces **7 of the USER's 8 bottom decisions** (table below). It is cheap and prefix-stable.

**Wrong:**
1. **It ignores colour.** The land quota slots go to the first lands in HAND ORDER, so it can shed the only blue source
   while holding Braingeyser and Muddle (example 1).
2. **Thumb is promoted by any opponent creature, even with no Fiery Gambit in hand.** The code tests
   `stitch_hand || opp_creature` where its own comment says "beside a live Fiery Gambit". Every Orchard tap gives the
   opponent a Spirit, so this fires often in real play.
3. **A Thumb with no partner ranks 550.** That is above Krark, Yusri, the spare tutors and a second Tavern, although
   `ComboCardValue` values it at 0. The USER's s1 bottom shed exactly this Thumb, keeping a second Chance Encounter.
   That is the one reference the current ranking misses.
4. **A phased-out Efreet is not seen.** `efreet_bf` scans `battlefield` only. After an Efreet stack that phased it out,
   a second Efreet in hand is protected as a core piece (940) instead of surplus.
5. **A hand Tavern ranks 500 while a Tavern is ours.** A second Tavern doubles the Treasures, but the Efreet stack is
   unbounded anyway, so in goldfish the second copy is surplus.
6. **Fiery's liveness reads only opponent creatures**, and every Fiery copy is live at once. It misses the targets we
   can make or already have: an Orchard tap, or an expendable creature of ours.
7. **It classifies by card name, not by params.** That is fine for one list, but it is the wrong shape for a policy.

The brief's summary of the ranking (one Braingeyser 950; Tavern / Efreet 900; tutor 850; lands 800; Gamble 700;
backup Efreet 650; ...) is the ledger's FIRST 2026-12-10 version. The same session revised it to the code below
(USER: *"extra Efreets are surplus"*), so "backup Efreet 650" no longer exists. The mapping table maps from the code.

## Evidence: the USER's own bottoms (`references/Coin_Flip`)

"Engine hint" is the viewer's per-step `ai_choice`. Bottoming is judged as a SET (the order of the picks does not
matter).

| ref | hand before the bottom | USER bottomed | current ranking | draft ladder | engine hint per step |
|---|---|---|---|---|---|
| s10 gi9 | Gamble, Mountain, Braingeyser, Mountain, Muddle, Efreet, Sulfur Falls | Gamble, Mountain | same | same | Mountain, Mountain |
| s1 gi0 | Thumb, Gamble, Chance, Chance, Sulfur Falls, Efreet, Island | Thumb | **Chance #2** | same as USER | Chance |
| s2 gi1 | Tavern, Braingeyser, Stitch, Fiery, Cascade Bluffs, Fiery, Sulfur Falls | Fiery, Fiery, Stitch | same | same | Stitch x3 |
| s3 gi2 | Braingeyser, Chance, Orchard, Shivan Reef, Braingeyser, Sulfur Falls, Tavern | Chance | same | same | Orchard |
| s4 gi3 | Thumb, Thumb, Stitch, Sulfur Falls, Steam Vents, Gamble, Tavern | Thumb (the duplicate) | same | same | Stitch |
| s6 gi5 | Island, Island, Muddle, Muddle, Orchard, Tavern, Recruiter | Muddle | same | same | Island |
| s7 gi6 | Tavern, Stitch, Braingeyser, Muddle, Sulfur Falls, Mountain, Fiery | Muddle, Fiery | same set | same set | Stitch, Stitch |
| s8 gi7 | Thumb, Efreet, Mountain, Mountain, Thumb, Island, Chance | Thumb (the duplicate) | same | same | Island |

* The draft reproduces all 8. The current ranking reproduces 7.
* The engine hint matches the USER on 1 of 12 picks. It keeps bottoming Stitch in Time or a land.

**The USER's keep/mulligan pattern**, recorded for a future bucket keep rule (not part of this policy):
* Every 7 with one land, or with five or six lands, was mulliganed.
* Every 7 with no **Efreet route** (Efreet or Recruiter) was mulliganed, even with Gamble or Muddle (s1, s6, s7 and
  s10's 6-card hand).
* A 6 without an Efreet route was kept (s3), and so was a 4 (s2).
* Both kept 7s had a route: s5 with Recruiter, s9 with two Efreets and a Chance Encounter.

## Buckets and quotas (keep set, built in this order)

1. **DEAD (no slot).**
   * A Krark's Thumb while one is ours, and a second Thumb in hand (legendary). One Thumb in hand is kept.
   * A Chance Encounter while one is ours. Its counters do not stack toward a faster win.
2. **MANA, colour first.** Lands, netted against our lands on the battlefield:
   * Lands 1-2 are always kept.
   * Land 3 completes three lands, board plus hand.
   * Land 4 is kept only while the BACKUP bucket keeps a Chance Encounter.
   * Land 5 is "one more drop" while board plus kept lands is under 7 (a bigger Braingeyser).
   * **Colour rule** (new): fill the land slots first with lands that cover an unmet colour need, counting colours
     already on the board.
     * Blue: 2 blue sources while a UU card (Braingeyser, Muddle) is held; otherwise 1 while any blue card is held.
     * Red: 2 red sources while Chance Encounter is the kept backup; otherwise 1 while any red card is held.
     * Duals count for both colours, Orchard counts as any colour, and Cascade Bluffs counts as neither.
   * Then by preference, best first: Steam Vents, Shivan Reef, Forbidden Orchard, Sulfur Falls, Island / Mountain,
     Cascade Bluffs.
   * Surplus lands shed in reverse: Bluffs first, then a basic that adds no needed colour, duals last.
   * Treasures do not count toward the land quota: they are one-shot.
3. **KILL:** Braingeyser 1.
4. **ENGINE:** Tavern Scoundrel 1 unless one is ours, and Frenetic Efreet 1 unless one is ours. A phased-out Efreet is
   ours.
5. **ROLE TUTORS** (USER 2026-12-10). One tutor per role that is still open, the most constrained role first:
   * Efreet: Imperial Recruiter only.
   * The kill: Muddle only.
   * Tavern: Muddle or Recruiter.

   Then **Gamble** fills any role still open, ranked below the specific tutors.
6. **BACKUP:** Chance Encounter 1, while none is ours AND (Braingeyser is not in hand, OR Tavern is neither ours nor in
   hand). This is the code's current test (see question CF-5). It brings Land 4 (bucket 2).
7. **FLIP SUPPORT**, best first:
   1. Stitch in Time 1.
   2. Krark's Thumb 1 with a **strong partner**: Stitch kept, or a live Fiery kept.
   3. Fiery Gambit 1, **live**. A target exists or can be made: an opponent creature, a Forbidden Orchard ours or in
      hand, or an expendable creature of ours (Imperial Recruiter, Krark, Yusri; not Tavern or Efreet).
   4. Krark's Thumb 1 with only a **weak partner**: Krark or Yusri (ours or in hand), or a Fiery that is not live.
8. **DIG:** Braingeyser 2. Once the first Braingeyser is spent drawing for ourselves, the second is the kill. It ties
   with Land 5.
9. **SUPPORT**, best first:
   1. Tavern 2, only while none is ours.
   2. A spare specific tutor.
   3. A spare Gamble.
   4. Krark, the Thumbless.
   5. Yusri.
   6. A Fiery that is not live, or a second Fiery.
   7. A Chance Encounter with no backup job (both pieces present).
10. **SURPLUS**, best first:
    1. Stitch 2+.
    2. A spare Tavern (including a hand Tavern while one is ours).
    3. Efreet 2+.
    4. Braingeyser 3+.
    5. Surplus lands.
    6. A second Chance in hand.
    7. A Thumb with **no partner at all**.

No distance rule is needed. Every spell costs 2-4 except Braingeyser, and once Tavern and Efreet are ours, mana stops
mattering. The only mana-gated card is Chance Encounter, and its fourth land is an explicit slot.

## Ladder (most protected first)

1. Protected: staged and required pieces (the engine's own protection, as today).
2. Land 1 (colour first).
3. Land 2.
4. Kill: Braingeyser 1.
5. Engine: Tavern 1, Efreet 1 (each net of ours).
6. Role tutors: the specific tutor for each open role.
7. Gamble filling a role still open.
8. Land 3.
9. Backup: Chance Encounter 1.
10. Land 4 (only while slot 9 is kept).
11. Stitch in Time 1.
12. Krark's Thumb 1 with a strong partner.
13. Fiery Gambit 1, live.
14. Dig: Braingeyser 2, and Land 5 (tied).
15. Krark's Thumb 1 with a weak partner.
16. Tavern 2 (none ours).
17. Spare specific tutor (Muddle, Recruiter).
18. Spare Gamble.
19. Krark, the Thumbless.
20. Yusri, Fortune's Flame.
21. Fiery Gambit not live, and Fiery 2+.
22. Chance Encounter idle (both pieces present).
23. Surplus copies: Stitch 2+, then a spare Tavern, then Efreet 2+, then Braingeyser 3+.
24. Surplus lands (Bluffs first, then a basic adding no needed colour, duals last).
25. Chance Encounter 2 in hand.
26. Krark's Thumb with no partner.
27. DEAD.

**Shed order** = the ladder read from the bottom.

## State promotions (visible only)

All of these are already in the buckets as conditions. None reads hidden information.
* **Thumb follows its partner.** Thumb moves 26 -> 15 -> 12 as weak, then strong, partners appear in hand or are ours.
  It drops back when the partner is shed or cast.
* **Fiery goes live** (21 -> 13) when the opponent controls a creature, when we control or hold a Forbidden Orchard,
  or when we control an expendable creature.
* **Engine on board.** A Tavern or Efreet of ours fills its role, so a copy in hand falls to SURPLUS. A role tutor
  whose roles are all filled becomes a spare (slot 17).
* **Backup switches off** once Braingeyser is in hand and a Tavern is ours or in hand. Chance then falls to slot 22,
  and Land 4 becomes Land 5 or surplus.

**Prefix stability.** The ranking is **not prefix-stable**. A live Fiery (13) is Thumb's strong partner but ranks
BELOW Thumb (12), per the USER's ruling, so shedding the Fiery demotes the Thumb. The provider should declare
`CleanupDiscardShedStable() = false` and re-rank after each shed. The bottoming lever already re-asks after every
bottom. The current code is stable only because it never checks for Fiery in hand, which is defect 2.

## Pre-game (bottoming)

Each rule, checked against an empty board:
* **Inert:**
  * DEAD-by-ours (Thumb or Chance ours);
  * the phased-out Efreet;
  * "Tavern ours";
  * the expendable-creature and opponent-creature legs of Fiery's liveness.
* **Live, reading the hand alone:**
  * the land quota and the colour rule (board colours = none);
  * the roles and tutor fill;
  * the backup test;
  * the DEAD second Thumb in hand (this reproduces s4 and s8);
  * Thumb's partners;
  * Fiery's Orchard leg (an Orchard in hand makes Fiery live).
* **No opponent-board rule needs a guard.** With no Orchard in hand, a pre-game Fiery is "not live" (slot 21), which is
  its ordinary low rank, never DEAD. It does NOT read the opponent's spawn schedule. The USER bottomed Fiery in both
  no-Orchard hands that had one (s2, s7).
* Land 5's "< 7" test, and the colour rule's preference among lands, read the hand.

## Worked examples

Computed with the scratch port of both rankings. "Current" = `CoinCleanupRanking` as on origin today.

1. **Colour (defect 1).** T3 cleanup.
   * Board: Mountain, Mountain.
   * Hand (8): Braingeyser, Muddle, Tavern Scoundrel, Mountain, Mountain, Island, Stitch in Time, Krark.
   * Current sheds the **Island**. It is the third land by hand position, so it gets the surplus 100. That leaves no
     blue source for Braingeyser or Muddle.
   * Draft: the Island fills Land 3 on the blue need and a Mountain is surplus, so it sheds a **Mountain**.
2. **Thumb promoted by an opponent creature (defects 2 and 3).** T4 cleanup.
   * Board: Island, Steam Vents, Mountain, Forbidden Orchard, Tavern. The opponent has an Orchard Spirit.
   * Hand (9): Muddle, Krark's Thumb, Gamble, Yusri, Mountain, Recruiter, Recruiter, Chance Encounter, Island.
   * Roles: Muddle fills the kill and Recruiter fills Efreet. The backup Chance is kept, because Braingeyser is not in
     hand.
   * Current ranks the Thumb 790, its fourth-most-protected card, with no Fiery or Stitch in hand. It sheds Island,
     Yusri.
   * Draft: Thumb is slot 15 (only Yusri as a partner). It sheds **Mountain, Yusri**, and the next shed would be the
     Thumb, whose last partner has gone. Current's next sheds are Gamble, then the spare Recruiter.
3. **Phased-out Efreet (defect 4).** T5 cleanup after an Efreet stack built Chance Encounter counters.
   * Board: 4 lands, Tavern, Chance Encounter (ours), Efreet phased out.
   * Hand (9): Efreet, Chance, Thumb, Stitch, Recruiter, Mountain, Mountain, Yusri, Fiery. The opponent has no
     creature.
   * Both rankings shed Chance (DEAD; current 60) and then a Mountain.
   * The third shed differs: current protects the hand Efreet as core (940) and sheds Fiery. The draft sheds the
     **Efreet** (surplus).
4. **Pre-game Orchard makes Fiery live (defect 6).** Bottom 1.
   * Hand: Forbidden Orchard, Island, Mountain, Fiery Gambit, Braingeyser, Braingeyser, Gamble.
   * Current sheds Fiery (no opponent creature, 300).
   * Draft: Fiery is live through the Orchard (slot 13, above Dig), so it bottoms **Braingeyser #2**. This follows the
     USER's 12-10 placement of a live Fiery above the second Braingeyser; see question CF-3.
5. **Second Tavern while one is ours (defect 5).** T4 cleanup.
   * Board: Island, Mountain, Sulfur Falls, Tavern.
   * Hand (8): Tavern, Krark, Recruiter, Mountain, Braingeyser, Muddle, Gamble, Yusri.
   * Current keeps the hand Tavern (500) and sheds Yusri.
   * Draft sheds the **Tavern** (surplus).
6. **Bottom 2, agreement.**
   * Hand: Mountain, Island, Steam Vents, Krark's Thumb, Frenetic Efreet, Chance Encounter, Gamble.
   * Both bottom **Thumb, then Chance Encounter**. Gamble fills the kill role. The backup Chance (slot 9) ranks below
     Land 3 (slot 8), so it goes second.

## Mapping: current smart-discard priority -> draft slot

| current (code) | when | draft slot | change |
|---|---|---|---|
| staged 10000 | staged piece | 1 Protected | none |
| Braingeyser 960 | first in hand | 4 Kill | now below Lands 1-2 (only matters in keeps of 4 or fewer with three role cards; question CF-6) |
| Tavern / Efreet 940 | first in hand, none on `battlefield` | 5 Engine | a phased-out Efreet now counts as ours |
| specific tutor 920 | fills an open role | 6 Role tutor | none |
| Gamble 900 | fills a role still open | 7 | none |
| land 860 | lands to 3 (board + hand) | 2-3 Lands 1-2, 8 Land 3 | Lands 1-2 move above the pieces; slots go colour-first, not by hand position |
| Chance 840 | backup (Braingeyser or Tavern missing) | 9 Backup | none (question CF-5) |
| land 830 | 4th land for the backup | 10 Land 4 | colour-first (RR) |
| Stitch 810 / 800 | first; 810 with a Thumb | 11 | the 810/800 split never changed the order (nothing ranks between them), so it is dropped |
| Thumb 790 | first; Stitch in hand OR opponent creature | 12 strong partner | only with Stitch kept or a live Fiery kept; an opponent creature alone no longer promotes it |
| Fiery 780 | opponent controls a creature (every copy) | 13 live (first copy only) | live also via our Orchard (board or hand) or an expendable creature of ours; copies 2+ go to 21 |
| land 600 | one more drop (board + kept < 7) | 14 Dig / Land 5 | colour-first |
| Braingeyser 600 | second in hand | 14 Dig | none |
| Thumb 550 | first; no Stitch, no opponent creature | 15 weak partner, or 26 no partner | **demoted** when nothing uses it (USER s1) |
| Tavern 500 | first non-core in hand | 16 (none ours) or 23 | surplus while a Tavern is ours (question CF-4) |
| Muddle / Recruiter 450 | spare tutor | 17 | none |
| Gamble 420 | spare | 18 | none |
| Krark 400 | | 19 | none |
| Yusri 350 | | 20 | none |
| Fiery 300 | no opponent creature | 21 | none |
| Chance 250 | pieces present | 22 | none |
| Stitch 180 / Tavern 150 / Efreet 140 / Braingeyser 120 | further copies | 23 | none |
| land 100 | surplus | 24 | shed Bluffs first, then a basic adding no needed colour, duals last |
| Thumb 80 | while one is ours, or a 2nd in hand | 27 DEAD | none |
| Chance 60 | while one is ours, or a 2nd in hand | in hand: 25; with one ours: 27 DEAD | split |

## 1v1 differences (goldfish is the target; noted for feature/control-mode)

* **Removal** makes backup copies real. A second Tavern or Efreet moves from SURPLUS up to SUPPORT, and a spare Muddle
  becomes a real counterspell for the go-off turn (it counters instants and sorceries only).
* **Fiery Gambit** has natural targets, and its 3 damage is removal. Live becomes the common case.
* **Forbidden Orchard's Spirits** become real attackers and blockers for the opponent. Orchard falls to the bottom of
  the land preference, and making a Fiery target with it has a price.
* **Life** matters: Steam Vents, Shivan Reef and Yusri's lost flips. Prefer painless lands among equals.
* **The kill:** Braingeyser's X equals the opponent's library, which is larger early in a 1v1 game.

## Open questions for the USER (play intent only you can supply)

Each has the default this draft uses.
* **CF-1.** A Krark's Thumb with **no partner** (no Stitch, no Fiery, no Krark or Yusri): should it sit just above
  DEAD, below surplus lands and spare copies? That is the draft, and it reproduces your s1 bottom, which kept a second
  Chance over the Thumb. Or should it stay at its old support rank (550)? Default: the draft.
* **CF-2.** Thumb's partners: strong = Stitch, or a live Fiery; weak = Krark, Yusri, or a Fiery that is not live. Is
  Krark or Yusri a reason to keep a Thumb? Default: yes, as weak partners.
* **CF-3.** Fiery is **live** with an opponent creature, with a Forbidden Orchard of ours (board or hand), or with an
  expendable creature of ours (Recruiter, Krark, Yusri). And a live Fiery stays above the second Braingeyser (your
  12-10 placement; example 4 bottoms Braingeyser #2 over an Orchard-live Fiery). Default: both yes.
* **CF-4.** A Tavern in hand while one is ours: SURPLUS (draft) or support (current 500)? Default: surplus in goldfish,
  support in 1v1.
* **CF-5.** Chance Encounter's backup test treats a role as "missing" when the PIECE is not held, even if a specific
  tutor covers it (Muddle for Braingeyser). Your words were *"Chance Encounter can be kept if we are missing key pieces
  like Scoundrel or Braingeyser."* Does a tutor that covers the piece switch the backup off? Default: no, so the
  backup stays as the code has it.
* **CF-6.** Lands 1-2 above the combo pieces (draft, quota-first) or pieces above every land (current)? This only
  differs in a keep of 4 or fewer that holds three role cards. Default: the draft.
* **CF-7.** Flag and shipping. `MTG_COIN_BUCKET_DISCARD` default OFF until you approve this draft, then ON, replacing
  the smart discard (`=0` falls back to it). Bucket bottoming (`ShipsBucketBottoming`) stays a separate call after the
  four-arm measurement. Default: as stated.

Information, not a question: one engine observation outside this policy, unverified. When the opponent has no
creature, the engine picks Fiery Gambit's own-creature target with `FindSurvivingOwnCreature(state, me, 0)`, which
takes the highest-toughness creature of ours. In this deck that is Tavern Scoundrel (1/3) or Yusri (2/3), and both die
to the 3 damage after one won flip. The spent Imperial Recruiter would be the free target. This is worth a single-game
check before any Fiery-related A/B.

## Implementation notes (for after approval)

* A new flag `MTG_COIN_BUCKET_DISCARD` (a heurarm slot, so an A/B pools both arms in one batch):
  * Default OFF until the USER approves this draft.
  * When ON, `CoinBucketRanking` replaces `CoinCleanupRanking` in `CleanupDiscardShedOrder` and
    `CleanupDiscardCandidates`. The candidate fan stays the two most expendable distinct names.
  * `=0` falls back to the smart discard, and `MTG_COIN_SMART_DISCARD=0` still falls back to the generic base.
  * The order still goes through `CleanupDiscardRankingWithOrder`, so staged and required pieces stay protected.
* **Classify by params, not names:**
  * Engine pieces: `coin_win_treasure` + `tavern_flip_cost` (Tavern), `frenetic_coin_ability` (Efreet).
  * Kill: `draw_target_player` with an X cost (Braingeyser).
  * Tutors: `transmute_cost` (Muddle; it reaches cards whose MV equals its own), `tutor_to_hand` + `tutor_max_power`
    (Recruiter), `tutor_to_hand` + `discard_random_after_tutor` (Gamble).
  * Backup: `coin_win_luck` / `upkeep_win_luck` (Chance).
  * Flip support: `coin_flip_double` + Legendary (Thumb), `extra_turn_requires_coin_win` (Stitch), `fiery_gambit`,
    `krark_cast_flip`, `attack_coin_flips_max` (Yusri).
  * Lands: `taps_spawn_opp_token` (Orchard), `is_filter` (Bluffs), `produces` (colour coverage).
* "Ours" includes `s.phased_out_permanents` for Efreet.
* Declare `CleanupDiscardShedStable() = false`.
* Opt in with `HasCleanupDiscardPolicy(s) = <flag on>`. Then, after the measurement, ship it with
  `ShipsBucketBottoming(s) = <ship lever> && HasCleanupDiscardPolicy(s)`. That second step is the USER's call.
* **Validation, in order:**
  1. A unit test: the eight reference bottoms above, pre-game, N-step equals N sequential provider picks; plus the six
     worked examples.
  2. The `MTG_SHED_WORST` bound for the rollout cleanup.
  3. A gate-row A/B, bucket against smart discard, on the 165 gate games (units and average win turn). Use a blind or
     confounded arm, because clairvoyant labels tie (see Classification).
  4. The bucket-bottoming four-arm comparison (shipped, blind, bucket, confounded) in Standard and 2HG, sized to about
     0.05 turns. Only mulligan games are played.
* `MTG_COIN_SMART_DISCARD` stays in place as the control arm until the USER retires it.
