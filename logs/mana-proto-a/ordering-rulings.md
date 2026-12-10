# USER rulings on the ordering cases (report §9.4), 2026-12-10

These rulings replace the §9.4 proposals. The USER's words are quoted verbatim. Nothing is encoded yet.

## The general rule
The ideal order is ENFORCED, not searched. Fallbacks are tried only when the ideal order fails to pay, and only under their stated condition.
- "If there are ordering issues I think we can take those up explictly. I don't want to search every order."
- "If we require a different order under circumstances then we encode that possibility under those circumstances. This is the one case where they may end up searched, but usually the conditions allow us to avoid any significant search expansion."
- "we can usually define an ideal order and fallback cases. We only consider the fallback cases when the other order doesn't work."

The ordering principle behind every case: cast first an enabler whose output can help pay what follows. Cast later an enabler that cannot help pay anything after it.

## E: Sol Ring (rock) with land Auras. ENFORCED ORDER, NO FALLBACK
- A rock goes AFTER any land Aura its output cannot help pay. Sol Ring cannot help pay Wild Growth or Utopia Sprawl ({G} only).
- A rock goes BEFORE any land Aura it can help pay. Sol Ring helps pay Overgrowth's generic {2}.
- A rock that makes coloured mana can pay a {G} Aura, so it goes first.

USER: "I can't think of a reason why we would want Sol Ring before Wild Growth or Utopia Sprawl. The Sol Ring can't help pay for them, so why not just put it after those? On the other hand, putting it before Overgrowth makes plenty of sense, since it can pay the colourless cost of the aura." / "it doesn't sound like it really needs a fallback at all. It seems like we just need to enforce a different order."

## A: Wild Growth + Utopia Sprawl
- IDEAL: Wild Growth before Utopia Sprawl, so Wild Growth's G can pay for the Sprawl.
- FALLBACK: both Auras are cast, but only one can sit on a land left UNTAPPED (usable this turn), and the line needs a colour Sprawl can make that Wild Growth's G cannot. Then Sprawl takes the untapped host. This is mostly a host-assignment choice. Check whether the solver's host choice already covers it.
- The fallback is common with Auras stacked on one or two lands. It never changes anything in a mono-green deck, so fire it only when the line needs Sprawl's non-green colour. AccomplishedAlchemist is the main deck where it matters; EDF plays no Sprawl.

USER: "I would also generally put Wild Growth before Utopia Sprawl most of the time ... because the Wild Growth might be used to pay for the Sprawl." / "the question is whether they are usable this turn, which means they are cast on lands that we don't have to tap immediately. If we can make only one usable there will be lines that the colours generated from Utopia Sprawl can reach that the G from Wild Growth cannot." / "this will happen even more frequently when we are stacking them on one (or even two) land, though in most decks like that they deck is entirely green so they act the same. Accomplished Alchemist is one of the few counterexamples here, since EDF doesn't play Utopia Sprawl."

## B: ETB land untapper (Cloud of Faeries, Peregrine Drake) with land Auras
- IDEAL: land Auras, then the untapper, then the spells its untap funds.
- The census's "untapper first" ideal was an artefact. The census prints the first paying order it finds; the real defect in EDF gi15 [Trace@Yavimaya, Displacer, Cloud] was the untapper being cast LAST. Its 3-15% firing rates are VOID.
- FALLBACK, only when the ideal order fails to pay: move an untapper ahead of some Auras, so its untap pays for the rest. Expected rarely, mainly with 2+ untappers (a chain).
- Re-check all ~430 B lines in the ideal order. Show the USER the leftover examples BEFORE encoding the fallback.

USER: "I don't follow B. I would generally prefer to play the aura before the untapper." / "it is likely there is some tricky case where we need to untap before casting some of our land auras in order to cast them all. Particularly if we have a second untapper allowing us to go off I could see that being necessary in rare cases. Certainly, though, that would just be a fallback in an unpayable case rather than the ideal."

## C: land Aura on a TAPPED host plus one on an UNTAPPED host. ENFORCED ORDER, NO FALLBACK
- The untapped host's Aura goes first. Any untapper comes after both Auras, consistent with B.

USER: "Yes, the untapped host first always makes sense as the other cannot pay for anything. ... Only something like EDF could untap and, in that situation, you are still better off with the additional mana and the untap is better done after both are cast."

## D: AccomplishedAlchemist life gain with land Auras. ENFORCED ORDER, NO FALLBACK
- Order: land Auras, then the life-gain spell, then the Alchemist's X tap, then the spells it funds.

USER: "Yes, I would essentially always cast the Auras first before the lifegain and Alchemist tap. ... I can't see a use-case for changing that order because, if we had the mana to play alchemist previously that should give us the mana for a lifegain spell without tapping alchemist first."

## How to implement and check
- Encode the general rule above as the ideal order, in place of today's plan order plus the rule reorders. Each fallback is a separate, condition-gated step.
- Re-run the order census (MTG_RESOURCE_ORDER_SEARCH=1 diag) with the new ideal. Report the leftover lines per case and per deck, each with a repro.
- Give each change its own per-fix regression row.
