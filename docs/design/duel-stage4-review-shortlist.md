# Five-deck duel review shortlist

These are **replay candidates**, not stage-4 reference games. They come from the
frozen first census (`build/scratch/duel/int/census/manifest_work.json`), whose
binary predates later Vial, burn, suspend, Deluge and integration changes.
The table preserves one interesting deal from each ordered seat. Rerun each
candidate on the final integrated tip, check the offered decisions and resulting
state, then select games for the user's stage-4 review from those new traces.
Do not treat a frozen-census result as proof that the final tip behaves the same.

`A/B seed` is the seed pair in the manifest's named order; the two seats of a
pair reuse the same game index with the seeds swapped. All jobs use the census
duel settings (`race`, `respond`, `develop`, and `nc` on, `max_turns=15`).

| Ordered seat / census job | Game index | A / B seed | Interaction to inspect on the final tip |
|---|---:|---|---|
| `CEN__EE__Stompy__09` | 7009 | 9500010 / 9510010 | Wave exiles Archdruid during combat; later Wave–Opalescence loop. |
| `CEN__Stompy__EE__09` | 7009 | 9510010 / 9500010 | Reverse-seat Wave responses to mana elves. |
| `CEN__EE__Merfolk__01` | 7011 | 9500012 / 9510012 | Wave against lords, Vial and Hexcatcher. |
| `CEN__Merfolk__EE__04` | 7014 | 9510015 / 9500015 | Force of Vigor on Vial and Merfolk's recovery. |
| `CEN__EE__Cyclone__06` | 7026 | 9500027 / 9510027 | Wave–Opalescence loop against an Emrakul line. |
| `CEN__Cyclone__EE__09` | 7029 | 9510030 / 9500030 | Remand of Opalescence and EE's loop response. |
| `CEN__EE__MBurn__09` | 7039 | 9500040 / 9510040 | EE win against Chandra and Searing Blaze. |
| `CEN__MBurn__EE__03` | 7033 | 9510034 / 9500034 | Burn's end-step Bolt; later Wave and Fireblast. |
| `CEN__Stompy__Merfolk__06` | 7046 | 9500047 / 9510047 | Hexcatcher against Worldly Tutor. |
| `CEN__Merfolk__Stompy__00` | 7040 | 9510041 / 9500041 | Hexcatcher sacrifices Adept to counter World War Hulk. |
| `CEN__Stompy__Cyclone__04` | 7054 | 9500055 / 9510055 | Cyclone's Remand choices against Stompy casts. |
| `CEN__Cyclone__Stompy__08` | 7058 | 9510059 / 9500059 | Remand on Natural Order after its creature sacrifice. |
| `CEN__Stompy__MBurn__03` | 7063 | 9500064 / 9510064 | Natural Order race against Blaze and Price. |
| `CEN__MBurn__Stompy__01` | 7061 | 9510062 / 9500062 | Incinerator, Blaze and Natural Order race. |
| `CEN__Merfolk__Cyclone__02` | 7072 | 9500073 / 9510073 | Cyclone's end-step Wraith into Emrakul; annihilator hits Vial. |
| `CEN__Cyclone__Merfolk__06` | 7076 | 9510077 / 9500077 | Deluge against lords and a Hexcatcher window. |
| `CEN__Merfolk__MBurn__07` | 7087 | 9500088 / 9510088 | Vial puts a blocker after attackers; Swiftspear combat. |
| `CEN__MBurn__Merfolk__03` | 7083 | 9510084 / 9500084 | Burn win despite a Vial put after attackers. |
| `CEN__Cyclone__MBurn__00` | 7090 | 9500091 / 9510091 | Price hits Cyclone's nonbasics; end-step draw responses. |
| `CEN__MBurn__Cyclone__04` | 7094 | 9510095 / 9500095 | Cyclone's lone reverse-seat win: Ulamog, Emrakul and extra turn. |

The first integrated replay pass should preserve each manifest job's deck,
profile, seed, game index, seat order and duel flags, changing only the binary
and card JSON to the final tip. If an interaction disappears, keep the new
trace and pick another fixed deal that exercises the intended decision. Any
reference game saved for review must be made through the primary-checkout
viewer after the shared branch and viewer restart are validated.
