# Mill: complete current-list cast-order proposal

**Status:** USER approved the complete revised action order on 2026-12-29.
An isolated default-OFF trial (`MTG_MILL_REVIEWED_ORDER`) stages the cast
slots, late Visions, Crab-before-land preference, held-fetch timing, and
searched Fractured Sanity cycling. It also offers Oboro self-bounce with a
land in hand, retaining the early landfall line. It is not yet validated or
adopted. The focused order and cycle-to-Visions tests passed (48/48
assertions). The filtered 300-standard / 150-2HG paired pilot improved net
win turns but had 12 slower games and used 47% / 33% more work; nine
slower pairs recovered at exact depth 8, while three pairs were not
completed because the full-order cost already blocks adoption.
The CPU diagnosis can set `MTG_MILL_REVIEWED_PARTS` in a separate process:
bit 1 is the cast ranks, bit 2 the Crab/land and Oboro timing, and bit 4 searched
Fractured Sanity cycling. The default value 7 retains the complete
approved trial; zero isolates the inherited behavior while the order
flag is on. This is an ablation control, not adoption of a partial order.
The same-plan cycle seed still resolves after its casts; the trial offers and
prioritizes a standalone cycle followed by a breakpoint re-solve, which can
cast Visions on the post-cycle board. The focused scenario confirms that
sequence.

The approved table has a single late Visions of Beyond slot, the land and
nonmana abilities below, and Fractured Sanity cycling before Visions. The
order remains unvalidated. The current
60-card goldfish list has eleven distinct nonland names. This proposal
supersedes the provisional 2026-10-14 draft, which predated card coverage,
the dedicated `MillProvider`, the fifty-deck passive opponent pool, and
opponent-turn free Archive Trap casts. Those features are documented in
`docs/design/analysis-mill.md`.

| Position | Action | Reason and condition |
|---:|---|---|
| 1 | Cast Ruin Crab | Its landfall trigger mills each opponent, including both 2HG heads. Put it on the battlefield before a land entry whenever it can be paid without this turn's drop. |
| 2 | Cast Hedron Crab | Its landfall mills the chosen player. This distinct tie-break follows Ruin Crab; target selection remains searched. |
| Land | Play this turn's land | Prefer after the Crabs that can be paid already, so the entry triggers them. Also offer land first when it funds a Crab or another cast. Preserve the existing fetch hold and fetched-target search; a fetch entry is a separate landfall event. |
| Fetch | Activate a held Polluted Delta or Scalding Tarn | Prefer after the Crabs so the fetched land gives another landfall trigger. Crack earlier when its mana, Drowned Catacomb condition, or a certified win requires it; hold remains a searched choice. Pay one life and choose the fetched land through the existing policy. |
| Oboro | Activate Oboro's {1} self-bounce | Prefer after its current mana is used and before a remaining land drop can replay it for another landfall. Keep the searched before-Crab option when it reserves a later entry; do not impose a fixed bounce. |
| 3 | Cast Glimpse the Unthinkable | Two-mana fixed mill, before threshold-sensitive Visions and Surgical. |
| 4 | Cast Fractured Sanity | Three-mana fixed mill. The search chooses cast versus cycle. |
| 5 | Cast Archive Trap at its main-phase cost | Its fixed mill can enable Visions and Surgical. When the opponent searches, its free cast is offered in that opponent-turn window and is not delayed to this main-phase rank. |
| Cycle | Cycle Fractured Sanity for {1}{U} | Alternative to casting it: draw one and mill each opponent four. Prefer before Visions, as the USER directed. Its draw reopens the plan, rather than being forced into a cast rank. |
| 6 | Cast Visions of Beyond | One late slot, as the USER requested. Earlier mill can reach its 20-card threshold, and its draw opens a breakpoint for the new cards, so no early duplicate slot is needed. |
| 7 | Cast Surgical Extraction | Earlier mill supplies legal graveyard targets. Keep the provider's deferred target choice and life-payment rule; with Tasha in hand that choice accounts for printed mana values. Surgical removes its graveyard target, so Visions precedes it at a threshold of exactly 20. |
| 8 | Cast Tasha's Hideous Laughter | Exiles rather than mills, so it does not feed Visions or Surgical. Surgical before Tasha can remove names from the library first; the search still chooses the best payable set. |
| 9 | Cast Fatal Push | Goldfish inert; `MillProvider::NeverCast` excludes it from autonomous plans. This distinct trailing slot is for a complete list. |
| 10 | Cast Drown in the Loch | Goldfish inert under the passive opponent. |
| 11 | Cast Counterspell | Goldfish inert under the passive opponent. |

The land row covers Island, Watery Grave, Swamp, Darkslick Shores,
Drowned Catacomb, Oboro, Palace in the Clouds, Scalding Tarn, and
Polluted Delta. These names share a timing slot; their mana, fetch,
and bounce decisions remain distinct and searched as described above.

The free Archive Trap on an opponent-search turn has its own searched
opponent-turn cast window and is taken there before the next main-phase
row. Ordinary land taps are mana-payment choices when a cost is paid,
not fixed actions in this order. Preserve Oboro's full menu, including
before a Crab arrives: an earlier bounce can reserve a later land entry.
Do not turn the table into a single greedy land sequence. The
land-before/after-Crab choice needs a searched timing option.
All casts are in the deck's single main phase. Distinct trailing ranks
keep the never-cast cards in the full review surface while the existing
`NeverCast` policy stays in force.

Validate the complete USER-approved proposal behind the default-OFF Mill
flag. Pin both land positions, the threshold
behavior at exactly 20, free opponent-turn Archive Trap, Surgical's deferred
target, Fractured Sanity cycling and Oboro bounce. Measure paired
standard and 2HG play with only the order flag varied, replay slower
games at depth 8/unlimited budget, and run the scoped oracle and viewer
checks. Keep the arm off if the complete order loses at the shipped
setting.

## Component attribution (50 standard + 50 2HG paired games)

`MTG_MILL_REVIEWED_PARTS=0` with the order flag on was byte-identical
to the inherited off arm in both cells. Mask 7 reproduced the original
complete pilot's digests and work units in both cells. Thus the
measurement switch preserves both endpoints.

| Mask | Component | Standard work vs inherited | 2HG work vs inherited | Faster / slower games (standard; 2HG) |
|---:|---|---:|---:|---|
| 1 | Cast ranks | 0.996x | 0.966x | 4 / 1; 0 / 0 |
| 2 | Crab/land and Oboro timing | 1.032x | 1.056x | 0 / 1; 0 / 1 |
| 4 | Searched Fractured Sanity cycling | 1.537x | 1.661x | 4 / 2; 0 / 0 |
| 7 | Complete order | 1.628x | 1.499x | 10 / 3; 0 / 2 |

Searched cycling accounts for most of the extra work. The complete
order's other components interact with it, so the ratios do not add.
These 100 games attribute cost; they do not validate a partial order.
The full order stays OFF while its cycling search is made cheaper and
the slower pilot games are checked at exact depth.

The mask-4 traces initially seemed to show a Visions-before-cycle
inversion in 2HG gi39. The full trace shows Visions **drew** Fractured
Sanity, so that cycle was unavailable before Visions and the line does
not violate the USER's preference. The engine's same-plan cycle seed
does execute after its casts, which leaves a possible wrong-order
shape when both cards are already held. A trial filter removes only a
same-plan Visions cast plus Fractured cycle; it applies before
subdecision axes and at the final plan list. The standalone cycle
remains available and re-solves. In the first 50 standard and 50 2HG
games, the filter moved no win turn, changed three standard play
digests, and reduced work from 2,497,825 to 2,388,389 standard and
2,743,254 to 2,638,544 2HG. This is still a prototype; the larger
paired pilot below checks its measured effect without resolving the
remaining cycling cost.
On the original 300-standard / 150-2HG pilot seeds, the filter changed
four standard and two 2HG play digests versus the unfiltered full order,
with **every win turn unchanged**. Work fell 15,157,219 to 14,527,519
standard (4.2%) and 6,945,365 to 6,651,817 2HG (4.2%). Against the
inherited arm the filtered full order remains 29 faster / 9 slower
standard and 10 faster / 3 slower 2HG. Its total work remains 1.472x /
1.327x the inherited arm, so the larger cycling cost is unresolved.
The old 24-job exact replay was stopped after five jobs when the
filter was introduced. The filtered full-window arm's replacement
24-job exact replay completed 20 jobs (nine off/on pairs) without a
persistent slower pair. Four exceptionally expensive jobs were stopped
and kept resumable. The full-window arm's 1.472x / 1.327x work ratios
already block its adoption.

### Narrower cycling window diagnosis

The cycle seed is needed to put an already-held Fractured Sanity cycle
before an already-held Visions cast. When either card is absent, the
in-window legacy cycle policy can run without reversing those two
actions. A diagnostic prototype searched the cycle only while both cards
were held and attempted to restore the legacy policy outside that window.
This tested the highest-priority cycle-before-Visions relation, but the
approved table also puts cycling before Surgical and Tasha. The prototype
would need that relation checked before it could represent the complete
order.

In a first 50-standard / 50-2HG paired probe, the narrower window used
1.153x / 1.451x the inherited work, versus 1.556x / 1.442x for the
filtered full-window arm on the same seeds. Standard improved three
total turns versus inherited, but gave back five of the full-window
arm's eight-turn gain; 2HG remained one turn slower than inherited.
This window did not solve the 2HG cost or the shipped-setting loss.
Its focused test also found a Visions-only plan still cycled Fractured
Sanity after the Visions cast despite the attempted pre-cast window
freeze. The prototype was discarded; no dynamic-window code is in this
branch. The 2HG loss (gi40) first
diverges at turn two: the inherited line plays Darkslick Shores, while
the reviewed trial plays Oboro and bounces it after using the land
drop. It repeats that bounce on turn three, delaying the mana and draw
sequence. The full-window arm also loses that seed at shipped settings;
its exact-depth order job was one of the four expensive jobs stopped
for the CPU diagnosis.
