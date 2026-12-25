# Attack-tap: does the autonomous payer tap a would-be attacker for mana before combat? (2026-12-25)

Measurement only. Nothing is adopted and no default changes. Branch `wip/partial-line-measure-20261225`. The two
instruments are default-off and exist only on this branch:

- `MTG_ATTACK_TAP_DIAG` (env, count-only).
- `MTG_ATTACK_TAP_PROBE` (heurarm slot, a measurement arm).

Both live in `src/ai/AttackTapDiag.h` and `atktap::` in `src/ai/ManaPayment.cpp`, with hooks in `TapForCostShared`,
`TurnSolver::BatchPrepayMainCasts`, `AIEngine::DeclareAttackers` and the batch per-game line. `references/` was not
touched.

## 1. The two reference cases as autonomous decisions

Each case was reproduced in two ways. First, `scripts/ref_handoff.py` handed the human's T3 board to the autonomous
search at the deck's shipped play setting (value_play). I re-ran its command without the T3+ side channels
(`--tap-pref`, `--force-attackers`, T3+ `--cast-order`). Second, a scenario fixture was run in autonomous mode.
`MTG_TAPDBG=1` shows the payments.

### Boars `claude_s8_gi7` T3: the autonomous payer does the same thing

Board: Birds of Paradise x2, Forest, Stomping Ground, Zhur-Taa Druid. Hand: Raggadragga, Goreguts Boss and Somberwald
Sage. The search (d6 b40) casts Raggadragga, and the payer pays `{2}{R}{G}` with Stomping Ground, Birds #2, Forest and
**Zhur-Taa Druid**. That leaves Birds #3 untapped. Birds attacks as a 2/3 (opponent 19 to 17). The Druid sits out
tapped, so there is no attack and no end-step ping. The human line taps both Birds instead. The Druid then attacks as a
3/3, Raggadragga untaps it, and the end-step sweep pings: opponent 20, 17, 16. **Autonomous play loses 1 damage on
T3**, the same strand the viewer replay found. Both lines still win on T5 in this game.

**Root cause: the provider rank, `BoarsProvider::ManaSourceRank` (`MTG_BOARS_DRUID_TAP_FIRST`, default on).**

- It ranks a ready Druid one slot ahead of a ready Birds ("spend the pinging green first").
- It has an attack exception: with Raggadragga or vigilance and combat ahead, keep the Druid. But the exception tests
  `AttackUntapsAttacker(s, p)` on the **current battlefield**.
- Here Raggadragga is the very spell being paid for, so it is not on the battlefield yet. The exception does not fire,
  and the Druid is tapped.
- The generic attack-aware layers never get a say:
  - The provider hold value (`MTG_ATTACK_BODY_TAP_ORDER`, power-ordered, so a 0-power Birds taps before a 1-power
    Druid) only breaks ties inside one rank. The Boars rank makes the two ranks unequal.
  - The creature-only / big-spell attack exceptions (`SacPayFodderCostsAttack`) cover only `creature_mana_only` and
    big-spell sources.
  - The awakened-land rule covers lands only.
- Confirmed: with `MTG_BOARS_DRUID_TAP_FIRST=0` the payer taps both Birds. The Druid then attacks for 3, untaps, and
  pings at the end step (opponent 17 after T3, then 15 after T4's Decimator payment ping). The game still wins on T5.

### Wellwisher Elves `claude_s4_gi3` T3: a different line autonomously, but the same payer defect when the line is played

Board: Elvish Archdruid, Forest x2, Llanowar Elves. Hand: Elvish Archdruid, Imperious Perfect x2, Priest of Titania.

- **Hand-off as recorded.** The search does not play the human's line (Priest + Perfect). It casts the second
  Archdruid + Imperious Perfect, which genuinely needs Llanowar's mana: Archdruid #2 is paid with Forest + Llanowar +
  Forest, then Archdruid #1's three-Elf burst pays Perfect. It wins on **T4**, against the recorded T5. So the hand-off
  game shows no strand, because the search picked a line where the tap is necessary.
- **The human's line, autonomously** (scenario `build/scratch/attack-tap/ww_priest_perfect.json`: the same board with
  only Priest + Perfect in hand, d6 b20, the shipped setting). Priest `{1}{G}` is paid with Forest + Forest. Then
  Perfect `{2}{G}` is paid with **Llanowar Elves AND Elvish Archdruid**. The Archdruid's tap makes `{G}{G}{G}` (three
  Elves), which alone covers the whole `{2}{G}`. One `{G}` floats away, and Llanowar (a 3/3 attacker under two lords)
  is tapped for nothing. No T3 attack: opponent 20 after T3 against 17 with Llanowar swinging. It still wins on T5.

**Root cause: a per-pip over-tap that the post-payment refine is barred from undoing.**

1. The per-pip greedy taps Llanowar for the `{G}` pip before the Archdruid (`MTG_TAPDBG`: `tap Llanowar Elves`, then
   `tap Elvish Archdruid`). Reading the code, the creature band puts a scaled dork last
   (`GenericProvider::ManaSourceRank`: the plan casts an Elf, so the scaler goes to F+2 against the flat dork's F+1).
   The `{2}` then has only the Archdruid left, whose burst yields 3 for 2 pips.
2. `PayRefineAfter` triggers (the surplus float: two sources tapped and the float grew). `RefinePayment` finds the
   subset `{Archdruid}` (`MTG_PAY_REFINE_TRACE`: one candidate rejected at `rej[6]`, the reaches/no-trade cover).
   It refuses it because `no_trade = deck_has_mana_untapper` is set: Wellwisher Elves runs Wirewood Lodge. In such a
   deck a candidate must keep the engine's float outright, and `{Archdruid}` floats 0 `{G}` against the engine's 1.
   The rule exists for Cloud of Faeries, which untaps lands so an untapped land is not worth its float. Here the
   untapped Llanowar is worth at least the floating `{G}`: it can tap for it, the Lodge can only untap it again, and it
   can also attack.
3. The refine does not value an attack in any case: it is a mana-dominance test. So even outside a no-trade deck, it
   drops a redundant attacker only because the attacker's tap was redundant, not because it was an attacker.

**What the viewer case adds.** In the viewer replay (arm P, human play) the payer took a third route: Archdruid for
Priest (yield 2, before Priest landed), then Forest + Forest + Llanowar for Perfect. That is the same class of loss,
reached through the human-play payer's segment payment. Autonomous play reaches it through the over-tap above.


## 2. Instrument and run

**DIAG (`MTG_ATTACK_TAP_DIAG=1`, count-only).** It runs on the real board only (`linepay::IsRealBoard`, never a search
or rollout copy) and looks at every outermost payment in a pre-combat main:

- `TapForCostShared` payments, and the joint main-phase prepay (`BatchPrepayMainCasts`, partial prepays included).
- For each creature the payment tapped that could attack (CanAttackFull, power > 0 with lords), the same bill is
  re-paid on a scratch copy of the board as the payment found it. That creature is held out, and so is every
  attack-capable creature the payment left untapped.
- The tap is **substitutable** when that hold-out pays, and it also keeps the rest of the line's casts payable
  whenever the engine's own payment did.
- At the real `DeclareAttackers` the recorded creature is read again, after the paid spell has resolved, so
  Raggadragga's pump is included. It counts as **lost** when it is still tapped, could attack if untapped, and its
  power exceeds its own tap's damage (Zhur-Taa's ping).
- Each game prints one `[atk-tap-game]` line.
- It is play-identical: 60 games with and without DIAG gave identical `[win]` lines.

**PROBE (heurarm `MTG_ATTACK_TAP_PROBE`, measurement arm only).** The same test runs in every world (search,
rollouts, real; never human play). When the hold-out pays, the payment is re-made with the substitutable attackers
held. The payer is shared, so the search scores what is played. On the two cases:

- Boars T3: it taps both Birds; the Druid swings for 3, untaps and pings, as the human did.
- The Wellwisher scenario: Archdruid alone pays Perfect, Llanowar swings for 3, and it wins T5 at -4 life against
  -1.

**Run.** One pooled `mtg --batch` held both arms of all 18 suite decks with a creature mana source. It was 500 games
per deck per arm, paired by seed and game index (seed 9250001), at each deck's shipped play setting. That is 18,000
games: 14 min wall on 28 threads, rc 0.

- The other agent's job held the shared big-run lock but was down to its single-threaded order-independence tail
  (load 1.2, 35 GB free). Per the "do not leave the box underused" rule, I ran beside it with 28 threads and did not
  queue on the lock.
- PROBE costs 8.4% more CPU in total, with budget units unchanged. Its hold-out trials are unpriced, so the probe arm
  had no extra search.

Files:
- Scripts: `logs/partial-line/attack_tap_manifest.py` and `logs/partial-line/attack_tap_analyze.py`.
- Raw output: `build/scratch/attack-tap/main.err` / `main.out` (regenerable).

## 3. Results

### Frequency per deck (base arm = shipped play, 500 games each)

Column key:

- `taps/g`: pre-combat taps of an attack-capable creature per game.
- `subst%`: share of those a non-attacker hold-out could have paid.
- `lost_subst/g`: substitutable taps that cost an attack at combat (power > tap gain), per game.
- `dmg/lost`: average attack power lost per such tap.
- `probe-base`: paired mean win-turn change with the probe on. Negative is better; a no-win scores 11.

| deck | taps/g | subst% | lost_subst/g | games w/ lost_subst | dmg/lost | base avg | probe-base | se | faster | slower | unattrib |
|---|---|---|---|---|---|---|---|---|---|---|---|
| selesnyav2 | 4.13 | 11% | 0.376 | 128 (25.6%) | 3.65 | 4.572 | -0.0220 | 0.0066 | 11 | 0 | 46 |
| wwelves | 3.17 | 13% | 0.338 | 115 (23.0%) | 4.17 | 4.522 | -0.0080 | 0.0040 | 4 | 0 | 0 |
| elves | 3.27 | 8% | 0.212 | 85 (17.0%) | 4.73 | 4.180 | -0.0040 | 0.0028 | 2 | 0 | 2 |
| elementals | 0.69 | 22% | 0.154 | 68 (13.6%) | 1.13 | 4.326 | +0.0060 | 0.0035 | 0 | 3 | 1 |
| snow | 1.34 | 5% | 0.070 | 25 (5.0%) | 1.00 | 5.720 | +0.0000 | 0.0000 | 0 | 0 | 2 |
| boars | 0.82 | 8% | 0.052 | 22 (4.4%) | 2.31 | 4.746 | -0.0020 | 0.0020 | 1 | 0 | 0 |
| bruna | 0.60 | 5% | 0.028 | 11 (2.2%) | 1.00 | 4.820 | +0.0000 | 0.0000 | 0 | 0 | 7 |
| fivecolour | 1.50 | 2% | 0.028 | 13 (2.6%) | 1.00 | 4.804 | -0.0020 | 0.0020 | 1 | 0 | 12 |
| alchemist | 2.68 | 6% | 0.024 | 10 (2.0%) | 4.75 | 4.902 | -0.0080 | 0.0049 | 5 | 1 | 8 |
| greenstompy | 1.30 | 2% | 0.024 | 7 (1.4%) | 2.67 | 5.126 | +0.0000 | 0.0000 | 0 | 0 | 5 |
| mirrorwing | 0.93 | 1% | 0.010 | 5 (1.0%) | 1.40 | 4.140 | +0.0000 | 0.0000 | 0 | 0 | 3 |
| jumbo | 2.87 | 0% | 0.006 | 3 (0.6%) | 3.67 | 4.056 | +0.0000 | 0.0000 | 0 | 0 | 0 |
| stompy | 3.09 | 5% | 0.004 | 2 (0.4%) | 2.50 | 4.038 | +0.0000 | 0.0000 | 0 | 0 | 1 |
| angels | 0.39 | 1% | 0.002 | 1 (0.2%) | 4.00 | 4.592 | +0.0000 | 0.0000 | 0 | 0 | 0 |
| antilife, melira, morph, walls | 0 | - | 0 | 0 | - | - | 0 | 0 | 0 | 0 | 0 |

Antilife, Melira and Morph have only 0-power dorks (Birds, Ignoble Hierarch). Walls' dorks have defender. None of them
can lose an attack this way.

**All decks: 13,385 attack-capable taps in 9,000 games. 917 (6.9%) were substitutable, and 664 of those cost an
attack (495 games, 5.5%).** Coverage: 87 tapped mana creatures at combat came from a path the hook does not see (0.65%
of the taps). Most are non-mana taps: Deathrite Shaman's drain, and Selesnya's Elves untapped and re-tapped through
Wirewood Lodge.

### Game impact (probe arm against base, paired)

- **24 games faster, 4 slower, net -20 turns over 9,000 paired games (mean -0.0022 turns per game).**
- Of the 495 base games with a lost substitutable tap, the probe moved 14 (12 faster, 2 slower). So a lost attack
  changes the win turn in roughly 3% of the games where it happens. Most of the damage lands on a turn that kills
  anyway.
- **By deck:**
  - Selesnya Lifegain: -0.022 (11 faster / 0 slower, t ~ -3.3).
  - Wellwisher Elves: -0.008 (4 / 0).
  - Accomplished Alchemist: -0.008 (5 / 1).
  - Elves: -0.004 (2 / 0).
  - Boars: -0.002 (1 / 0).
  - Five Colour: -0.002 (1 / 0).
  - Every other dork deck: 0.000.
- **Landfall Elementals is worse: +0.006 (0 / 3).** Game 178 (seed 9250179) shows why. Holding Smokebraider for its
  1-power attack made the payer tap Myriad Landscape for a cast's mana, so the Landscape's own crack (an activation,
  outside the casts-only rest check) slipped. That is the hazard `RestrictedMayHoldForAttack` already documents
  (LandfallElementals sweep flags C/E). A generic attacker preference needs that guard, or an activation-aware rest
  check.
- Two of the moved games (Alchemist 224 faster, 423 slower) had no swapped real payment. Their change came through
  the search's rollouts seeing the probe's payer.
- The slower games were not run at `--depth 8 --budget-ms 0`. Nothing is being adopted, so the recovery bar was not
  applied.

## 4. Root causes, and which fix shape fits the USER's ruling

**The two cases have two different payer-local causes. Neither involves the search or the line payer.**

1. **Boars: a provider rank's attack exception reads the board before the paid spell resolves.**
   `BoarsProvider::ManaSourceRank`'s "keep the Druid when Raggadragga is out" test cannot see the Raggadragga it is
   paying for.
2. **Wellwisher (and the Elf decks generally): a per-pip over-tap the refine cannot undo.** A flat dork pays a pip
   before a scaled dork whose burst then covers the whole remainder. `RefinePayment` would drop the redundant tap, but
   it is barred by the deck-wide `no_trade` rule, since Wirewood Lodge counts as a same-phase untapper. Selesnya
   Lifegain, Wellwisher Elves and Elves carry most of the frequency and all of the clear gain, which fits this shape.

**The impact is small but real in the three Elf decks** (Selesnya -0.022, Wellwisher -0.008 and Elves -0.004 turns
per game from the probe). It is about zero elsewhere, and slightly negative where a restricted source (Smokebraider)
is the attacker.

**Fix shapes against "it would not be that the mana system searches, but that the search informs the mana system":**

- **A. The search supplies the intended attackers as a demand. This fits the ruling, so I recommend it as the general
  shape.**
  - The scored line cannot just hand over "its" attackers. It was scored with the same payer, so its combat already
    lacks the tapped creature.
  - The demand has to come from a contested variant, like the searched dork attack/hold (`MTG_DORK_ATK_SEARCH`):
    - Where a pre-combat payment taps an attack-capable creature that a hold-out of non-attackers could spare (the
      DIAG test), the search also scores the plan with that creature held.
    - The committed plan carries the chosen hold set.
    - The executor's and rollouts' payer honours it with `PayHoldingSet`, the land-Aura host-hold mechanic.
  - The payer never searches; it pays the demand it is given.
  - A provider may prune the contest (for example, power at combat > tap gain) but must not pick.
  - Branch rate from the counts: substitutable taps per game are about 0.45 (Selesnya), 0.41 (Wellwisher) and 0.26
    (Elves), and under 0.1 elsewhere.
  - It also handles the Smokebraider shape correctly. The variant's whole line, activations and next turns included,
    is scored, so a hold that strands the Landscape crack loses its branch. The probe's local rest check cannot see
    that.
- **B. Payer rank changes.** These are what the probe approximates. They are cheaper, but they are heuristics in the
  payer, not search-informed. The probe's net -20 turns came with 3 slower Elementals games, which fails the per-deck
  "net <= 0" bar as it stands. Two narrow pieces are still worth stating separately:
  - **B1, the Boars rank:** let the attack exception read `PayingSpellCard()` (a spell that grants attack-untap or
    vigilance to mana creatures counts as already out). This is a provider heuristic, so it needs a Boars A/B.
  - **B2, the refine's `no_trade` scope:** the rule protects free land untappers (Cloud of Faeries). A paid untapper
    whose cost is at least the unit (Wirewood Lodge's `{G}` to untap an Elf) cannot make the engine's float worth more
    than the untapped source. Narrowing `no_trade` to untappers that are actually free would make the over-tap drop a
    **sound dominance fold** (default on under the collapse rule once validated). It is independent of attacks, and it
    removes the Wellwisher mechanism at its source. I have not built it.

**Not adopted:** the probe, B1, B2 and A are all unbuilt or default-off here. Default play is unchanged.

**One question for the USER:** which shape do you want first? A is the shape your ruling describes, and it covers the
Smokebraider case. B2 is a sound fold that removes the Elf decks' over-tap mechanism without any search change.
Without an answer, my recommendation is B2 first (sound, cheap, measurable as a play change), then A for the residual
substitution cases. B1 is subsumed by A.
