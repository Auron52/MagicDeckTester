# ctrl-doubleblock: gang blocks in control-mode blocking (2026-12-03/04)

Branch `wip/ctrl-doubleblock` (off feature/control-mode 3ecd4fb5d): `04a88b100` gang blocks, `90b03b00b` the
threat-test fix, design addendum "Gang blocks" at the end of docs/design/control-scoring-mode.md 5.6.1. A measurement
candidate, NOT adopted. USER rulings: see the handoff file beside this one (verbatim).

## Rule as built
RulePlan step 2b: each still-unblocked attacker, most valuable first, takes the SMALLEST k in 2..4 of remaining legal
blockers that kills it with value lost <= its value (least lost, then smallest total). ResolveBlock = the combat
core's ordering. Identical blockers folded; <= 1,024 resolved sets per attacker per call. Threatened(): a gang
threatens only where no single blocker would take the attacker in steps 1-2. Gated on ctrl_block != 0.

## Unit tests
Final binary: ctrl_block 51/51, full suite 4,425/4,425 PASS.

## Census (arm (a): rule + hold, cap none, bodies, v4 frozen PGO binary vs the gang binary at 90b03b00b)
60 EE games (Hinata 20 on the gang binary: it costs ~2x per game as a Release build) x 10 gauntlet seeds; targets
hinata, creature_giving, stuffy; random controls stompy, burn, antilife. 5,061 paired cells. Raw: 
build/scratch/ctrl-doubleblock/census/{census.txt,census.json}. dK = gauntlet kill round new - v4 (unwon 16; + is
slower for the gauntlet). E lower is better for EE, so dE_d + is worse for EE.

```
GOLDFISH IDENTITY (ctrl_block 0): 275 / 275 games identical (wt + digest)

PER-CELL CENSUS (arm (a): rule + hold, cap none, bodies; 60 EE games x 10 gauntlet seeds, Hinata 20 EE games for the gang binary; cells in both runs only, 530 v4-only cells skipped)
deck              cells  moved  combats    gangs  gang_cmb  gangcell   holds4   holdsN 1stAtk 1stBlk 1stOth     dK mean (se)
creature_giving    1045    414     5695       37        37        37      206      704    287    127      0  +0.047 (0.014)
hinata              692      0     6892        0         0         0        0        0      0      0      0  +0.000 (0.000)
stuffy              923    434     9291       32        32        26      748     1024    260     26    148  -0.077 (0.043)
antilife            728      0     4159        0         0         0      109      109      0      0      0  +0.000 (0.000)
burn                936      9     7075        0         0         0      825      835      6      0      3  +0.012 (0.007)
stompy              737     93     6891       42        42        42       45       52     28     27     38  +0.000 (0.003)
ALL                5061    950    40003      111       111       105     1933     2724    581    180    189  -0.002 (0.009)
v4 multi-blocked attackers (menace chump pairs, by name): 71; real-game combats with a declaration v4 39988 / new 40003; attack declarations v4 39988 / new 40003
columns: moved = cells whose game digest differs; combats = real-game declare-blockers steps (new binary); gangs = attackers blocked by 2+ (new); gang_cmb = combats with one; gangcell = cells with one; holds4/N = attack declarations where the hold-back held something; 1stAtk/1stBlk = moved cells whose first differing [ctrl-inject] line is an attack (hold-back) / block declaration; dK = kill-round delta new - v4 (unwon = 16)

E (chain form, H 12), per gauntlet deck, paired by EE game:
  E_hinata           v4 5.3100  dE_d +0.0000 (se 0.0000)  EE games 20, moved 0
  E_creature_giving  v4 6.0467  dE_d -0.0400 (se 0.0104)  EE games 60, moved 12
  E_stuffy           v4 5.4367  dE_d +0.0600 (se 0.0214)  EE games 60, moved 15
  E_stompy           v4 5.8700  dE_d -0.0033 (se 0.0075)  EE games 60, moved 5
  E_burn             v4 5.4800  dE_d +0.0033 (se 0.0033)  EE games 60, moved 1
  E_antilife         v4 6.1800  dE_d +0.0000 (se 0.0000)  EE games 60, moved 0
  target decks mean dE_d +0.0067 (se 0.0079); control decks +0.0000 (se 0.0027)
  full-gauntlet E (65 decks, equal weight) moves by sum(dE_d)/65 over the decks that move; from these 6: +0.0003 (se 0.0004), if the other 59 do not move

E (prefix form, H 12), per gauntlet deck, paired by EE game:
  E_hinata           v4 5.6700  dE_d +0.0000 (se 0.0000)  EE games 20, moved 0
  E_creature_giving  v4 6.1200  dE_d -0.0367 (se 0.0101)  EE games 60, moved 11
  E_stuffy           v4 5.6800  dE_d +0.0500 (se 0.0169)  EE games 60, moved 14
  E_stompy           v4 6.0100  dE_d +0.0033 (se 0.0033)  EE games 60, moved 1
  E_burn             v4 5.7533  dE_d +0.0033 (se 0.0033)  EE games 60, moved 1
  E_antilife         v4 6.2400  dE_d +0.0000 (se 0.0000)  EE games 60, moved 0
  target decks mean dE_d +0.0044 (se 0.0066); control decks +0.0022 (se 0.0016)
  full-gauntlet E (65 decks, equal weight) moves by sum(dE_d)/65 over the decks that move; from these 6: +0.0003 (se 0.0003), if the other 59 do not move
```

## Reading
* Gang blocks are rare: 111 of 40,003 real-game combats (0.28%), in 105 cells; Hinata none at all (its gifted
  spirits never form a qualifying gang against Hinata's attackers in 6,892 combats).
* Creature Giving moves most usefully: 414 of 1,045 cells moved, mostly via the hold-back (holds 206 -> 704,
  287 first divergences at an attack, 127 at a block); the gauntlet slows +0.047 rounds (se 0.014); EE's E_d
  -0.040 (se 0.010) chain form.
* Stuffy Doll goes the other way: 434 of 923 moved, holds 748 -> 1,024, the gauntlet kills FASTER -0.077 (se 0.043),
  E_d +0.060 (se 0.021) chain form (worse for EE). NOT root-caused. Leads: more hold-backs reach a later, bigger
  swing; Stuffy Doll is an indestructible reflector, so the defender's gang on a reflector is checked only against
  stopped damage.
* Controls: stompy 93 moved, 42 gangs, dK 0.000; burn 9 moved; antilife 0.
* Full gauntlet E: these six decks move it +0.0003 (se 0.0004) in both forms if the other 59 decks do not move.
  Effectively zero for EE, as the USER expected.
* Goldfish identity (ctrl_block 0): 275 / 275 games identical (wt + digest) to v4.
* The literal first build (Threatened = any qualifying gang, commit 04a88b100), partial: Stuffy 129 of 220 cells
  moved, holds 293 -> 399, dK -0.695 (se 0.147); Hinata 0 of 541. Its defect and the fix are in the design addendum.

## Open USER question
A gang that loses some of its blockers (lost <= attacker's value) still threatens, while a single even trade does
not. Should a gang threaten only when none of its blockers die? Default kept: as built.

## Root cause of the census movements (2026-12-04, ctrl-gang-rootcause)

Tools and traces: `build/scratch/ctrl-gang-rootcause/` (`cells.py <deck>` per-cell paired detail + clustering,
`show.py <job> <gi>` the [ctrl-inject] lines side by side, `edecomp.py` E by gauntlet seed, `consist.py` threat vs
actual block, `holds.py` holds / threats / gangs by card, `t1/` full game traces of two Stuffy cells on both binaries,
`MTG_CTRL_HOLD_TRACE=1`).

**The cell-level se overstated the Stuffy effect.** 60 EE schedules share a gauntlet game until their first different
injection, so one divergence is copied into many cells. Stuffy's 923 cells are 303 distinct game pairs (164 moved).
dK -0.077: naive se 0.043, **cluster-robust se 0.086** (one cluster per distinct game pair, itself still optimistic:
gi 4's three clusters are one divergence). By gauntlet seed, dK sums: gi 4 **-82** (28 cells, v4 unwon -> new kill
on round 13), gi 0 -24, gi 1 +24, gi 9 +9, the rest ~0. Creature Giving: 183 game pairs, dK +0.047, cluster se 0.018.

**Stuffy dK (gi 4, gi 0): a search butterfly, not a combat decision.** The first differing decision in the gi 4 game
(`t1/`, stuffy__04bcaf4bc2__c15 gi 4) is the gauntlet's OWN main 2 on round 7 (v4: Loran's Escape + Chain Reaction;
new: Chain Reaction alone), on a board with NO creature on either side. The gauntlet's search plays the defender's
block rule and the hold-back inside its rollouts (by design, 5.6: "the playout must block"), so a changed rule changes
the leaf values of any line whose future holds a combat, and a different line follows. 147 of the 434 moved Stuffy
cells part this way (no differing attack/block line before the outcome differs); they carry dK -112 of the -71 total,
and none of it reaches E (both outcomes are past the E horizon: gi 4 contributes -0.003 of the +0.060).

**Stuffy E (+0.060, worse for EE): gauntlet game gi 1, round 4.** `edecomp.py`: gi 1 alone is +0.053 (chain), gi 9
+0.010. Board (cells f26a291ee8 / 9302b2feaf, gi 1): Screaming Nemesis (3/3 haste reflector) and Nomads en-Kor
enchanted with Guilty Conscience (the Blasphemous Act combo piece) against three 1/1 Forbidden Orchard spirits.
* v4: nothing threatens Nemesis (no single spirit kills it); the gauntlet's search sends Nomads with Nemesis, the rule
  trades a spirit for Nomads (step 2), and the combo piece is gone.
* new: the three spirits are a qualifying gang on Nemesis (it kills all three: lost 6 <= its value 6; it reflects 3,
  equal to the 3 the block stops), so Nemesis is threatened, the clock does not pay (`[ctrl-hold] T4 ... cands
  Screaming Nemesis(3/3) | threatened 1 | proj [1 sent, 1 lost, 0 thr] ... HOLD`), and with Nemesis home the search's
  Guilty-Conscience hold (step 9c, a searched branch) keeps Nomads home too: attacking alone it would only trade.
  Round 5: Blasphemous Act through Guilty Conscience kills from 18 (opp -9) where EE does not interfere (f26a:
  v4 never kills, new kills round 5); where EE answers it the game drags (9302: v4 9, new unwon).
So the gauntlet got faster because a gang threat that loses ALL its blockers (three spirits for a reflector, the
asymmetry of the USER's open question) kept its combo creature out of a trade it had been making. The hold is
consistent with the rule (the rule really would gang-block Nemesis); it is the definition of a threat that moves.

**Creature Giving: a modelling defect, rampage was inert.** All of the hold increase is one card: Varchild's
War-Riders (3/4 trample, rampage 1, cumulative upkeep gives the opponent 1/1 Survivors) held 107 -> 673; Essence
Warden / Suture Priest / Soul Warden moved by <= 10 each; all 37 gang blocks were on War-Riders. Rampage 1 gives it
+1/+1 per blocker beyond the first (CR 702.23), so k 1/1 Survivors deal k to a (3+k-1)/(4+k-1): **no gang of tokens
can ever kill it**. The engine kept `Keyword::Rampage` as an inert tag ("provably inert vs the passive opponent: it
never blocks"), a premise ctrl_block breaks: the gang rule killed War-Riders in 37 real combats and the threat test
held it 566 extra times. So the hold-backs were NOT justified by blocks that would really happen; Creature Giving's
"gauntlet slower" (+0.047) and E -0.040 are the defect. E by seed: gi 4 -0.023, gi 7 -0.010, gi 6 -0.007; gi 7's 115
cells part at a BLOCK on round 2 (a search butterfly: the rollouts' wrong War-Riders gangs).
**Fixed** (this branch): `ctrlblock::RampageOf`; the combat core pumps a rampager as blockers are declared
(`ApplyRampage`, Combat.cpp; until end of turn); `ResolveBlock` / `BestGang` resolve a gang with the pump (and the
k-bound accounts for it); RulePlan's lethal-incoming count adds it for a gang-blocked trampler. Two unit cases
(War-Riders vs four 1/1s: survives as 6/7, kills four, tramples 2, never threatened; 600 random rampage gangs
cross-checked against the combat core).

**Other "inert because the opponent never blocks" premises ctrl_block breaks** (pre-existing, single blocks already
reach them; NOT fixed here, owed): Umbra armor (Accomplished Alchemist Crab Umbra; Auras Hyena / Lion / Spider Umbra;
Bruna Indrik Umbra), Regenerate (Ezuri, Krosan Warchief, Golgari Grave-Troll, Deathbellow Raider, Dimir House Guard),
Fear (Dimir House Guard, Shriekmaw: blocking legality). Rampage was the only one that reads the NUMBER of blockers.

**Threat test vs the rule's team plan (a design question, not changed).** `Threatened()` asks each attacker against
ALL legal blockers; the rule then spends blockers once, most valuable attacker first. Gangs widen this over-count: a
pool of k tokens threatens every attacker of toughness <= k. Real-game evidence (`consist.py`, threatened attackers
that attacked anyway because the clock paid): Stuffy new 35 of 73 were then not blocked at all (v4 7 of 8), e.g. gi 9
round 5: two spirits threaten both Shaman en-Kor and Spiteful Sliver; the rule gangs the Sliver and Shaman walks in;
Stompy 106 of 322 unblocked (v4 47 of 211). When the clock does NOT pay, both are held though only one could be
gang-blocked.

## Measurement (2026-12-04; rampage fix `ad3a3cdb3` built, units ctrl_block 53/53, full 4,427/4,427)
Arms on the census cells: `fix` = rampage fix, default threat (Creature Giving only: no other deck holds rampage);
`lossl` = rampage fix + `MTG_CTRL_GANG_LOSSLESS=1` (Creature Giving, Stuffy, Stompy). `cur` = census gang binary
(90b03b00b). Full table: `logs/control-mode/gang-rootcause/measure.txt` (+ `.json`); dK se naive / cluster-robust.
* **Creature Giving, rampage fix vs v4: 5 of 1,045 cells move, holds 209 vs 206, gangs 1, dK +0.000, E 0.000.** The
  whole census movement (+0.047 dK, -0.040 E) was the rampage defect; fix vs cur: dK -0.047 (0.014), E +0.040 (0.010).
* **Lossless gang threat** (vs v4 / vs cur; E chain form, + worse for EE):
  * Creature Giving (with the fix): holds 207; dK +0.001 / -0.046; E -0.003 (0.003) / +0.037 (0.010).
  * Stuffy: holds 693 (v4 748, cur 1,024); gang blocks 184 (cur 32: fewer holds -> lossy gangs now happen in combat);
    dK -0.004 (cluster se 0.092) / +0.073 (0.094); E chain -0.007 (0.045) / -0.067 (0.032); prefix -0.043 (0.034) /
    -0.093 (0.024). Lossless takes Stuffy's E back to v4 (and better than cur).
  * Stompy: holds 50 (v4 45, cur 52); dK +0.004 (0.004) / +0.004 (0.003); E -0.007 (0.008) / -0.003 (0.003).
* Not adopted: the default stays as built; the USER decides (open question above).
