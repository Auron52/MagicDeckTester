# Duel quality: recurring misplay classes not yet covered, and the FoV 0-counter Vial gate (idea-quality, 2027-01-02)

Idea agent `quality` (brief: `logs/duel/ideas/IDEAS-BRIEF.md`). Branch `wip/idea-quality`, based on `wip/ctl-int13ke`
(9e201dfc89). Inference only: no builds, no games. The `g++ -fsyntax-only` check (test file, `DuelChannel.cpp`, `DuelRunner.cpp`) is
QUEUED in the small-job lane (detached; the lane was full behind a 3 h build and replays when this was written). Result:
`build/scratch/idea-quality/syn.out`, done when `build/scratch/idea-quality/syn.DONE` exists; per-file logs in
`build/scratch/idea-quality/syn/`. The code was reviewed by hand for the anonymous-namespace link trap: the new `duel::`
functions sit at `namespace duel` scope in `DuelChannel.cpp` (only the thread-local is anonymous), and the two
DuelRunner helpers are file-local and used only there.

Two parts:
1. **Recurring misplay classes** mined from every set-10 and set-11 review (`logs/duel/set10-review/*.md`,
   `logs/duel/set11-review/*.md`) and the earlier audits (`docs/design/duel-stage4-review-shortlist.md`,
   `docs/design/duel-audit-round2.md`, `logs/duel/audit2/*`). Only classes NOT already covered by
   `logs/duel/set11-review/FIX-QUEUE.md` (items 1-30) or an in-flight `wip/s1Xfix-*` branch are listed as open. They are
   ranked by how many set-11 games (the current 5 decks, all 10 pairings) each one touches.
2. **Code:** FIX-QUEUE #18 option (c), the recommended answer to the open USER question "Force of Vigor on a Vial
   with 0 counters". It is behind `MTG_DUEL_FOV_VIAL0_MAJORITY`, default OFF, with a unit test.

Note on the brief: the question names Stompy, but Force of Vigor is only in **Enchanted Evening** (EE). The
0-counter Vial is Merfolk's (S11__Merfolk__EE__01 seq 5 and 34; S11__EE__Merfolk__01 seq 10). The gate works for any
responder and any deck.

Game ids are set-11 jobs (`S11__A__B__nn`, or the re-runs `S10r__...`) unless marked set 10. "seq" is the review's
decision sequence number. The review file named with each example holds the trace lines.

---

## Part 1: recurring classes

### Summary, ranked by set-11 games touched

| Rank | Class | Set-11 games | Game-deciding | Mechanism | Soundness of the proposed fix |
|---|---|---|---|---|---|
| 1 | Q1 A summed aggregate makes a resource spend on one world's evidence | ~11 | possibly 2 | search aggregate (FoV window, vote key 2) | decision rule: default OFF, USER call |
| 2 | Q2 Instant-speed value is not credited: holding, the end step, the window's later ply | ~10 | possibly 1 | leaf + window horizon | valuation: default OFF, A/B |
| 3 | Q3 Combat prices creatures as bodies only (mana, fodder, dies value, floor) | 6-7 | likely 1 | defender leaf / provider value | valuation: default OFF, A/B |
| 4 | Q4 Strategy fusion: main 2 is borrowed per world, then replayed from one world | 6 | unclear (2 losses) | search (vote + executor main 2) | search correctness: play change |
| 5 | Q5 One-world margins and lopsided re-scoring decide the pick | 6 | no | search escalation | more futures (USER-endorsed), A/B |
| 6 | Q6 Permanent-role ranking: Terastodon, O-Ring, burn vs engine pieces | 5 | yes, 2 | provider ranking + forecast CF | ordering (sound) + one search fix |
| 7 | Q7 Projection fidelity for static effects (Opalescence targets, Elderscale floor, Serpent) | 4-5 | no | channel / projection card model | rules correctness: default ON |
| 8 | Q8 The burst tail of the opponent's damage is missed by 8 worlds | 3-4 | yes, 1 | forecast sample tail | more futures on a thin life margin |
| 9 | Q9 Known library cards are not priced (own put-back redrawn, junk top kept) | 3 | no | determinisation / leaf | information correctness: default ON after identity check |

Data only (USER-owned, not a fix item): the same 7 is kept in one seat and mulliganed in the other. This happens in
every pairing and decided Cyclone-Stompy G1/G4 and MBurn-Merfolk g2/g4. Keep policy belongs to the USER, and hand-written
keep rules are ruled out (USER 12-26).

Covered, so not listed (for the record): the forecast under-modelling Merfolk (s11fix-lethal, s12fix-utfix/fc/fc2,
s11fix-fcast; residual Serpent -> Q7); land drop skipped / idle pass winning (s11fix-vote, s12fix-vote, s12fix-cyc #19,
s12fix-manaland); no-win worlds' plans never becoming candidates (`NOWIN_TOPS`, `HONEST_TWIN`, `LAND_SWAP`); life in the
land choice (`OWN_LIFE_TIE`, `EOT_CRACK_PRICE`); only-good-now cards held on a tie (`NOWMODE`, `EXPIRING_*_TIE`); the
EE pitch card, Wave vs ETB, aura stacking, and the main-phase fetch over a known top (s12fix-ee); the unpayable Song
(`DROPPING_NOT_PLAYED`, `BOUND_CLEAN_LEAD`).

---

### Q1. A summed aggregate makes a resource spend on one world's evidence (rank 1, ~11 games)

**What happens.** A candidate that spends a scarce card is picked over the candidate that keeps it, because a per-key
SUM over K worlds lets one world outweigh the rest. There are two sites:
* **The FoV window** sums `FovScore` per key (`DuelChannel.cpp SearchFovTargets`, `FovScore::Add`). In S11__Merfolk__EE__01
  r3 end step, pass scored `8/0/8/9/-8000` and cast `8/0/9/2/-5005`: one world moved the tier sum from 8 to 9, the clock
  sum fell from 9 to 2, and EE spent Force of Vigor plus a pitched card on a 0-counter Vial. The same happened in
  S11__EE__Merfolk__01 seq 10 and S11__Merfolk__EE__01 seq 5. EE lost both games (EE-Merfolk.md; FIX-QUEUE #8b/#18).
* **The main vote's key 2** (the summed win turn among equal win counts). When every world reads a win, a spend that makes
  one world a turn faster wins the tie. Cyclone cycles a Street Wraith or Curator with no Cyclone to follow, or cycles its
  only Cyclone:
  * S11__Merfolk__Cyclone__00 seq 6-8, 17-19; S11__Merfolk__Cyclone__01 seq 11-16; S11__Cyclone__Merfolk__00 seq 67-68
    (the only Cyclone) (Cyclone-Merfolk.md).
  * S11__EE__Cyclone__01 seq 39-40; S11__Cyclone__EE__01 seq 4-10, 45-53 (Cyclone-EE.md).
  * S11__Cyclone__MBurn__01 seq 56 (Cyclone-MBurn.md).
  * S11__Cyclone__Stompy__01 seq 23-25, the only Cyclone cycled on one world's T7 (Cyclone-Stompy.md).
  * S11__Cyclone__Merfolk__00 seq 62: Brainstorm spent the {U} that Cyclone + Wraith needed. This is the same tie, and it
    lost the game's best out (about 15-25%).

**Mechanism.** A search aggregate, on the acting side, fed by forecast optimism (every world reads a fantasy win).
Covered only in part: #24 (blind cycler) and #18 (FoV) are open USER questions, and `MTG_CYCLONE_KEEP_LAST_CYCLONE` is
built but OFF. The USER agreed to that prune on 12-31, item 6 (*"It shouldn't be cycled for a card if we have none,
though."*), but it still needs data (A/B + DPE) before adoption.

**Generic fix: a RELIABILITY GATE for spends** (the Part 2 code is its first instance). A candidate that spends
strictly more of a scarce resource than a rival may beat that rival only if it is at least as good as the rival in a
STRICT MAJORITY of the K worlds. Scarce resources, from the provider's card classes: a pitched card, a cycled engine
piece, a Force, the last copy of a combo piece, a sacrificed land. A candidate that fails keeps its score and is not
eligible, and the pick falls to the next candidate. It never removes the idle pass.
* FoV window: built (Part 2).
* Main vote: apply it at key 2, i.e. when key 1 (worlds won) ties. The pairwise check is "worlds where the spender's win
  turn is <= the keeper's". The vote already records per-world outcomes (`nck` per-sample tops), so the check costs
  nothing new. Files: `src/ai/NcK.h` (the vote's key-2 comparison), with a provider hook
  `DecisionProvider::ScarceSpend(const Plan&)` that returns the spend class (Cyclone: cycling a Cyclone/Emrakul or a
  cycler with no Cyclone in hand; EE: a Force or pitch; Burn: a Fireblast sacrifice or an Islet sacrifice).
* **Soundness:** a decision-rule change (the aggregate), so default OFF until an A/B, and the USER's call. It is not
  greedy: every candidate is still scored on every world. It is also the USER's own stated direction (12-31 night): *"If
  the 8 futures are telling us something that seems bad we need to either fully prune it when we are sure and, when we
  are not entirely sure but relatively confident, try additional futures"*. A failed majority is the natural trigger for
  Q5's extra futures, not only a veto.
* **Validation:** replay S11__Merfolk__EE__01 to r3 (expect pass at the end-step FoV; the trace prints `force of vigor
  vial0 majority at the end step: 1 pitched cast(s) ... not eligible`), S11__Cyclone__Stompy__01 to the seq-23 turn
  (expect no Cyclone cycle), and S11__Merfolk__Cyclone__00 to its seq-6 turn. A/B on EE-Merfolk and the four Cyclone
  pairings (held-out seeds). Identity check: flag OFF must give byte-identical batches (the gate is not even consulted).
* **Risk:** a real "one world in eight is the out" case (a desperation spend when behind). Mitigation: apply the gate
  only when the keeper is not losing in a majority of worlds (tier >= 1), so a desperate side can still gamble.
  Needs its own USER ruling (see Questions).

### Q2. Instant-speed value is not credited (rank 2, ~10 games)

**What happens.** There are two roots, both on the acting side.
* **(a) The own-turn vote cannot see the opponent's turn** ("Gap A"). A held Remand or an end-step draw spell gets no
  credit, so a main-phase Brainstorm or Brainsurge taps the Remand mana:
  * S11__EE__Cyclone__01 seq 52-63; S11__Cyclone__EE__00 seq 36-44 (Remand later discarded at cleanup); S11__Cyclone__EE__01
    seq 45-53 (Cyclone-EE.md).
  * S11__Stompy__Cyclone__01 seq 27-33: Remand not held, then Natural Order into Craterhoof (Cyclone-Stompy.md).
  * Remand on cheap, recastable spells: S11__Cyclone__EE__00 seq 81 (a Sprawl); S11__Cyclone__MBurn__01 seq 72 (a Bolt).
* **(b) The window scorer compares "now" with "pass" inside the opponent's turn only.** The "use it later" branch is
  played by a forecast copy starved at the window price, and the leaf's hand term is a bare card count with no mana check:
  * S11__Cyclone__Merfolk__01 seq 38: end-step pass holding Brainsurge with 3 open mana.
  * S11__MBurn__Stompy__00 seq 39: end-step Fireblast by sacrificing two TAPPED Mountains; waiting was strictly better.
  * S11__Cyclone__MBurn__01 seq 62/64: a non-landfall Blaze in the window, which Cyclone Remanded; it came back as a 3+3
    lethal Blaze.
  * Fiery Islet sacrificed to draw while short of lands: S11__MBurn__Merfolk__01 seq 44/58; S11__Merfolk__MBurn__01
    seq 60 (possibly game-deciding; holding Chandra x2 at 2 lands).

**Covered?** Only by OFF levers: s10fix-counterhold (`MTG_DUEL_LEAF_HELD_COUNTER`, `HOLD_PLAYOUT_THREAT`,
`CYC_REMAND_RANK`), `MTG_DUEL_RETURN_COUNTER_TOP` (#25, USER question), `MTG_DUEL_EOT_SACBURN_DEFER`, and
`MTG_DUEL_WINDOW_SACDRAW_SURPLUS`. No sound root fix exists.

**Generic fix: a mana-aware held-card term**, shared by the leaf and the window.
* `DefenderLeaf` (`src/duel/DuelChannel.cpp`) gets a key `held` right after the clocks: the number of cards in hand that
  are castable at instant speed on the next opponent turn with the mana that will be untapped, plus the lands still
  needed for the hand's sorcery-speed cards. This replaces the bare card count for those cards. A card that needs mana
  the line has spent (Remand after a main-phase Brainstorm) drops out of `held`. So does a sacrificed land (Fireblast's
  Mountains, Islet) when lands in play are below the hand's curve need.
* The window (`DuelRunner.cpp` generic window / `FovForecast`): score the pass branch with the same `held` term, so
  "use it at the next window" is priced by what it can still do.
* It reuses the discard-bucket hand value where a deck has one (EE's `eehand::StaticSum`), per the USER's 12-31 item 5
  (*"We already should be using our discard bucketing, but modify it to work in 1v1"*).
* **Soundness:** a valuation (a new leaf key), so default OFF, A/B on the Cyclone and MBurn pairings. It prices; it
  prunes nothing.
* **Validation:** S11__MBurn__Stompy__00 seq 39 (expect no end-step Fireblast), S11__Merfolk__MBurn__01 seq 60 (expect
  no Islet sacrifice at 2 lands), S11__Cyclone__EE__00 seq 36-44 (expect Remand held). The digest is identical with the
  key OFF.
* **Risk:** the leaf key order. Placing `held` above `board` but below the clocks keeps every race decision as it is now.

### Q3. Combat prices creatures as bodies only (rank 3, 6-7 games)

**What happens.** Mana elves, Natural Order fodder, dies-trigger value and the Elderscale floor creature get no value in
block or attack choices.
* S11__MBurn__Stompy__00 seq 29: Fyndhorn chumps a 2/3 Swiftspear at 19 life and loses the T3 Natural Order. Likely
  game-deciding (MBurn-Stompy.md).
* S11__MBurn__Stompy__01 seq 38: Vaultborn does not block the Incinerator, skipping the trade into its own token copy.
* S11__Stompy__Merfolk__01 seq 40: Mystic attacks into blockers for nothing (Merfolk-Stompy.md).
* S11__Merfolk__MBurn__00 seq 37: Trickster chumps at 17 life (MBurn-Merfolk.md).
* S11__Stompy__Merfolk__00 seq 44: the Elderscale attack model (s11fix-lethal item 4, USER question).
* S10r__Cyclone__EE__00 seq 55-58: Grove attacks into a 5/5 (FIX-QUEUE #22, queued but not taken by any branch).
* Set 10: S10__Stompy__Merfolk__00 seq 48 (Priest chump), S10__Merfolk__Stompy__00 seq 64.

**Mechanism.** The defender/attacker leaf (`DefenderLeaf`, `SearchBlocks`). Stompy has no `DefenderPermanentValue`
override, and `HoldBackAttacker` never holds back a floor creature. The side at fault is the acting side, and in the
Elderscale case also Merfolk's model of Stompy. The existing levers `MTG_DUEL_LEAF_MANA` and
`MTG_DUEL_LEAF_CLOCK_HORIZON` are OFF (USER levers).

**Generic fix: card ROLES in the provider, read by the leaf.** This is the USER's 12-31 item 3: *"We should probably
have all cards classified with information on this to help with prune definitions."*
* `DecisionProvider::DuelPermanentRole(const GameState&, const Permanent&)` returns a bit set: `ManaSource` (a mana elf
  while the hand holds a spell it enables next turn), `Fodder` (Natural Order / sacrifice fuel while the payoff is in
  hand or library), `DiesValue` (dies or token-copy triggers), `Floor` (Elderscale), `Engine`.
* The leaf's `board` term stays, and a new `role` key is placed where `LEAF_MANA`'s `mana` key sits today (after the
  tier). It is read only when the race is not won (the LEAF_MANA calm rule). Stompy, Burn and Merfolk override the hook;
  the default is none, which is byte-identical.
* **Soundness:** a valuation, so default OFF and an A/B on Stompy's pairings. It subsumes `LEAF_MANA`, which becomes the
  `ManaSource` role for every deck.
* **Validation:** S11__MBurn__Stompy__00 seq 29 (expect no Fyndhorn chump), S11__MBurn__Stompy__01 seq 38 (expect the
  Vaultborn block), S11__Stompy__Merfolk__01 seq 40.
* **Risk:** over-protecting elves when the race is already lost. The calm rule and tier-first order guard against it.

### Q4. Strategy fusion: main 2 is borrowed per world, then replayed from one world (rank 4, 6 games)

**What happens.** The main-1 vote plays the land only. Its score borrows each world's OWN best main 2 (a clairvoyant
fusion: a real player commits to one main 2 before seeing the draw). Main 2 then runs a search on sample 0 alone and can
play the line the vote scored worst.
* S11__Stompy__MBurn__01 seq 11: Chain to the face at 4/8 over Chain on Mystic at 6/8.
* The Fireblast + Incinerator all-in to 0 lands, never a vote candidate: S11__Stompy__MBurn__01 seq 40-41;
  S11__MBurn__Stompy__01 seq 13, 24-25 (MBurn-Stompy.md).
* S11__Merfolk__MBurn__00 seq 19-23: a haste Swiftspear cast in main 2, so it did not attack.
* S11__MBurn__Merfolk__01 seq 31/34: Bolt at sorcery speed. S11__MBurn__Merfolk__00 seq 31-32: Skewer alone in main 2.
* S11__MBurn__Cyclone__01 seq 20: the main-2 search ignored its own value score (Cyclone-MBurn.md).
* Set 10: MBurn-Stompy in 4 of 5 games; S10__Stompy__Merfolk__00 seq 83-84 (game-deciding).

**Covered?** Not queued. `MTG_NCK_MAIN2` (`AIEngine.cpp:8306`, K-sample main 2 via `WpPick`) is built but OFF, pending
the USER's A/B. The deferred-twin design (s9fix-vote2 item 5) is not built.

**Generic fix, in two steps.**
1. Run the A/B for `MTG_NCK_MAIN2` (MBurn-Stompy, MBurn-Merfolk, Cyclone-MBurn). It fixes the execution half: main 2 is
   decided on all K samples.
2. **Committed main-2 scoring** (the fusion half). For a main-1 candidate whose main 2 differs across worlds, gather
   the distinct main-2 lines the worlds proposed (at most M, the top few by vote), re-score each (main 1, main 2) pair on
   every world, and credit the main-1 candidate with the best single pair's vote (max over main 2 of the K-world
   tally), not with the per-world max. File: `src/ai/NcK.h` (vote assembly) plus the AIEngine main-2 path, which then
   plays the committed main 2 unless a draw changed the state (then it re-votes).
* **Soundness:** removing a clairvoyant over-estimate is a search-correctness play change, not a lossy prune. The extra
  K x M scoring is budget-priced as a later wave (a budget re-price; nothing is refused at unlimited budget).
* **Validation:** S11__Stompy__MBurn__01 to seq 11 and seq 40 (expect Chain on Mystic; expect no all-in to 0 lands),
  S11__Merfolk__MBurn__00 seq 19 (expect Swiftspear in main 1). Cost: count the extra pair scorings per vote (the
  census).
* **Risk:** cost on Burn's wide main 2. Cap M by budget (price, not gate).

### Q5. One-world margins and lopsided re-scoring decide the pick (rank 5, 6 games)

**What happens.** Two candidates separated by one world, or only one of them re-scored at a larger budget, and no more
futures are drawn:
* S11__Stompy__MBurn__01 seq 46: pass 8/8 over Call of the Wild 7/8 with 7 mana idle.
* S11__EE__Cyclone__01 seq 75-76: pass re-scored on world 5; the Island candidate was not.
* S11__MBurn__Cyclone__00 seq 37: one Chain instead of two into a tapped-out Cyclone.
* S11__MBurn__EE__00 seq 16: world 0 alone picked the fetch over a basic Forest.
* S11__Merfolk__MBurn__00 seq 19-23; S11__Cyclone__Stompy__01 seq 23-25.

**Covered?** `MTG_NCK_ADAPT_K` and `MTG_NCK_ADAPT_SUSPECT` (`NcK.h:1782`, `:1943`) are built but OFF. The USER endorsed
the idea on 12-31 (item 14: *"Even if we want to do 16 futures some of the time we could only do that when we can't come
to a reliable consensus."*). What is missing is the A/B, and a **re-score symmetry rule**.

**Generic fix.**
* The escalation trigger: escalate K to 12/16 when the top two candidates differ by <= 1 world on key 1, or when Q1's
  majority gate fails (a spend the sum prefers but the majority does not).
* The re-score symmetry rule: when a candidate is re-scored on a world at a larger budget, re-score its closest rival
  on that world too. An asymmetric re-score compares two budgets, not two lines. File: `src/ai/NcK.h` (the completeness
  or re-score round).
* **Soundness:** more futures is the USER's stated direction (never fewer). Symmetric re-scoring is a fairness fix
  (sound). Cost: bounded by the escalation trigger's hit rate. Measure it on the set-11 traces: count votes with a
  1-world margin.
* **Validation:** S11__Stompy__MBurn__01 seq 46; S11__EE__Cyclone__01 seq 75.

### Q6. Permanent-role ranking: Terastodon, O-Ring, burn vs engine pieces (rank 6, 5 games, 2 decided)

**What happens.**
* S11__Stompy__MBurn__00 seq 45 (game-deciding): Terastodon left Burn's two Mountains standing. The land kill was on the
  menu but outranked before the lookahead, and the land-removal counterfactual (the forecast replayed without the
  destroyed lands) was never asked for. s11fix-sb item 1 changed no code.
* S11__Merfolk__Stompy__01 seq 39-40 (game-deciding): Terastodon's own victims are a fixed count and order, not
  searched. It could not destroy its own islandized Turntimber to switch off islandwalk.
* Burn goes face while Stompy's Natural Order fodder elf lives: S11__Stompy__MBurn__00 seq 36 (nearly lost),
  S11__MBurn__Stompy__01 seq 13, S11__Stompy__MBurn__01 seq 11. This is an open USER question (MBurn-Stompy.md).
* S11__MBurn__EE__01 seq 33-34: EE casts O-Ring with no legal target, blanking its only spot removal.
* S11__EE__MBurn__01 seq 51: O-Ring (which Searing Blaze kills under Opalescence) chosen over the Wave.

**Covered?** Partly: `MTG_DUEL_STOMPY_THREAT` (tie-break for EE's removal), `TeraOwnVictimClass`, the landwalk-land
ranking. The USER's 12-31 item 9 (*"we need a good ranking here of the opponents and our permanents"*) is still owed as a
general ranking.

**Generic fix.**
* A shared `DuelPermanentRole` (Q3's hook) also gives the TARGET order for every removal/Terastodon/burn menu: Engine >
  ManaSource (while its payoff is live) > Fodder > body by power. It is an ORDER only (sound), so it defaults ON once a
  unit test shows no candidate is removed.
* Terastodon: search its own victims as a subset (count 0..3, identity-folded by land name and state), as the opposing
  picks already are (`SpellEffects.h` Terastodon resolution + the Stompy provider menu). Search completeness, so a play
  change.
* Land-removal counterfactual: when a candidate destroys opposing lands, the forecast must be re-run for it (its
  counterfactual key must include the land count). File: the forecast CF trigger in `DuelRunner.cpp`
  (`FcCounterfactual...`). Correctness, so ON.
* O-Ring with no legal target: a provider rule in `EnchantedEveningDuel.cpp`. A removal spell whose only effect is the
  ETB exile is not offered with no legal target unless the provider marks it as a land-/enchantment-count enabler
  (Opalescence). This is a sound dominance (a blank cast vs holding), so ON with a unit test.
* **Validation:** S11__Stompy__MBurn__00 to seq 45 (expect the Mountains destroyed), S11__Merfolk__Stompy__01 seq 39
  (expect Turntimber among its own victims), S11__MBurn__EE__01 seq 33 (expect no O-Ring).

### Q7. Projection fidelity for static effects (rank 7, 4-5 games)

**What happens.** The other side's projection carries baked values only:
* Opalescence makes EE's own enchantments creatures, so Searing Blaze can target them, and no search prices it:
  S11__MBurn__EE__01 seq 71; S11__EE__MBurn__01 seq 42, 59 (EE-MBurn.md).
* The Elderscale Wurm floor is "NOT modelled in a search's own projection" (card note). It drives Merfolk's attacks:
  S11__Stompy__Merfolk__00 seq 44; Merfolk-Stompy g3 seq 32; set 10 g4 seq 46-56.
* Serpent of Yawning Depths' block restriction has no twin (the FIX-QUEUE int13k-e note).

**Mechanism.** The card model in `duel::SnapshotPerm` / `Project`. This is the same family as s12fix-utfix's lord
evasion (`MTG_DUEL_LORD_EVASION_LIVE`, ON).

**Generic fix:** extend the snapshot with the three statics: an animated-enchantment type line (already live on the
owner's side, so copy the current types, not the printed ones), `LifeFloor` (reuse `core/LifeFloor.h`, which the
damage path already reads), and the block restriction flag. Rules correctness, so default ON with a unit test per
static, like `LORD_EVASION_LIVE`.
* **Validation:** S11__EE__MBurn__01 seq 42 (expect Burn's forecast to see the Blaze target, and EE's leaf to price
  it); S11__Stompy__Merfolk__00 seq 44.
* **Risk:** it moves play wherever these cards appear (the utfix precedent). Accept the GT as a play change.

### Q8. The burst tail of the opponent's damage is missed by 8 worlds (rank 8, 3-4 games, 1 decided)

**What happens.**
* S11__MBurn__EE__00 seq 31: the forecast showed 2 damage; the actual was 12.
* S11__EE__MBurn__00 seq 40: forecast 4, actual 10.
* S11__Stompy__MBurn__00 seq 45: no world reached Burn's real two-turn total of 10, so Terastodon on the Mountains
  looked slower (game-deciding; also Q6).
* Set 10: EE's optimism against Burn throughout EE-MBurn.

**Mechanism.** The forecast's sample tail: the opponent model (EE's and Stompy's model of Burn). A burst needs specific
cards (Fireblast, LUtS Chain, a second Bolt) that 8 sampled hands rarely hold together.

**Generic fix: a damage-potential trigger for more futures.** From public information plus the opponent's decklist
(USER Q1: *"Yes, the decklist."*), compute the opponent's maximum damage next turn over its unknown cards: hand size,
the deck's burn density, and lands. When the acting side's line leaves life <= that bound while the worlds show no
death, escalate K (Q5's machinery) with a stratified sample that forces at least one burst hand into the extra worlds.
* **Soundness:** more futures (the USER's direction), non-clairvoyant (decklist plus public info only). The stratified
  worlds are weighted by their real probability (the tally counts them at weight = hypergeometric probability / sample
  share), so the vote is not biased towards the tail.
* File: `src/ai/NcK.h` (escalation) plus a `DamagePotential(const GameState&, const DeckList&)` helper in
  `src/duel/DuelChannel.cpp`.
* **Validation:** S11__MBurn__EE__00 seq 31, S11__EE__MBurn__00 seq 40.

### Q9. Known library cards are not priced (rank 9, 3 games)

**What happens.**
* S11__Merfolk__Cyclone__01 seq 29-39: Brainstorm redraws its own put-back cards. Seq 51-57: Crypt is cast rather than
  cracking a Tarn to shuffle away a known junk top (Cyclone-Merfolk.md).
* S11__Cyclone__MBurn__00 seq 37-40 (Cyclone-MBurn.md).
* S11__Stompy__Cyclone__01 seq 48-55: a Curator cycled into a known Emrakul (Cyclone-Stompy.md).
* Set 10: Cyclone's put-back order (CM00 seq 25-27; `MTG_CYCLONE_PB_ELDRAZI_SECOND` OFF).

**Mechanism.** The determinisation and the no-win leaf do not treat the side's OWN known library cards as known: a put
back, a Ponder look, a revealed top. So the worlds draw fresh cards where the player knows what comes. The opposite
direction (shuffling away a GOOD known top) is covered by s12fix-ee `KNOWN_TOP_MAIN` and s10fix-cyc2.

**Generic fix:** `Determinise` (`DuelChannel.h:1716`, `NcK` joint samples) pins the side's own known library prefix
(`Player::known_top` or the put-back record the Brainstorm/Ponder resolution already writes for the viewer). It shuffles
only the unknown remainder. This is information the player has (non-clairvoyant), so it is a correctness fix. The
fetch-crack candidate then shows its real value (shuffling a known junk top away).
* **Soundness:** information correctness. Default ON after an identity test: with no known cards, byte-identical.
* **Validation:** S11__Merfolk__Cyclone__01 seq 29 and 51.
* **Risk:** `Determinise` is shared by every window. Confirm first that the pin record exists on both the executor and
  the forecast copies.

### Single-game, game-deciding defects not in the queue

1. S11__Stompy__MBurn__00 seq 45: Terastodon and the land-removal counterfactual (Q6).
2. S11__MBurn__Stompy__00 seq 29: the Fyndhorn chump (Q3).
3. S11__Merfolk__MBurn__01 seq 60: Fiery Islet sacrificed at 2 lands (Q2b).
4. S11__Cyclone__Merfolk__00 seq 62: Brainstorm took the {U} Cyclone + Wraith needed (Q1). The worlds also score the
   Emrakul line as no-win; Q5's escalation is the place to check why.
5. S10r__Cyclone__EE__00 seq 62-68 (unverified): Deluge + Curator cycle was exactly affordable but never a candidate.
   A replay is named in Cyclone-EE.md.

### Other open items from set 10 with no fix anywhere (minor or single)

Rift Bolt suspended before LUtS (MBurn-Stompy x2). The Vial window offered pass only (S10__Merfolk__Stompy__00 seq
57/65). Price of Progress for 0 nonbasic damage (S10__EE__MBurn__00 seq 20). Upkeep Grove tutor and fading decisions
leave no decision record (a logging gap). The "shuffle-noise bias" hypothesis: a plan that shuffles gets a fresh library
per world, so it takes the max. This is untested; note it shares Q1's root, since the sum rewards variance, and the
majority gate is variance-neutral. One-main decks (Merfolk, Stompy, `second_main=false`) cannot follow X-1 (structural).

---

## Part 2: `MTG_DUEL_FOV_VIAL0_MAJORITY` (built, default OFF)

**The USER question** (FIX-QUEUE #18; s12fix-ee Q2). The Force of Vigor cast-vs-pass choice sums the K=8 worlds, so one
better world tipped a 2-for-1. The options were (a) count worlds won, (b) look 3 turns ahead (~1.5x cost), (c) pitch-cast
only when it is at least as good in most worlds. **(c) is built, default OFF, for the USER's call.**

**Rule.** In the three Force of Vigor windows (cycle, declare attackers, end step), when the Force would be PITCHED
(`FovPayable` -> `pitched`), a target set that includes an Aether Vial with 0 charge counters is eligible only if it is at
least as good as pass in a strict majority of the K determinisations (2 x count > K). "At least as good" uses the
window's own comparison: the race keys (`FovScore::RaceLess`) under race ties (the default, `fov_race_ties = true`),
and the full order otherwise. Ties count as "as good".
* A candidate that fails keeps its score and is simply not eligible. The pick falls to the next eligible candidate;
  pass is always eligible.
* It changes no score, no admission, no candidate count and no cost: the per-determinisation scores were computed
  anyway and are now kept.
* A pair (a 0-counter Vial plus another target) is compared with pass, not with its single. If the other target pays
  for the Force, the pair clears the gate, because the 2-card spend is then justified.
* K = 1: inert, since the best cast already beats pass in its one world.
* A paid Force (not pitched) is untouched: its mana untaps, so it is not a 2-for-1.

**Code** (`wip/idea-quality`):
* `src/duel/DuelChannel.h`: `FovSearchResult::majority_dropped`; `FovMajorityGate`, `ScopedFovMajorityGate`
  (thread-local and scoped, so no signature changes for the three `Search*` functions, and no conflict with other
  branches editing them); `FovDetsAtLeastPass`, `FovMajorityAllows`, `FovTargetsHoldZeroCounterVial`,
  `DuelFovVial0MajorityOn`.
* `src/duel/DuelChannel.cpp`: the helpers, and in `SearchFovTargets` per-determinisation scores kept only while a gate
  is active for this window's own state `s`. The pick skips a failing gated candidate. A nested window inside a forecast
  names a different state, so it never reads the gate.
* `src/duel/DuelRunner.cpp`: `FovVial0GateOn(pitched)` / `FovVial0Needs(s)`, installed around `SearchFovCombat`,
  `SearchFovCycle` and `SearchFovTargets` in `CombatResponse` (declare attackers), `CycleResponse` and
  `EndStepResponse`. One log line: `force of vigor vial0 majority at <window>: N pitched cast(s) at a 0-counter Vial not
  eligible`.
* `test/unit/test_idea_quality_fov.cpp` (registered in `CMakeLists.txt`), four cases:
  * The predicate: the S11 shape of 1 up and 7 worse is refused; 1 up and 7 tied is allowed; 4/8 is refused and 5/8
    allowed; race-keys vs full order; degenerate inputs.
  * The Vial test: 0 counters, a charged Vial, a pair, pass.
  * The window: OFF picks the Vial, as today. ON with 1/8 or 4/8 gives pass, with 5/8 the Vial. A scope on another state
    is inert, `on=false` installs nothing, scopes are restored, and K=1 is inert.
  * A charged Vial is not gated, and a pair justified by another target is still picked.
* Not wired to a `heurarm` per-job arm, to avoid touching the shared `HeuristicArm.h` enum (a merge hotspot). Add
  `DUEL_FOV_VIAL0_MAJORITY` there at integration if the A/B wants a manifest lever.

**Validation plan (for the parent's build).**
1. Unit tests: `mtg-test -tc="idea-quality*"`.
2. Identity: flag OFF gives byte-identical smoke/duel batches (the scope installs nothing and `SearchFovTargets` takes
   the old path: `per_det` is empty and the skip is never evaluated).
3. Repro: S11__Merfolk__EE__01 with `MTG_DUEL_FOV_VIAL0_MAJORITY=1`, `stop_after_round` 3. Expect the r3 end-step
   window to pass, with the log line above, and no FoV at the Vial in r1 (seq 5) unless the r1 per-world split is a
   majority. Its keys (`8/0/8/46` vs `8/0/8/79`, no tier change) suggest clock gains in several worlds, so r1 may
   legitimately still cast. Also S11__EE__Merfolk__01 to the seq-10 round.
4. A/B: EE vs Merfolk, both seats, held-out seeds, flag ON vs OFF, win% (the USER's objective). Only EE-Merfolk moves
   (the only pairing with both Force of Vigor and Aether Vial).

---

## Questions for the USER

1. **FoV 0-counter Vial (FIX-QUEUE #18): adopt option (c)?** Built as `MTG_DUEL_FOV_VIAL0_MAJORITY`, default OFF.
   Evidence: S11__Merfolk__EE__01 r3, pass `8/0/8/9/-8000` vs cast `8/0/9/2/-5005`. One world moved the tier sum from 8
   to 9 while the clock sum fell from 9 to 2, and EE spent Force plus a pitch on a 0-counter Vial. EE lost both
   EE-Merfolk games in which it did this (three such casts). No A/B has been run yet (no CPU in this round). **My
   default: leave OFF until the EE-Merfolk A/B, then turn it ON if win% is >= OFF.**
2. **Generalise the reliability gate to the main vote's key 2 (Q1)?** Proposal: a candidate that spends a scarce card
   (cycling a Cyclone/Emrakul, a cycler with no Cyclone in hand, a Force or pitch, a Fireblast or Islet sacrifice) must
   be at least as good as the keeping rival in a strict majority of worlds to win a key-1 tie. The evidence is 8 set-11
   Cyclone games with blind or last-Cyclone cycles, plus S11__Cyclone__Merfolk__00 seq 62. The design fork: apply it
   always, or only when the keeper is not losing in most worlds (so a side that is behind can still gamble on a one-world
   out). **My default: only when not losing in most worlds; built OFF.** This overlaps the open USER question on vote key
   2 (s9fix-vote2 item 4), so one answer can settle both.
