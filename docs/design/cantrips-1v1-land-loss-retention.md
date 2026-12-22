# Cantrips retention after land destruction in 1v1

Deferred until the active-opponent implementation can exercise these states.
The separate `control-mode` branch belongs to another agent and is unchanged.

The user clarified on 2026-12-22:

> The cost of our threats was the purpose of the mana floor. And, to be fair,
> we aren't likely accumulating 20 damage very quickly with 2 mana either.

> I suppose in 1v1 we should make an exception when our lands are being destroyed
> and we are almost lethal, but that isn't a case we have in goldfishing.

Goldfishing retains one threat and three total mana across battlefield and
retained hand. Once a native threat is legally paid for, the current native
Cantrips cards do not reduce the battlefield's total mana capacity below three.
The old Ring regression fixture directly staged Guttersnipe with two lands;
its failed assertions are preserved but do not justify a goldfish exception.

For 1v1, first construct a legal paid-threat history followed by actual enemy
land destruction. Test a near-lethal line in which retaining a replacement land
instead of useful fuel prevents a win. An exception should compare the immediate
winning opportunity with retaining enough mana to rebuild; it must account for
opponent interaction, legal targets, damage prevention, and self-loss before
calling a line guaranteed. Define the predicate and measure it in that mode.
Do not reuse goldfish-only response certificates without revalidation.

Required follow-up evidence: actual payment and land-loss transitions, retained
small-hand menus with the exception enabled and disabled, a winning replay,
nonlethal controls that still rebuild mana, and active-opponent validation. No
1v1 exception has been implemented or qualified by this document.
