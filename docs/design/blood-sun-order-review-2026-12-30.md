# Blood Sun: complete current-list action-order proposal

**Status:** agent draft for USER review. This is not implemented or
validated. It covers all ten distinct nonland names and ten land names in
`decks/Blood Sun/Blood Sun.cod`. The existing Blood Sun provider's tutor
targets, Revelation packages, Lotus sacrifice choices, land-drop limits,
and extra-turn bridge remain searched or governed by their current rules.
The order below applies to actions the search has chosen, not every card
that is payable.

The current `--cast-order-report` routes to `BloodSunProvider` but gives
both Eldrazi the generic creature rank 10 and ties every other nonland
at rank 20. That report does not express the setup sequence below.
Blood Sun's own entry draw is implemented as a separate breakpoint even
though the generic report labels the deck as having no cantrip.

| Preferred position | Action | Timing and reason |
|---:|---|---|
| Land | Play a coloured land when it funds an earlier cast | Blooming Marsh, Copperline Gorge, Graven Cairns, City of Brass, Overgrown Tomb, Golgari Rot Farm, and Rakdos Carnarium can establish the colours for Fastbond, Blood Sun, or a tutor. Keep the choice of land and whether to hold a drop searched. |
| 1 | Cast Fastbond | First extra-drop enabler under the USER's existing acceleration preference. Each later land play pays its life cost and remains a separate choice. |
| 2 | Cast Exploration | Adds one land drop. Move a land earlier if it is needed to pay the green cost. |
| 3 | Cast Blood Sun | Draws a card and removes land nonmana abilities. Prefer it before a Lotus Vale, Lotus Field, Scorched Ruins, or bounce-land drop when already payable; its draw opens a new decision point. |
| 4 | Cast Burgeoning | Its benefit starts on an opponent land play, so it follows immediate same-turn acceleration when the whole line pays. Its triggered land choice is separate. |
| 5 | Transmute Dimir Machinations | Finds a missing mana-value-three piece such as Blood Sun or Grim Tutor. The search retains the existing target policy. Hardcasting the spell is a trailing alternative when useful. |
| 6 | Cast Grim Tutor | Fetches a missing combo piece, with its three-life payment. It may have to precede Blood Sun if it is the way to find Sun. |
| 7 | Cast Diabolic Revelation | Search for its selected package after the mana and land setup; X and package remain searched. The tutored cards reopen the plan. |
| 8 | Cast Time Warp | Take an extra land-playing turn after securing the setup or Revelation package. The existing first-main/second-main bridge still applies. |
| 9 | Cast Emrakul, the Aeons Torn | Extra turn plus primary attack finisher. A Revelation package may supply it. |
| 10 | Cast Ulamog, the Ceaseless Hunger | Alternative payoff; its cast-trigger targets and later attack stay separate choices. |

After Blood Sun is on the battlefield, Lotus Vale, Lotus Field, and
Scorched Ruins can be played without their printed entry sacrifice; the
two bounce lands no longer return a land. Before Sun, their drawbacks
remain real and the provider's existing pruning and exact payment rules
apply. The rank should never force a sacrifice land ahead of Sun merely
because it produces more mana. Conversely, a safe land can move before
Sun to pay its `{2}{R}` cost. The land row also covers all ten current
names: **Lotus Vale, Scorched Ruins, Golgari Rot Farm, Rakdos Carnarium,
Blooming Marsh, Copperline Gorge, Graven Cairns, Lotus Field, City of
Brass, and Overgrown Tomb**.

The proposed tutor order expresses the distinct roles of the three
spells, rather than a claim that all three should be cast in one turn.
Dimir Machinations can get Sun or Grim, Grim can get any missing piece,
and Revelation can get several. The USER has already specified target
and package preferences in `docs/design/analysis-Blood Sun.md`; those
preferences are not replaced by this cast sequence. If a selected
tutor is needed to find Sun, it must resolve before Sun regardless of
its preferred position. A cast or tutor draw opens a new plan.

**Review points:** Fastbond and Exploration before an already payable
Blood Sun; Burgeoning after Sun; transmute before Grim; Revelation before
Time Warp; and Emrakul before Ulamog. These positions need explicit USER
review, followed by a deck-only implementation and paired standard/2HG
validation.
