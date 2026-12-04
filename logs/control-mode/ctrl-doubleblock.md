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
