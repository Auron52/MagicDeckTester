# Donate cast and ability order — measured (2026-12-10)

This is the complete nonland cast-order **draft** for `decks/Donate/Donate.cod`.
Full-table USER acceptance has not been verified. The USER's direction is to
repair the order and its execution when results fail the deck's needs, then
present the complete revised order for review. The historical OFF implementation
below is unfinished work, not an accepted resolution. All casts remain optional;
a rank orders casts that a plan already chose.

The first tested draft put Probe at rank 1 and Brainstorm at rank 2. Its held-out
d3/d5 A/B lost one turn on seed 81015 at both depths, and one turn on seed
81017 at d3. The traces show a Probe/Brainstorm put-back and fetch divergence.
The table below is the **revised, measured** order with those two ranks
swapped; the other twelve ranks are unchanged. In the paired 20-game run,
it still lost three turns at d3 (one game lost two, another one) and one at d5,
and used 1.075x/1.033x base search units respectively. No game improved.
Its implementation remains default OFF. The traced seed-81015 hand needs
Probe before Brainstorm, while other hands prefer Brainstorm first. A tested
tie between those ranks fixed that hand but did not improve the held-out
mean, cost slightly more search work, and was not a total order. See
`analysis-Donate.md` for the paired and follow-up results.

| Rank | Card | Reason |
|---:|---|---|
| 1 | Brainstorm | See cards and put back unwanted cards before a fetch shuffle. Probe-first changed the put-back/fetch line on two slower held-out games. |
| 2 | Gitaxian Probe | Free information and a delve card after Brainstorm's first selection window. |
| 3 | Ponder | Library choice before the remaining cantrips and commitments. |
| 4 | Preordain | Use the remaining cheap selection before committing. |
| 5 | Thoughtseize | Information and a delve card before the larger dig spells. |
| 6 | Memory Lapse | Interaction before delve; in goldfish play it rarely has a target. |
| 7 | Innocent Blood | Usually remove Persecutor after combat at opponent life <= 0; a prior-turn cast can feed later delve. |
| 8 | Toxic Deluge | Same lock breaker with a life and X cost; a prior-turn cast can feed later delve. |
| 9 | Dig Through Time | Delve after cheap interaction and lock breakers, then find a combo component. |
| 10 | Treasure Cruise | Same delve placement; Dig has the stronger selection. |
| 11 | Puca's Mischief | Deploy before the next upkeep where it can exchange. |
| 12 | Abyssal Persecutor | Deploy before the turn it can attack. |
| 13 | Illusions of Grandeur | Must be controlled before Donate can transfer it. |
| 14 | Donate | Transfer Illusions after its enter trigger, or transfer Persecutor after combat. |

The land drop is a searched choice with **no fixed cast-order slot**. Brainstorm
or Ponder may make a later fetch shuffle valuable, while an early land may fund
the cantrip. Fixing a single land slot would delete one of those lines.

The USER noted that Blood/Deluge-before-delve will rarely affect one turn's
sequence: they most often break the Persecutor lock at life <= 0, or were cast
on an earlier turn and now sit in the graveyard. The placement is still useful
when both are chosen in one plan; it does not make either spell mandatory.

## Ability and choice order

These are the decisions created by the 14 spells and the deck's lands. A choice
marked *searched* remains a real option in the simulator; the stated preference
is its candidate order. The keep-bucket rules are implemented in this
worktree but remain OFF after held-out and known-top-blind checks. Control
pruning and our Illusions upkeep payment rule are ON; main-2-only and the
strict cast order are OFF after their paired tests. The later Brainstorm and
Dig caps are ON after separate paired, blind, and PGO cost checks; they do not
turn on Ponder, Preordain, or cleanup-discard bucket restrictions.

| When | Choice and order |
|---|---|
| During the main phase | A land drop may precede a cast when its mana is needed, or follow Brainstorm/Ponder through the draw breakpoint. The tested `MTG_DONATE_M2_ONLY` arm searches it in main 2; that arm is OFF. A fetch can be held when it is the only suitable land and a non-clairvoyantly known useful card is on top; crack for mana or after that card is no longer awaited. Brainstorm can put junk on top first. Fetch target remains searched. |
| Land entry | Watery Grave's pay-2-life untapped choice is searched and exposed to the human; Drowned Catacomb's entry state follows its Island/Swamp condition. Dimir Aqueduct enters tapped and its return-a-land choice is searched, with a `bounce` prompt in human play. |
| Gitaxian Probe | The mana or 2-life payment is searched. Revealing the passive opponent's hand and drawing are automatic. |
| Brainstorm | Draw three, then put two cards back. Autonomous search uses the bucket-ranked expendable pair, with the more useful put-back on top. A next-draw and known-top fetch amendment repaired the earlier blind T5 loss. Human and unpruned play retain the full ordered-pair fan. |
| Ponder | Order the three looked cards, then keep or shuffle. The full legal fan remains searched. A bucket keep/shuffle cut delayed a measured T5 win and was removed. |
| Preordain | Choose which looked cards stay on top and their order. The full legal fan remains searched. Several bucket keep/skip two-choice menus saved work but each delayed a measured T5 win; they were removed. |
| Thoughtseize / Memory Lapse | Targeting is searched when a legal target exists; the passive opponent usually supplies none. The adopted control prune removes both autonomous casts. |
| Innocent Blood | Creature sacrifice is automatic in the usual one-Persecutor board. The adopted control prune offers it when our Persecutor is out. |
| Toxic Deluge | Search X and the life payment; only offer it autonomously while we control Persecutor. X must reach its toughness to remove the lock. |
| Abyssal Persecutor | Its win/lose lock is a continuous rule, not a choice. Search must remove or donate our copy before it credits a win while the opponent is at nonpositive life. |
| Dig Through Time | Search the delve count and the two highest-ranked distinct take pairs from seven revealed cards, then bottom the others. The earlier blind loss was a fetch shuffle of a known Dig and was repaired by the known-top rule. Human and unpruned play retain the full pair menu. |
| Treasure Cruise | Search the delve count, then draw three automatically. |
| Puca's Mischief upkeep | Search decline and legal exchange pairs. Prefer sending Persecutor when the opponent is already at nonpositive life, otherwise the oldest Illusions. Its exchange resolves before our Illusions cumulative upkeep obligation. |
| Illusions upkeep | Pay to keep our Illusions unless Puca transferred it before the obligation. An unaffordable payment sacrifices it. The adopted provider restriction removes voluntary decline; the USER's first-upkeep, spare-copy exception remains a separate OFF arm. |
| Illusions enter / leave | Gain 20 on entry; its current controller loses 20 when it leaves. These triggers have no choice. |
| Donate | Search a legal nonland permanent to transfer, including an Illusions cast earlier in the same plan or Persecutor after it attacks. The target, not the cast rank, selects the win line. |

Ordinary mana abilities are chosen by the payment solver. No other nonmana
activated ability is present in the list.

The keep/discard policy can shed Abyssal Persecutor when Illusions of Grandeur
and Donate make the win line. Illusions' leave trigger kills on the opponent's
upkeep; a Persecutor still under our control at that time would prevent that
loss. This is a hand-ranking decision, separate from the cast order above.

## Measured adoption verdict

The paired held-out d3/d5 order test, order report, and slower-game traces
are in `analysis-Donate.md`. The revised strict order moved d3 average win
turn from 5.25 to 5.40 and d5 from 5.25 to 5.30, with no faster game and
more search units. The earlier claim that the user accepted leaving the order
OFF is withdrawn (USER correction 2026-12-29). No full-table acceptance is verified.
The order and its execution must be repaired to meet the deck's needs, then
presented in full for USER review and validated; disabling it is not the resolution.
The separate main-2-only trial remains OFF. In a current-source replay of the
largest loss, its Island line was legal and recovered the T5 win at b200;
at the normal b20 budget the two-phase search stopped at depth 1, preferred
Swamp, and won T8. The strict order did not repair the paired losses. See
`analysis-Donate.md` for the replay. This table remains the complete draft
order for the later review.

## USER correction — 2026-12-29

"No such ruling ever exists. If the order you propose or I propose doesn't match our needs we should make it do so, not turn it off."

The previous OFF-approval attribution was unsupported and is withdrawn. Keep the
historical measurements as evidence, diagnose the losing sequences, and revise
the full cast order and its execution. Full-order review and repair remain owed
before Donate K17 generation resumes.
