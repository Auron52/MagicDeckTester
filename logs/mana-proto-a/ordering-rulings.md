# USER rulings on the ordering cases (report §9.4), 2026-12-10

These rulings replace the §9.4 proposals. The USER's words are quoted verbatim. A–E's ideal is encoded; the follow-up below authorizes a small B experiment and resolves the compound C/E case.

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
- The leftover example and a fresh census were shown to the USER; the follow-up below authorizes one bounded prototype.

USER: "I don't follow B. I would generally prefer to play the aura before the untapper." / "it is likely there is some tricky case where we need to untap before casting some of our land auras in order to cast them all. Particularly if we have a second untapper allowing us to go off I could see that being necessary in rare cases. Certainly, though, that would just be a fallback in an unpayable case rather than the ideal."

## C: land Aura on a TAPPED host plus one on an UNTAPPED host. ENFORCED ORDER, NO FALLBACK
- The untapped host's Aura goes first. Any untapper comes after both Auras, consistent with B.

USER: "Yes, the untapped host first always makes sense as the other cannot pay for anything. ... Only something like EDF could untap and, in that situation, you are still better off with the additional mana and the untap is better done after both are cast."

## D: AccomplishedAlchemist life gain with land Auras. ENFORCED ORDER, NO FALLBACK
- Order: land Auras, then the life-gain spell, then the Alchemist's X tap, then the spells it funds.

USER: "Yes, I would essentially always cast the Auras first before the lifegain and Alchemist tap. ... I can't see a use-case for changing that order because, if we had the mana to play alchemist previously that should give us the mana for a lifegain spell without tapping alchemist first."

## Follow-up rulings: compound C/E and bounded B prototype

For Wild Growth on a tapped host, Overgrowth on an untapped host, and Sol Ring,
the approved order is **Sol Ring → Overgrowth → Wild Growth**. A tapped host's
Aura cannot improve this turn's supply before an untap. Target identity remains
a pinned plan choice; ordering must not silently change the target.

USER, verbatim:
> I guess that is preferable under the circumstances. The bigger question is why our situation is targeting a tapped land in the first place with Wild Growth. With 3 lands you would probably want to cast wild growth from one to another untapped, play sol ring and then cast overgrowth on the last. Maybe your situation can come up if you start with two lands and one has a wild growth. In that case you might Sol Ring-> Overgrowth on the other land and then cast Wild Growth and something else. Though, that said, you may as well stack the enchantments in that case, particularly in Goldfishing where we aren't worried about land destruction. The case I mentioned (land enchantment on one land and one bare land) does still prefer the overgrowth early, though, because the mana we can produce outside the target is exactly 3 which means that playing overgrowth early is more efficient. I think the original work was dealing with this case, so we may need to integrate some of those ideas.

The tapped host was a pinned diagnostic candidate, not evidence of a selected AI
placement. Investigate target enumeration/ranking and the older outside-target
payment reasoning separately. With one Growth-enchanted land and one bare land,
the enchanted land can fund Ring and leave G; Ring + G then pays Overgrowth on
the bare land without tapping that host.

For B, one extra order is authorized for a brief prototype: after the ideal is
unpayable, move the cheapest ETB land untapper immediately before the first land
Aura in its contiguous cast section, preserving every other step's order. Do not
permute casts or force a held untapper into a plan. Holding it until it generates
mana remains a separate plan choice. The reviewed census had 782 matching
replay-verified witnesses / 62,137 eligible queries (1.26%); this is not a live
fallback success rate.

USER, verbatim:
> You are right that it strands it. The problem is that keeping it in your hand until it generates mana is actually better. You can play with it as needed, though. I won't prevent the expermentation as long as we don't spend a lot of time on it.

## Follow-up: useful choices and intentional exclusions

USER, verbatim:
> It seems to me like there may be potential orderings that provide other options such that we will need to decide on whether they are actually good enough to consider. We may need to cut off some options in the same manner as a heuristic prune if they aren't useful to us. In this case I, as the user, believe a Cloud in hand is better than one on the field, so we just need to show that is the case. So, essentially, having more lines is not always worthwhile if those lines are bad ones. This might be an issue with our current design and explain why addressing mana issues can often make things slower for no appreciable benefit.

USER, verbatim:
> So the alternative may be to simply mark certain violations as resolved or prune those options in some way.

Apply this to the completion criteria: a replay-verified legal ordering is evidence
of payability, not evidence that admitting it helps play. A report may be resolved
as an intentional strategic exclusion with a named alternative and evidence. A
provider may prune such choices; A must still report their resource feasibility
truthfully when queried. Human/unpruned inspection retains the legal choice.
Record the exclusion separately from a payment repair. Do not hide an unresolved
payment defect by changing its label.

The one-move B rule was drafted, then removed from live admission after this
steering. Its comparison is a bounded fixed-order experiment; no production
fallback or new permutation search is enabled. The reviewed Cloud/Trace witness
is compared against Trace alone with Cloud held, including next-turn mana.

## Clarification: untappers are held for the go-off turn

USER, verbatim:
> To make it clear how I play with the untappers like Cloud of Faeries, I always keep them for the go-off turn to either accumulate mana and start the combo. There is essentially no advantage to having them out early because they can produce more mana than they cost and the body is insignificant.

This is the combo-deck doctrine for the strategic comparison. Creature combat value
alone does not justify spending the hand untapper. Retain casts that accumulate
mana or initiate the combo, including a profitable chain; exclude early deployment
whose only justification is that a different order can pay for it. The reviewed
Cloud-before-Trace witness needs no B fallback under this policy. Existing old-path
admissions have not been globally pruned by the payment prototype.

## Clarification: combo initiation can justify a zero-gain cast

USER, verbatim:
> Drake is potentially worth playing on a turn with no untap benefit in order to start the combo when you can. That is because it can actually go off without generating more mana than it costs. Cloud of Faeries cannot. Either way, they are still best played on a go-off turn. I'm not sure if the "add mana, but not a combo turn" line is worthwhile, but we can consider it for now.

Do not implement a blanket "initial refund must exceed cast cost" prune. A cast
that starts a working combo is eligible even without an initial net mana gain.
Use the actual outlet cost and returned land yields to distinguish initial-cast
net from repeat-loop net; existing FlickerEconomics is the provider's canonical
loop calculation. Mana gain without a combo is provisionally retained for
measurement, not declared a proven useful policy. The reviewed B witness has
neither a mana gain nor a combo start this turn, so its exclusion still applies.

USER's correction, verbatim:
> Actually I suppose it isn't accurate that cloud cannot go off without generating extra mana iff we have training grounds out.

Training Grounds can make Cloud's repeated blink profitable even when its initial
cast has no net mana gain. The eligibility test is successful combo initiation with
actual activation costs and land yields, not a Cloud-vs-Drake name distinction.

## Clarification: a tapped host with a preserved untap can deserve Overgrowth first

USER, verbatim:
> And, to be clear, there are times where playing overgrowth on a single tapped land first is also correct, because of untaps. In that case the math is similar to having two lands. So if that land could create 3 mana you are probably best-off putting the overgrowth on it and then untapping.

USER, verbatim:
> These are all cases we handled in the original I believe.

Case C's simple initial tapped/untapped distinction is insufficient when a return
is available. Preserve a later tap, either the untapped host itself or a board
untapper which the existing UntapperGrowth model proves will gain the Aura's yield.
A three-mana funding opportunity can pay Overgrowth; the later return then produces
five before the weaker Growth is paid. Carry the funding taps' windows/colours into
the final direct witness. Do not infer that the original engine lacked this ability:
run the same fixed orders through its own payments as compatibility evidence.
This does not authorize an unhelpful early hand-Cloud fallback.

## How to implement and check
- Encode the general rule above as the ideal order, in place of today's plan order plus the rule reorders. Each fallback is a separate, condition-gated step.
- Re-run the order census (MTG_RESOURCE_ORDER_SEARCH=1 diag) with the new ideal. Report the leftover lines per case and per deck, each with a repro.
- Give each change its own per-fix regression row.

## Evaluate the exclusion rather than assume it

USER, verbatim:
> Though the line like the Cloud of Faeries line discussed are still worth evaluating as useful or not. I don't want to skip this step as it is important to ensure we can be confident in the engine.

USER, verbatim:
> I mean, I expect it to be excluded, but our process should evaluate that rather than assume.

Keep an exact witness open until a retained alternative from the same state has
been compared. Record resource opportunity and full-game evidence separately,
with their limits. A candidate restriction is not a payment-impossibility verdict.
The scoped Cloud/Trace comparison and other dispositions are recorded in
`docs/design/mana-strategic-exclusions.md`.
