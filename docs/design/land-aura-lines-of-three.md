# Lines with three or more new land Auras: a payment the search does not see

Known gap, older than the Shrines work, left open 2027-01-01. Not being worked on.

## The gap

The enumeration asks a payment walk whether a line of casts can be paid. When the walk's first payment fails, a second pass (the line backtracker)
tries the other ways to tap. That second pass needs every permanent on the walk's scratch board to have its own number, and the land Auras a walk lays
down had none, so a line with two or more new land Auras never got it. The apply does, so it can pay lines that no menu offers.

Two Auras are fixed (`NumberWalkAura`, `src/ai/TurnSolver.cpp`): two Wild Growths and Sanctum of All over five lands is now offered. Three or more are
left as they were, at every budget.

## Why not all of them

In Eldrazi Displacer Flicker's combo turn the hand is 24-36 cards, 12 or more of them land Auras. Lines with three or more run to thousands per turn and
the second pass costs 10-20 ms each. With numbers for every Aura, d0 games gi 601, 775, 938 and 941 (`edf_regression_d0_s2002`) went from 37-91 s to
over 20 minutes; gi 775 did not finish in 1.5 h.

`AuraLineProvablyShort` (fixed order) already refuses the unpayable ones without a second pass. What is left is mostly payable, so a better refusal
does not help.

## What would close it

Use that same bound inside the backtracker, on the casts still to pay after each payment it tries (`RestBound`, `src/ai/LinePayProbe.cpp`, does not know
that an Aura's mana comes after the Aura). Wrong tappings would then be cut at once instead of being searched to the end. Afterwards drop the
`line_auras <= 2` test and time the four games above.
