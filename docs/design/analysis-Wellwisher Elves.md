# Analysis ledger -- Wellwisher Elves

Deck: `decks/Wellwisher Elves/Wellwisher Elves.cod` (60 main, mono-G, 18 Forest). Started 2026-12-06.
Named by the USER 2026-12-06 ("Wellwisher Elves"; the deck owner likes lifegain, so at least one or two
lifegain cards are likely to stay). Work tree: `.claude/worktrees/wellwisher-elves` on `wip/wellwisher-elves`
(base origin 2d10f49f5).

Sibling list: `decks/Elves` (analysis-Elves.md). Shared core: Archdruid, Priest of Titania, Llanowar,
Clancaller, Joraga Warcaller, Genesis Wave, Ezuri, Wirewood Lodge, Taunting Elf, Allosaurus Shepherd.
This list adds 4 Imperious Perfect, 4 Wellwisher, Dwynen, Pelt Collector, Reclamation Sage, Fyndhorn Elves;
drops Brigade, Leaf-Crowned Visionary, Crossroads, Magistrate, Marwyn, Cavern.
Sideboard (4 Elvish Visionary, 1 Gladecover Scout) is UNREACHABLE (no wish) and not scanned.

## Stage 1 -- coverage (2026-12-06)

Missing (3): Imperious Perfect, Dwynen Gilt-Leaf Daen, Pelt Collector. Every other card full (from Elves /
SelesnyaLifegain / Stompy). No fetchlands. Inherited disclosures: Taunting Elf lure (USER-APPROVED);
Reclamation Sage ETB unmodelled (inert here: no artifact/enchantment on either side in this list);
Wellwisher x Wirewood Lodge second activation DEFERRED (see the card's note); Shepherd uncounterable/Dinosaur.
Goldfish note: nothing in this list READS life, so Wellwisher's / Dwynen's lifegain scores nothing in a goldfish.

## Provider design (USER 2026-12-06)

USER, verbatim: "There might be some logic in common with the other elf deck. I'll let you figure out how best to
reuse that. Maybe it would be preferable to have some shared baseline code rather than just inheriting one from the
other. That way it would be obvious if you are changing both. The shared baseline could either be a parent class
they share or shared functions, whatever you find more useful."
Plan: ElvesBaseProvider (shared, today's ElvesProvider logic) <- ElvesProvider (thin) and WellwisherElvesProvider
(thin, own signature). Refactor must be byte-identical for Elves.

## Stage 2 -- implementation

(in progress)
