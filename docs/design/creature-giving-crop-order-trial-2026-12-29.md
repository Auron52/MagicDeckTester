# Creature Giving: ranked Crop Rotation trial

**Status (2026-12-30):** USER-approved Q88–Q90 are implemented behind
default-ON `MTG_CG_CROP_ORDER`. The isolated and current-source paired
checks support adoption; the shared smoke gate and landing remain.
The October cast-order review approved:
deliver Crop at its ranked slot, prefer watchers before it when the line
pays either way, and place Sylvan Scrying before Crop.

The trial keeps the adopted `MTG_CG_ORDER` and changes only the three
approved positions. Sylvan Scrying moves from rank 6 to 5. Crop moves
from its rank-5-but-trailing sacrifice-land pass to rank 9, after the
rank-8 Suture Priest/Wardens and before Hunted Phantasm. It joins the
shared ordered-sacrifice cast path used by Shard Volley. A land drop
still precedes Crop for sacrifice choice; a payable Scrying may precede
the drop under the existing land-tutor rule. Enlightened Tutor and
Massacre Wurm retain their later positions.

The existing `MTG_BP_PUT_IN_HAND` site-10 battlefield-put breakpoint
already re-solves after a Crop Rotation fetch. Its empty hand snapshot
allows previously held Birds or a watcher to become payable from the
fetched untapped land. This trial reuses that breakpoint; it adds no
new acquisition class or mana projection. The specific historical
land→Crop→Birds, watcher→Crop→Phantasm, Crop→Enlightened Tutor, and
Crop→Massacre Wurm lines require a real scenario check after building.

The isolated focused unit passed 14 assertions. In 1,000 standard and
500 2HG paired games, the approved order had 5 faster / 5 slower
standard and 4 faster / 5 slower 2HG results, losing one net turn in
each format. Eight of ten slower games tied at depth 8 with unlimited
budget. Standard gi300 and gi598 still lost a turn with known future
draws; both tied under `MTG_NC_SEARCH=1` at the same depth and budget.
The full trace and verdict are in the October Creature Giving draft.
The current-source build and focused unit passed (14/14 assertions).
On 1,000 standard / 500 2HG matched games, the approved order had two
faster and one slower game in each format, saving one net turn in each.
Work ratios were 0.989 standard / 0.997 2HG and CPU ratios were 0.994 /
0.979. Both slower games tied at depth 8 with unlimited budget:
standard gi892 T4/T4 and 2HG gi495 T5/T5 (inherited/approved). In the
standard shipped-setting trace, the inherited line cast Enlightened
Tutor before Crop Rotation shuffled the library and drew a useful
Hunted Phantasm; the approved line preserves Tutor after the shuffle.
That explains the transient T4/T5 search result without justifying a
reversal of the USER's shuffle rule. The unbuilt
Orchard-drop-after-watchers question remains a separate land-position
issue.
