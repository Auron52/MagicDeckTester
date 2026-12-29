# Creature Giving: ranked Crop Rotation trial

**Status (2026-12-29):** Staged behind default-OFF
`MTG_CG_CROP_ORDER`; build, targeted scenario, and paired validation
pending. The USER approved Q88–Q90 in the October cast-order review:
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

Validation: run the focused cast-order unit, the four scenario shapes,
then paired standard and 2HG games with this flag alone varied. Replay
any slower game at depth 8/unlimited budget before considering a
default-ON adoption. The unbuilt Orchard-drop-after-watchers question
remains a separate land-position issue.
