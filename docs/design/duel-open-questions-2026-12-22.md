# 1v1 small set: open USER questions in detail (2026-12-22)

Written for the USER, who asked: *"For the rest can you define them in significant detail?"* Defaults stay in force
until the USER answers; nothing waits on these. Data sources are named per item.

## Answered

* **Q1 EE cast order.** USER 2026-12-22: *"My order is probably good, but we do have a bit of an issue right now
  evaluating such changes in 1v1. I'm not sure of the best way to address that problem."* -> the USER's draft order is
  adopted for EE duels (wip/duel-castorder, lands with the next batch). The evaluation problem is section E below.
* **E (DPE).** USER 2026-12-22 (answering "Q1", read as the evaluation proposal that answered Q1's concern): *"Q1.
  That seems worth a try."* -> DPE is being built (`logs/duel/dpe/`).
* **Q2 (DUEL-FETCH).** USER 2026-12-22, verbatim: *"Q2. That option could be better than what we have, but it isn't
  necessarily correct. What about cards that aren't in hand yet? For example in Cyclone we might not have Unpredictable
  Cyclone in hand, but still want to ensure we get 2 Red for Cyclone so that when we successfully dig into it we are able
  to cast it. The opponent is also important for this decision. For example when playing AGAINST EE your life total only
  matters in the most extreme of cases. Taking 9 damage from lands shouldn't be an issue. On the other hand vs burn taking
  just 3 might be a problem for you. We could even have a number that we set for how dangerous taking damage is vs a
  particular deck that we generate from playing goldfish and/or 1v1 games at different life totals. Essentially the
  question is how much it speeds them up or makes it impractical to stabilize if you take damage. On the other side, the
  "need" side we should be a bit more aggressive about defining how helpful it is to have that extra colour. Once you can
  cast and activate everything in the deck more colours are probably only a nice to have and would only be worth it when
  life truly does not matter."* -> `MTG_DUEL_FETCH_DEFER` is NOT adopted as is. It is replaced by the need-vs-danger
  design in `docs/design/duel-colour-need-life-danger.md`, which also covers Q3 (the same life-danger number is the
  own-life term).
  USER addendum, same day: *"A good chunk of the time getting shocks is about castability and that is usually the top
  priority, but we do need to move toward a goal of casting future spells and sometimes this means getting 1-3 shocks
  that we don't need immediately."* -> design section 2b.
  Follow-up, verbatim: *"Well for point 1, if it is that dangerous then the lookahead will see that casting the spell
  itself is dangerous and not do so. Also, we should typically take advantage of cases where we don't need the mana this
  turn to get Triomes and tapped shocks."* -> section 2b amended.

* **Q3 (own life / the duel objective).** USER 2026-12-22, verbatim: *"Q3. Realistically in 1v1 lines should not be
  scored based on turns to win, but win % which would be a mix of how we thwart the opponent's plan and how we develop
  our own. I'm a bit concerned that we might not be searching far enough ahead if we can't determine that going low on
  life is dangerous."* and *"We might be able to come up with some heuristics or tricks that mitigate our valuations and
  this is probably a good thing to have, but it doesn't truly fix the root problem if we aren't seeing far enough
  ahead."* -> the life-danger term (design doc section 4) is a MITIGATION, not the fix. The root problem (objective =
  turns-to-win inside a short horizon; opponent modelled as a fixed forecast of a few turns) is
  `docs/design/duel-horizon-and-win-probability.md`.
  Follow-up, verbatim: *"So it seems to me like we need to take a two-pronged approach. 1. Have deep enough search to
  find most ideal lines. Prune useless lines using heuristics to make this efficient enough. 2. Where the line is very
  far ahead use helpful leaf evaluations and heuristics to mitigate any quality problems. 1 is still our main tool, but
  sometimes (when games run very long and complicated) we don't have a choice but to rely on 2."* -> design section 0.

* **Q4 (E1 threat order).** USER 2026-12-22, verbatim: *"Q4: That seems somewhat reasonable though there would be a
  number of games where I would target Parallax Wave over Enchanted Evening. It partially depends on how big a threat
  Parallax Wave is to our deck and what it has already exiled. Note that Opalescence is always the top target if the
  Combo is active and the effect can hit it. The reason being that it is the only enchantment that the combo cannot
  protect. This applies to the Sink into Stupor case as well."* -> E1 is adopted (default ON) with these amendments:
  (1) Parallax Wave vs Enchanted Evening is a VALUE comparison, not a fixed tier: the Wave's threat to the REMOVER's
  deck (its targets among the remover's permanents, its fade counters) plus what it has already exiled; (2) when the
  Wave + Opalescence combo is live and the effect can hit Opalescence, Opalescence is the top target, always (the combo
  can flicker every other enchantment in response, never Opalescence itself), including for Sink into Stupor's bounce.
* **Q5 (MER4).** USER 2026-12-22, verbatim: *"Q5. That sounds good to me. Beyond that, you should aim to mess up their
  colours. Taking away a single source for example or removing an extra colour they need for a key spell. Colour needs
  is another thing that should be a defined rule visible to the opponent."* -> MER4 default ON. Extension: land-hate
  (Spreading Seas, kicked Tide Shaper, and any other land-type/land-removal effect) targets the land whose loss most
  damages the victim's colour coverage (a single source of a colour; an extra colour a key spell needs), computed with
  the colour-NEED rule (`duel-colour-need-life-danger.md` section 2), which becomes a defined, side-agnostic rule
  computed from what the opponent can see.
* **Q6 (P1, EE land-drop prune).** USER 2026-12-22, verbatim: *"Q6. There is no post-wipe mana with Enchanted Evening
  + Opalescence. An untapped land after Calming Verse seems realtively low priority since we can just use our mana
  before?"* -> both "reasons to hold a land" listed against P1 are dismissed: the EE + Opalescence post-wipe-mana reason
  does not exist (under that pair a land is a 0/0 enchantment creature, so a land held back and played later dies just the
  same), and Calming Verse's
  untapped-land clause is low priority (spend the mana before casting it). Read as agreement with the recommendation:
  **P1 default ON** for EE (the 83-deal A/B: no loss caused by a pruned line, 18% cheaper). "Do nothing more" stays; which
  land to play stays searched. (If the USER meant otherwise, it is one default flip.)
* **Q7 (K A/B).** USER 2026-12-22, verbatim: *"Q7. Sure, let's run is when we have the CPU available for it. It would be
  good to have some reasonable data on this."* -> the K 8/12/16 paired A/B is queued on the big box after the current
  chain (on the integrated binary, Midrange Burn in place of Burn).
* **Q8 (B1).** USER 2026-12-22, verbatim: *"Q8. Okay, let's close it for now."* -> closed; the Searing Blood cap lever
  stays OFF and unused.
* **Q9 (Merfolk order; Aether Vial timing).** USER 2026-12-22, verbatim: *"Q9. Technically Aether Vial put might be the
  kind of thing you want to do at instant speed to minimize potential for interaction. This would be either Vialing in
  the creature in combat if it is useful there, vialing it in and the end of their turn if it isn't needed this turn or
  before other casts if other creatures are dependent. So for example, if you are vialing in a lord and then playing
  Phantasmal Image you might need to vial the lord first or switch the two. Similarily Vodalian Hexcatcher could be
  vialed in response to an opponent noncreature spell so you can catch them off guard. Cards like Cosi's Trickster
  could be vialed in response to a library shuffle effect."* -> the Vial put is NOT a fixed main-phase step at
  position 2. It becomes an instant-speed action with searched windows: (a) in combat when the creature helps there
  (e.g. a lord after blocks); (b) at the end of the opponent's turn when it is not needed this turn; (c) in our main
  phase BEFORE a cast that depends on it (a lord before Phantasmal Image copies it, or swap the two); (d) Vodalian
  Hexcatcher in response to an opponent's noncreature spell; (e) Cosi's Trickster in response to a library shuffle.
  The rest of the Q9 draft (M1-M3, the cast order of the hard-cast cards) is still open.
* **Q10 (Cyclone duel order).** USER 2026-12-22, verbatim: *"Q10. Remand doesn't make sense to include in the order. We
  need to cast it whenever we can and generally the land drop goes before it. I'm almost tempted to just prune the
  Curator of Mysteries and Street Wraith casts entirely. I'm not sure what C3 means here, but everything else looks
  sensible.."* -> (1) Remand leaves the ranked list: it is offered whenever it can be cast (a spell to target is on the
  stack and the mana is there), after the land drop; still a searched option (no forced pick), and its target (our own
  spell to rebuy / the opponent's spell) stays searched. (2) C1 yes (the draft order minus Remand is the duel order),
  C2 keeps its default (hard casts after Cyclone; measure with DPE), C4 yes (Deluge after the Song, before Cyclone and
  every creature). (3) C3 explained again (below), still open. (4) Curator / Street Wraith hard-cast prune: the USER is
  "almost tempted"; it is a lossy prune, so it is measured first (lever default OFF; DPE on the hard-cast decisions plus
  a paired A/B), and comes back as a question with numbers. First data (ab3, EE vs Cyclone, 160 games): Cyclone
  hard-cast Curator 43 times and Street Wraith 18 times, in 53 games; Cyclone won 21 of those 53 vs 14 of the 107
  games without a hard cast (a correlation, not a cause: longer games and stalled boards both produce hard casts).
  **C3 in plain words:** on a turn where Cyclone holds a draw spell (Long-Term Plans, Ponder, Brainstorm, Brainsurge),
  the list does NOT apply today: the search orders those draw spells itself, with a breakpoint after each one so it
  sees what it drew (USER 2026-11-17, `cyclone-cast-order.md` item B). Positions 1-4 of the list therefore only order
  the playout beyond the search horizon. C3 asks: keep that (default), or make the list also govern draw turns (fewer
  orders searched, but a restriction that needs its own A/B)?
* **Q10 C3 and the Curator / Street Wraith prune.** USER 2026-12-22, verbatim: *"Q10 C3 Leaving it as-is sounds fine to
  me. The Curator/Street Wraith prune would be largely with the idea that they are more valuable in hand than cast,
  especially in 1v1 where it is very difficult for them to be the difference between victory and defeat. That said,
  maybe there are cases where we don't want to do this, like needing an immediate blocker. They aren't much good as
  attackers if we wanted to rely on them that way."* -> (1) C3 CLOSED: draw turns keep the searched order; the list
  orders only the playout there. (2) The hard-cast prune is built as a lever (default OFF, measured, then back to the
  USER with numbers): prune the Curator / Street Wraith hard cast EXCEPT when a blocker is needed now (the opponent's
  forecast attack next turn would take a meaningful chunk of our life, or is lethal); never as an attacker plan.
* **Q11 (Stompy).** USER 2026-12-22, verbatim: *"Q11 S1 We are playing 2HG games? But yes, Craterhoof should be last so
  we can fix that. S2 Yes, we need to implement this. Typically we try to kill enough that our creature doesn't die (and
  potentially even try to mitigate the possibility of finishing it with burn where that can happen."* -> (S1) the
  example game was Stompy's goldfish Two-Headed Giant regression row (stompy2hg gi160), not a duel; the order fix is
  general. `MTG_STOMPY_NO_TARGET_RANK` flips default ON (Craterhoof's Natural Order last), accepted as a play change
  through smoke/regression GT. (S2) Apex Altisaur's ETB and enrage fights are implemented as SEARCHED choices ("up to
  one target", so no target is always an option): each fight is chosen so the Altisaur survives, keeping enough
  toughness left to survive the opponent's likely burn where the opponent can deal it. In goldfish the no-op stays the
  dominant choice (the USER's 2026-11-11 ruling), so goldfish play should not move.
* **Q12 (Cyclone end-step cycling).** USER 2026-12-22, verbatim: *"Q12. I think that makes sense, but the limited
  lookahead seems to be an issue regardless.  I might fix that anyway."* -> `MTG_DUEL_CYCLE_NEEDS_REPLACER` flips
  default ON. The end-step scorer's short lookahead is also owed a real fix (more depth / samples at the end-step
  window, in line with the 5-6 turn depth goal), after which the lever is re-measured and may be retired.
  **Evidence correction (Codex 2026-12-22):** the cited WP-C2 e147/e017 manifest set `a_nc_k=b_nc_k=8` and did not
  override `fov_window_k`; its recorded binary e24edf1de set each side's window K from that side's `nc_k`. Thus those
  two bad picks were already scored with K=8 and the default two responder turns. The earlier finding's "one sample
  per option" premise is stale for this run. Measure more depth (and its CPU cost) or a held-cycler value against this
  K=8 baseline before changing the end-step evaluator; increasing K alone does not explain the observed failures.
* **Q13 (Cyclone's Toxic Deluge levers).** USER 2026-12-22, verbatim: *"Q13. Yes, they should be on, though the cycle
  one is kind of lacking. (we should just not put it back if we need to waste our cycler to get it) As such it is more
  arguable. For Fetch I don't think that rule is quite enough. Having a known Deluge in the top few cards should be
  enough. Arguably we could be even more aggressive when life is unimportant and just get black when we aren't starved
  for other colours and can afford to do so."* -> (1) `MTG_DUEL_DELUGE_RANKS`, `_LTP`, `_FETCH`, `_CYCLE` flip default
  ON. (2) Owed refinement for CYCLE: the better rule sits in the put-back choice: do not put a Deluge back (Brainstorm
  and the like) when getting it again would cost our cycler; the Street Wraith cycle stays only as the fallback. (3)
  Owed refinement for FETCH: a Deluge KNOWN in the top few cards (put back, or seen by Ponder) also counts, not only a
  Deluge in hand; and, folded into the NEED-vs-DANGER design (`duel-colour-need-life-danger.md`), when life is
  unimportant against this opponent and we are not short of other colours, take a black source anyway.
* **Q14 (`MTG_NCK_VALUE_TIE`).** USER 2026-12-22, verbatim: *"Q14. Okay, if the results look good then sure."* -> it
  flips default ON once its queued A/B shows no loss (no deck's aggregate worse beyond noise and no non-clairvoyant
  loss left un-root-caused); the numbers are reported either way.
* **Cosi's Trickster card note.** USER 2026-12-22, verbatim: *"Yes, for Cosi's Trickster it should drop that."* -> once
  the Vial branch implements the shuffle trigger, the "approved partial" wording leaves its `cards.json` note (the
  note then describes the implemented trigger).
* **Q9 (Merfolk): Sink into Stupor timing.** USER 2026-12-22, verbatim: *"Sink into Stupor should normally be cast on the
  opponent's turn, but quite honestly it depends on the situation. If the target is something that attacks then you
  should usually cast it when they are attacking. If it is something that does something in upkeep you want to cast it on
  your turn. If it reduces costs you want to cast it before they get a chance to cast those reduced spells, so on your
  turn or in their draw phase. The land side should be used in the place of the land drop as appropriate. You are right
  that in the EE situation you might want to bounce it on our turn depending on what it has exiled. If it is someting
  that doesn't contribute to the attack this turn it could wait until their turn. Against EE a suitable time to bounce
  could be in response to a spell as well. So, for example, you bounce Parallax Wave in response to Opalescence so that
  the lock cannot land."* -> Sink into Stupor is NOT a fixed main-phase step (position 5 leaves the list, as the Vial put
  did). It becomes an instant with searched windows beside "hold": (a) the opponent's declare-attackers step, for an
  attacker; (b) our own turn, for a permanent with an upkeep effect; (c) our turn or the opponent's draw step, for a
  cost reducer, before its reduced spells can be cast; (d) our main phase, bouncing an EE O-Ring/Wave whose exiled card
  contributes to this turn's attack, else wait for their turn; (e) in response to an opponent's spell (e.g. bounce
  Parallax Wave in response to Opalescence so the lock cannot land). The land side (Soporific Springs) competes with
  the land drop as a searched choice. M1 is therefore reduced to Spreading Seas before the creatures; the USER will
  answer the rest of M1-M3 after the compaction.
* **Q9 M1 (Merfolk: Spreading Seas before the creatures).** USER 2026-12-22, verbatim: *"Yeah, that makes sense for
  Spreading Seas if you are going to cast it this turn. Note that usually getting your creatures down on an earlier
  turn is better, though."* -> M1 YES within a turn: when Spreading Seas is cast this turn it goes before the creatures
  (it draws, so the plan firms up first; the cantrips-first rule). ACROSS turns the creatures come first: when the mana
  does not cover both, the plan that deploys the creature now and casts Seas on a later turn is the one the provider
  offers first (the search still branches over both; no option is removed).
* **Q9 M2 and M3 (Merfolk) -- Q9 CLOSED.** USER 2026-12-22, verbatim: *"Phantasmal Image last is probably a good
  idea. They can unfortunately still target what you want to copy, but playing it early is not going to help that
  anyway. M3 That sounds fine to me. Dropping the Hexcatcher earlier gives us some interaction against removal spells
  so we have addiitional options if they want to kill our lords. Against decks without removal the other lords are
  better, but that is a decision of what to cast this turn, not what order they should be cast in."* -> M2 YES
  (Phantasmal Image always last). M3 YES (Hexcatcher first among the lords, then the islandwalk lords, then
  Mistbinder); WHICH lords to cast this turn (e.g. skipping Hexcatcher against a deck with no removal) stays a searched
  choice, not an order question. **The Merfolk duel order** (within a phase; main 1 vs main 2 by the as-late-as-
  possible prune; Aether Vial puts and Sink into Stupor are instant-speed searched windows, outside the list; Sink's
  land side competes with the land drop): 1 land drop; 2 Spreading Seas (when cast this turn); 3 Silvergill Adept;
  4 Vodalian Hexcatcher; 5 Lord of Atlantis; 6 Master of the Pearl Trident; 7 Merfolk Mistbinder; 8 Tide Shaper;
  9 Cosi's Trickster; 10 Kumena's Speaker; 11 Aether Vial (cast); 12 Phantasmal Image; 13 Waterlogged Grove draw.
* **Q9 M3 follow-up (Vodalian Hexcatcher's value by matchup).** USER 2026-12-22, verbatim: *"Against decks without
  removal or major noncreature threats the other lords are better, but against EE and Cyclone Hexcatcher is insane."*
  -> no order change (Hexcatcher stays first among the lords); it tells the search what to value: against EE and
  Cyclone (whose threats are noncreature spells: enchantments, Toxic Deluge, Seething Song, Unpredictable Cyclone) the
  Hexcatcher's sacrifice-a-Merfolk counter tax must be live in the duel and priced, and its Flash makes it a held
  instant-speed play (end of the opponent's turn, or in response to their noncreature spell), the as-late-as-possible
  rule. Owed checks: the duel's Hexcatcher counter model (duel_hex_search / DuelDefenderModel) covers BOTH sides'
  decisions; hard-cast Flash outside the main phases (cards.json still says "Flash timing is unavailable outside main
  phases" -- a goldfish note to update once the duel offers it).
  Follow-up, USER 2026-12-22, verbatim: *"Just even the threat of countering force the opponent to play a very tough
  game when they want to drop 4 or 5 mana enchantments."* -> the THREAT matters as much as the counter: the opponent
  facing a public Hexcatcher (or open {1}{U} from a hand that may hold one) must keep {1} spare for the tax, which
  delays a 4-5 mana enchantment by a turn. Owed: the opponent side prices this (its plan search sees the counter when
  it taps out into a public Hexcatcher; WP-A's `MTG_DUEL_HEX_TAX_ORDER` orders those plans last and its A/B is
  queued), and the Merfolk side values holding a Merfolk to sacrifice so the threat stays live.
  Second follow-up, USER 2026-12-22, verbatim: *"Not to mention the Flash on Hexcatcher means we can drop it in
  response later and actually throw away a low quality merfolk for a key card on the other end."* -> owed window: in
  response to the opponent's key noncreature spell, flash Hexcatcher in (it resolves first), then sacrifice a Merfolk
  to counter the spell unless they pay {1} -- best when they tapped out for it. Which Merfolk to sacrifice is searched
  (the provider may order the lowest-value one first: e.g. a summoning-sick Silvergill Adept or Kumena's Speaker over
  a lord), and "do not counter" stays an option.
  Third follow-up, USER 2026-12-22, verbatim: *"The problem with relying on the flash too much, though is that, unlike
  a counterspell deck, Merfolk wants to develop every turn. This means we usually do not want to hold up the
  Hexcatcher and not cast it for multiple turns. Counterspell decks often are satisfied with doing so if the opponent
  is doing nothing."* -> a developing deck spends its mana every turn cycle. For Merfolk: the Hexcatcher held for a
  response is flashed in at the opponent's END STEP at the latest when no key spell came (no mana carried unused into
  our next turn), and holding {1}{U} is weighed against casting another creature with that mana in our main phase.
  Shape: the search keeps every option; the owed prune (lever, measured, then to the USER with numbers) drops
  "still holding Hexcatcher after the opponent's end step, with the mana unused" for a developing deck. A deck marked
  as a counterspell/instant-heavy deck (none in the small set) is exempt: it may hold for several turns.
  Refinement, USER 2026-12-22, verbatim: *"And, to be clear, I cannot say developing the board is 100% of the time for
  merfolk either, because you migth want to hold back a bit to avoid getting hit by a sweeper or something, but most
  of the time this is how the deck plays. But generally it would rather develop the Hexcatcher and just threaten the
  counterspell than hold it back to use with flash on a future turn. It might like the idea of having it up on the
  turn that the opponent might do something big, though. The timing in which it is deployed could be used to cause
  maximum trouble for the opponent."* -> the over-hold PRUNE above is WITHDRAWN as a prune (too many real exceptions)
  and becomes an ORDER: for Merfolk, "deploy Hexcatcher now and let the counter threat work" is offered first, ahead
  of "hold it for a flash on a later turn"; every option stays searched. The search must be able to see the reasons
  to hold: (a) holding back creatures against a likely sweeper (Toxic Deluge from Cyclone; EE's board wipes), and (b)
  having Hexcatcher (and the sacrifice fodder) up on the turn the opponent can make its big play (it reaches 4-5 mana
  for a key enchantment, or the Cyclone combo turn), i.e. deploying it at the time that troubles the opponent most.
  Both are owed checks in the Merfolk duel work: does the opponent forecast show the sweeper / the big turn so a hold
  scores better when it should?
  Fourth follow-up, USER 2026-12-22, verbatim: *"(though the counterspell decks would probably prefer to draw if that
  option is available some of the time they just need to sit on their spells because the opponent is waiting for an
  opportunity."* Clarified, USER 2026-12-22, verbatim: *"No, to be clear, a lot of counterspell decks don't have enough
  draw to draw consistently when the opponent is doing nothing. Normally they should be countering stuff, but when
  there aren't relevant spells to counter or other ways to develop things to your benefit you might have to sit back
  and do nothing. This is not an infrequent thing in games that counterspell decks win. You might have even just run
  the opponent out of threats."* -> for a counterspell deck, passing with mana up and casting nothing for several
  turns is a NORMAL, frequent line in winning games (no draw spell to use the mana, nothing worth countering, nothing
  else that develops usefully, or the opponent is out of threats). So: an end-step draw is used when there is one,
  but holding everything is never treated as a mistake, never pruned, and never penalised as unused mana for such a
  deck (the "do not carry unused mana" rule above is for developing decks like Merfolk only). Recorded for a future
  counterspell deck; no small-set change.
* **Q15 (Cyclone instant-heavy?) -- ANSWERED: NO.** USER 2026-12-22, verbatim: *"We might find that pruning rules are
  correct in some circumstances, but the reason why this is complex is that it depends on the opponent and what they
  might be doing. Unpredictable Cyclone is not instant heavy I would say. It has a lot of things including Cyclone
  itself that cannot be cast on the opponents turn. Sometimes you do hold up Remand or something, but most of the
  others can be cast on your turn as they are draw spells. Please take a look at the Counterspells like I included in
  the main checkout. That will be a future deck we will add, but I think it should shine light on what I mean. The
  deck has 27 cards that cannot be used at instant speed and they are all mana-related. (24 lands and 3 medallion)
  Essentially the entire deck plays on the opponent's turn."* -> (1) Cyclone is NOT instant-heavy: its draw spells go
  first on its own turn (cantrips-first); holding up Remand stays a searched option. (2) **Definition:** an
  instant-heavy deck is one where essentially every non-mana card can be used on the opponent's turn, e.g. the USER's
  future `decks/Counterspells` list (untracked in the primary checkout; mono-blue): its only sorcery-speed cards are
  the 24 lands (20 Island, 4 Mystic Sanctuary) and 3 Sapphire Medallion; the other 33 are instants or have flash
  (Counterspell, Cryptic Command, Dismiss, Fact or Fiction, Snapcaster Mage, Memory Lapse, Torrential Gearhulk,
  Archmage's Charm, Sublime Epiphany, Force of Will, Spell Snare, Miscalculation). The hold-draws and "passing with
  mana up is normal" rules are for decks of that shape. (3) Hold/deploy prunes may turn out correct in some
  circumstances, but they depend on the opponent and what it might do, so they start as ORDERS and become prunes only
  per opponent where the data shows it. (Card coverage for that future deck today: Counterspell, Memory Lapse and
  Island are in `cards.json`; the other 12 names are not.)
  Q15 follow-up, USER 2026-12-22, verbatim: *"Though, to be clear, holding up remand and brainsurge is a real play for
  cyclone. Having a backup plan to your counterspell is a good thing and if we can't do anything with the Brainsurge
  cards (say we have 3 mana) then it makes a lot of sense."* -> Cyclone's cantrips-first applies when the draw can
  change THIS turn's play. When it cannot (e.g. 3 mana: no Cyclone turn, nothing useful to cast), holding Remand +
  Brainsurge through the opponent's turn is a real line, offered and searched: Remand if they cast something worth it,
  otherwise Brainsurge at their end step (the "backup plan" to the counter, so the mana is never wasted). The
  provider offers this hold window; it does not force it.
  Further, USER 2026-12-22, verbatim: *"So holding up mana for Remand does not preclude us from casting something else
  when it is not useful."* -> holding Remand mana is not a commitment: if no spell worth Remanding comes, that same
  mana is spent on any instant-speed play at the opponent's end step (Brainsurge, Brainstorm, a Long-Term Plans), so
  the hold costs nothing but the sorcery-speed options given up on our own turn.
  And, USER 2026-12-22, verbatim: *"If we have 2 mana held for Remand we can still Brainstorm and if 3 Long-Term Plans,
  Brainstorm and Brainsurge are all available."* -> the end-step fallback is whatever fits the held mana: 2 held
  (Remand's cost) -> Brainstorm; 3 held -> Long-Term Plans, Brainstorm or Brainsurge. The search picks among them.
  Summary, USER 2026-12-22, verbatim: *"So essentially we would hold up Remand when it is high value to do so (we are
  likely to hit something good from the opponent) and then fall back on these options if they don't do anything
  further solidifying the hold mana for Remand line. So we can stop their development if it is significant and
  develop ourselves if it isn't."* -> the hold-Remand line is chosen when Remand is likely to hit something good (the
  opponent's forecast shows a significant play it can afford next turn); the end-step fallback is what makes the line
  cheap, so: Remand their development if it is significant, otherwise spend the mana developing ourselves. The search
  must value the hold through both branches (counter / fallback draw).
* **Removal timing, general principle (every deck's removal and bounce, both sides).** USER 2026-12-22, verbatim:
  *"Essentially the best timing for a removal spell is as late as possible, but before the target does something
  negative to us (or positive for the opponent) or becomes untargetable. So that could be damaging us, it could be
  reducing spells, it could be getting creatures through our blocks, it could be enabling a combo. We often would want
  to bounce in response to sterling grove as well because that drastically limits our options. Similarily the reasons
  you need to bounce Parallax Wave in response to Opalescence are that they can combo and remove your board and that
  Parallax Wave becomes essentially untargetable."* -> the rule for every instant-speed removal or bounce (Sink into
  Stupor, Midrange Burn's instant burn used as removal, any later deck's answers), on either side: **hold is the
  default, and the cast windows are the LAST point before the target acts or becomes untargetable.** The windows a
  provider offers (searched among themselves and against "hold"; never a forced pick) are keyed on those two events:
  (1) **before it acts:** before it deals damage (declare attackers / its damage trigger), before its cost reduction
  can be used (our turn or the opponent's draw step), before its evasion/lord effect gets creatures through our blocks
  (declare attackers), before a combo it enables can be assembled (in response to the enabling spell, e.g. Opalescence
  while Parallax Wave is out); (2) **before it becomes untargetable:** in response to a spell or ability that would
  give it shroud/hexproof or protect it, e.g. in response to Sterling Grove (its static gives every OTHER enchantment
  its controller has shroud, and with Enchanted Evening out that is every other permanent), and in response to
  Opalescence (once it resolves, the USER's two reasons apply: the Wave can combo away the remover's board, and the
  Wave becomes essentially untargetable). Earlier
  casts stay legal options (the search may still find one better); the provider's job is to make sure each of these
  last-moment windows EXISTS as a searched option. Sink's windows (a)-(e) above are this rule applied to Merfolk.
  Cost reducers, USER 2026-12-22, verbatim: *"For spell reduction the reason you need to target the creature early is
  that the player has priority on their turn, so if you let them cast something with the reduction they can and you
  can't prevent them from getting the reduction."* -> the active player gets priority first in each step (CR 117.3a),
  so once the reducer's controller reaches their main phase they can cast a reduced sorcery-speed spell before we ever
  get priority, and responding to that spell is too late (the cost is already paid). The last window against a
  reducer is therefore BEFORE their first main phase: our own turn (end step at the latest) or their upkeep/draw step
  (where only their reduced instants could slip through). A window in their main phase is not offered for this reason
  against a reducer that was already there. Follow-up, USER 2026-12-22, verbatim: *"Technically it would make sense to
  offer it main phase if the target is newly played, but we cannot stop them from getting one cost reduction."* -> for
  a reducer cast THIS main phase, our first priority after it resolves is a window: in response to their next spell
  (that spell keeps its reduction; later spells do not) or when they pass. One reduction is conceded; the window stops
  the rest.
* **"As late as possible" -- the general timing principle (removal, creature deployment, Vial puts, everything; duel).**
  USER 2026-12-22, verbatim: *"Essentially the reasoning for the removal cast timing I mentioned is that later is always
  better if it has no negative effects both because we get more information and because it is usually easier to cast
  them off guard. For example if we are bouncing a creature in their attack phase after attackers are declared we can
  often take advantage of that in blocking. Technically this is also true for creature deployment and other things. You
  do it as late as possible while still casting it where you are allowed to and not missing out on any benefits. So this
  would mean that a Kumena's Speaker would typically be deployed main 2 if casting and end of the opponents turn if using
  vial, whereas a lordif you have creatures that can attack would be deployed main 1 while casting and the attack phase
  after blockers are declared when using vial. A lord deployed with no board would be done in the same timing as
  Kumena's Speaker."* -> (1) **Rule:** in the duel, every action is taken at the LATEST point where it is still legal and
  still collects all of its benefits; the reasons are information (more draws and opponent actions seen) and surprise
  (the opponent decides blocks, attacks and casts without knowing). (2) **Merfolk, concretely:** a creature that adds
  nothing to this turn's attack (Kumena's Speaker; a lord with no creature able to attack) is hard-cast in MAIN 2 and
  Vial-put at the END of the opponent's turn; a lord with creatures that can attack is hard-cast in MAIN 1 and Vial-put
  in combat AFTER blockers are declared; a bounce/removal on an attacker goes after attackers are declared (so our
  blocks can use it). (3) **Shape (NO-GREEDY):** every timing stays a searched option; the rule is the provider's
  ORDER and the TIE-BREAK, never a forced pick: the latest timing that loses no benefit is offered first, and where
  the search scores an earlier and a later timing equal, the later one is played. Reason this is needed: the searched
  value cannot see the benefit (the clairvoyant samples know our hand anyway, and the opponent model does not
  "get surprised"), so without it the engine has no reason to wait. Goldfish play does not move (no opponent to
  surprise, and no information gained between main 1 and main 2). (4) This settles main 1 vs main 2 for Merfolk's
  hard casts; the order WITHIN a phase (M2, M3) is still the open part of Q9.
  Follow-up, USER 2026-12-22, verbatim: *"I don't think we need to do greedy to prune this. We can prune the earlier
  timings after verifying that they are worse. This is not actually a greedy decision, just a provider heuristic that
  we can test. That said, it is a really important rule and I'm sure we won't be able to test it in every case. I
  believe we can verify that it holds, though, and logically it does as well. But where this can go south is if we miss
  a benefit for the opponent or a detriment for us from waiting or on the other end overcorrect for a perceived
  benefit/detriment and cast too early."* -> **(3) is REPLACED: the rule is a PRUNE, not a tie-break.** A provider
  heuristic removes the earlier timings of an action when a premise check says waiting loses nothing; the search still
  branches over everything that remains ("hold" / "do nothing more" is never pruned). It is built as a lever, verified,
  then turned ON (the USER agrees with the rule; the data has to show it holds). **The premise check is the crux**: it
  is a per-card, side-agnostic list of what acting EARLY gains or what WAITING costs (e.g. the creature attacks or
  blocks this turn, a lord pumps this turn's attackers, a cantrip's draw informs later choices this turn, mana that is
  free now and not later, an opponent window that closes such as a discard or counter becoming live, a Vial counter
  that will not match later). When any applies, the earlier timing stays. **Verification targets BOTH failure modes the
  USER named:** (a) MISSED benefit/detriment -- the prune removed an earlier timing that was really better: DPE on
  every pruned decision (large budget, both timings kept) plus a paired A/B; every non-clairvoyant loss is root-caused
  (on a second seed set first, and on both sides) and fixed by adding the missed item to the premise list; (b)
  OVERCORRECTION -- the premise list claims a benefit that is not real, so the prune keeps an early timing and the
  engine casts too early: count the decisions where the premise kept an early timing and the engine took it, and
  check a sample by DPE for whether the later timing was in fact as good. Both counts and the A/B come back to the
  USER with numbers.
  Second follow-up, USER 2026-12-22, verbatim: *"But essentially this does make sense because it fits with how a human
  plays. A human typically makes a plan from what the cards they have in hand and then plays out the spells as late as
  they can without suffering any drawback. This means a lot of things get cast main 2. Sometimes you need to cast
  something earlier because of mana being lost across phases. The human usually plays cantrip draw effects before any
  of the other spells (even if they are instant) to solidify the plan. Note that in counterspell decks draw is handled
  differently, you instead hold the draw until you see whether you need to counter something and draw at their end of
  turn if not. That can even make sense if you have no counterspell in hand because the opponent usually doesn't know
  whether you do or not."* -> additions to the premise list and the prune: (i) **mana lost across phases** is an
  early-timing reason (mana that empties from the pool at the end of a step or phase, e.g. a ritual's or a land's
  mana that only exists now); (ii) **cantrips go FIRST** (draw effects, instants included, before the turn's other
  spells, to firm up the plan): for a cantrip, drawing early IS the benefit, so the prune never pushes a cantrip later
  than the turn's other spells; (iii) **counterspell decks are the exception to (ii)**: a deck that holds up counter
  mana keeps its INSTANT draw effects until it sees whether it must counter, and draws at the opponent's end step if
  not, even with no counterspell in hand (the opponent does not know whether it has one). Which decks count as
  counterspell decks is a per-deck property. Third follow-up, USER 2026-12-22, verbatim: *"Our opponent model does
  experience the effect of a bluff, though, since some of the futures will have disruptive cards in hand. I guess we
  are lacking a serious counterspell deck, though."* -> (a) correction: the bluff IS priced -- the opponent's sampled
  futures redraw our hidden hand, so some of them hold a counter and the opponent plays around it; (b) ~~no deck in the
  small set is a counterspell deck (Unpredictable Cyclone's single Remand does not make it one)~~ -- CORRECTED below:
  the parent misread the list; Cyclone runs FOUR Remand.
  Fourth follow-up, USER 2026-12-22, verbatim: *"The counterspell deck thing is actually more of a "your deck is filled
  with instants". When that is the case you may as well hold the draw until the end of turn or, if you have enough
  mana, when you really need an answer."* -> the property is an INSTANT-HEAVY deck, not a counterspell deck. In such a
  deck an instant draw is held to the opponent's end step, or, with mana to spare, until an answer is really needed
  (dig at instant speed in response to the threat). Small-set instant counts (nonland cards, main deck): Unpredictable
  Cyclone 15/39 (4 Brainstorm, 4 Remand, 4 Brainsurge, 1 Long-Term Plans, 2 Seething Song); Midrange Burn 14/38 (4
  Lightning Bolt, 4 Searing Blaze, 2 Price of Progress, 2 Fireblast, 2 Magma Jet; no instant draw, Magma Jet scries);
  Merfolk 2/41; Stompy 4/47 (Worldly Tutor); EE 4/39 (Force of Vigor). So Cyclone is the one candidate with instant
  draws -- QUESTION for the USER (below).
  Fifth and sixth follow-ups, USER 2026-12-22, verbatim: *"The end of turn draw case I was thinking of is where it taps
  you out, but you may as well cast it earlier (in response to a threat for example) if you don't have answers and
  have some extra mana."* and *"Counterspell decks particularly can benefit from drawing in response to a spell as long
  as it is one you want to counter. If you don't care then the draw can wait."* -> the held instant draw has these
  windows (searched, with hold beside them): (1) the opponent's END STEP, the default when the draw would TAP US OUT
  (nothing is lost by waiting, and mana held all turn kept every answer live); (2) EARLIER, e.g. in response to a
  threat, when we hold no answer in hand and have mana to spare after the draw (dig for one); (3) for a counterspell
  deck, IN RESPONSE TO A SPELL WE WANT TO COUNTER (draw into the counter, or into a better one, while the spell is on
  the stack); a spell we do not care about does not open a window, and the draw keeps waiting. The premise check for
  pruning the earlier timings uses exactly these: an earlier draw is pruned only when it would tap us out, or when we
  already hold an answer, or when the spell on the stack is not one we want to counter.

## E. Evaluating changes in 1v1 (proposal, answering Q1's concern)

Why whole-game A/Bs are weak here: a duel game is long (EE-Cyclone ~1,500 CPU-s/game), and most paired games that flip
are churn: once any decision differs (a fetch shuffle, a different K-sample), every later draw and decision differs too,
so a flip mostly measures noise from AFTER the change acted. 160 pairs gave a 95% CI of about +-4.6 pp; detecting a
2 pp effect would need thousands of games.

**Proposed standard: divergence-point evaluation (DPE).**
1. Run the paired A/B as now (same deals both arms).
2. For every pair, find the FIRST decision where the arms differ (traces already give this).
3. Snapshot the game just before that decision. From it, play M continuations (e.g. 16-32) for EACH arm's choice, with
   the hidden information (library order, opponent's hand where unknown) re-drawn identically across the two arms
   (common random numbers), both sides on the default engine afterwards.
4. The win-rate difference between the two choices from that point is that decision's value; averaging over all
   divergences estimates the change's effect, with a CI, and lists the worst decisions for root-causing.

Why it is better: it removes all variance from before the divergence, gives M samples per divergence instead of one,
and attributes the effect to the decision the change actually made. It also fits the adoption bar (the d8 b0 recovery
check runs on the same snapshots).

Needs: a duel state snapshot/resume at a decision point plus a hidden-info re-draw. Partly exists (viewer
search-from-here, fixtures resumed mid-turn); to be checked and finished.

Complements: (a) seat swap (both decks as side A and B) to remove the seat effect; (b) for pure ORDER changes, an
agent (claude-play style) judges each divergent decision, which is cheap and catches "obviously worse" choices.

**Default: build DPE next (measurement infrastructure, not a play change), then use it for every user-owned lever
below.** Tell me if you prefer another route.

## Q2. DUEL-FETCH: when a fetchland is cracked in a duel, take a basic when the dual is not needed

* **Rule (`MTG_DUEL_FETCH_DEFER`, default OFF).** Goldfish always fetches the shock dual (paying 2 life), because life
  never matters in a goldfish. In a duel the rule fetches a BASIC and defers the dual when the colours the dual would add
  are already covered, and covered SIMULTANEOUSLY for the spells in hand (board + lands in hand + what the remaining
  fetches can still reach, one land per turn). Otherwise it takes the dual. A Five Colour duel variant of its fetch
  doctrine does the same, so it only rarely takes a basic (your words: "Five Colour would be a good example where you
  can only rarely afford to get a basic"). Goldfish keeps the existing doctrine unchanged (your clarification).
* **Data (Five Colour vs the review opponents, 97 paired deals):** wins 30 -> 32 (+2.06 pp, 95% CI [-1.98, +6.10]),
  3 flips to Five Colour / 1 against; basics fetched 0 -> 14 of 112 fetches; total fetch life paid 259 -> 238; CPU 1.045x.
  On EE it is inert by construction (EE's search already branches over its fetch targets).
* **Question A:** default ON? **Recommend ON.**
* **Question B:** against every opponent, or only against opponents that pressure life (burn, aggro)? The deferral only
  happens when the colours are already covered, so it costs nothing in mana; life saved matters most against pressure
  but is never worthless. **Recommend every opponent.**

## Q3. Own life in the duel evaluation (design question)

* **Today:** the duel search scores a line by turns-to-win and the leaf grade; our own life only matters if a line
  shows us dying. So 20 life and 3 life look equal if neither dies within the horizon. Burn exposed it: 8 of 13 EE losses
  to Burn ended at 0 or -1 life.
* **Already built (WP-L):** fetched shocks can enter tapped (searched), pain lands pay the least damage, and
  `MTG_DUEL_LIFE_TIE` (Q-pending, after its A/B) breaks EXACT ties by life kept.
* **The question:** should I design a real own-life term in the duel evaluation against life-pressure opponents
  (for example the value of a line minus a penalty that grows with the opponent's visible damage potential: burn in
  their deck, power on board, versus our life), measured with DPE and adopted by you? It is a heuristic evaluation
  term, so its default and weight are yours. **Recommend yes, after Midrange Burn is at stage 2** (it is the set's
  life-pressure deck now that Burn is out).

## Q4. E1: threat tiers for removal and bounce targets (EE's side)

* **What it is (`MTG_DUEL_THREAT_ORDER`, default OFF; an ORDER, nothing removed).** Removal, bounce and exile targets are
  ordered by a declared threat tier instead of battlefield order. EE's list: T1 Opalescence (when paired),
  Enchanted Evening, Parallax Wave (value rises with fade counters and with the remover's cards it holds), Oblivion Ring
  (worth what it holds); T2 Enchantress's Presence, Sterling Grove; T3 Wild Growth / Utopia Sprawl (T2 while EE is
  short of mana), Exploration, nonbasic lands.
* **Data (100 EE-Merfolk deals):** E1 on EE's side only: +1.0 pp [-1.0, +3.0], 1 flip, CPU 0.99x. Most of the earlier
  +4 pp came from Merfolk ALSO using it, and that root-caused to an engine defect (bounce targets were never searched;
  fixed in plansig, landing).
* **Amendment (proposed with it):** tiers depend on the kind of answer. Against a TEMPORARY answer (Sink into Stupor's
  bounce): first a Wave or O-Ring holding the remover's own cards (they come back); a lock piece is T1 only when its pair
  is on board; an unpaired Opalescence ranks below Enchantress's Presence.
* **Question:** adopt E1 with the amendment for EE? Default OFF. My read: small positive, cheap, the amendment fixes the
  one bad case; worth adopting after a DPE check.

## Q5. MER4: Merfolk's land-hate target order

* **What it is (`MTG_DUEL_MER4`, default OFF; an ORDER).** When Spreading Seas or a kicked Tide Shaper turns an opposing
  land into an Island, rank first an EE land enchanted by Utopia Sprawl (an Island is no longer a legal host, so the
  Sprawl falls off), then EE's dual (its white source).
* **Data (100 EE-Merfolk deals, Merfolk side only):** EE -5.0 pp [-10.8, +0.8]; 7 flips to Merfolk, 2 to EE; CPU 0.95x.
  It makes the OPPONENT play better.
* **Question:** adopt for Merfolk? Default OFF. **Recommend ON** (a stronger, more honest opponent is the goal for review
  play, and the rule is sound Magic).

## Q6. P1: EE land-drop prune -- ANSWERED (default ON; see Answered)

* **What it is (`MTG_EE_LANDDROP_P1`, default OFF; a lossy PRUNE).** At a search root where EE has a land in hand, has not
  played one this turn, the opponent has no hand disruption and EE has fewer than 6 lands, plans that skip the land drop
  are removed. "Do nothing more" (the idle pass) stays; which land to play stays searched. Your earlier words: "Can you
  give me an actual reason to hold lands beyond trying to fake out another deck? ... If not, why would we not want to try
  this?"
* **Data (83 paired deals):** 37 vs 38 EE wins, -1.2 pp [-5.3, +2.9]; flips 1 to EE / 2 to the opponent, none caused by a
  pruned better line; duel CPU 0.82x (18% cheaper).
* **Known reasons to hold a land in EE** (from the land-tie root cause): Enchanted Evening + Opalescence turns lands in
  hand into the post-wipe mana; Calming Verse needs an untapped land; a fetch costs a life against burn. P1's premise
  (land count < 6, no disruption) leaves most of these out.
* **Question:** default ON? **Recommend ON** (cheaper, no measured loss, matches your intuition).

## Q7. K (number of clairvoyant samples per decision): run the A/B? -- ANSWERED (run when CPU allows)

* **Background.** Each duel decision is scored over K = 8 sampled hidden states (opponent hand, library orders); the
  plan that wins the most samples is played. Census of 279 root decisions: 88 were decided by sample results; dropping
  ONE sample flips 28% of those, dropping two flips 43%; 3 of 40 games were derailed by 1-2 bad samples. Bootstrap
  agreement with the full answer: 0.87 / 0.90 / 0.92 at K = 8 / 12 / 16.
* **Cost:** the A/B is 600 games (K 8 / 12 / 16), about 214 core-hours, ~9 h of the box. Higher K costs CPU in every
  game (roughly linear in K).
* **Your earlier words:** "If there is a tendency to get drawn away by 1-2 bad rollouts it might make sense to have
  enough that these don't derail sensible play."
* **Question:** run it? Default: queue it after the current A/Bs. With DPE built first, the same question can be
  answered much more cheaply (only the decisions where K changes the choice).

## Q8. B1 (Burn's Searing Blood + Searing Blaze) -- CLOSED

B1 concerns Searing Blood, which only the agent-built Burn list plays. Midrange Burn does not run it. **Proposal: close
Q8**; the cap-only lever stays OFF and unused. (Detail kept in logs/duel/burn-order/burn-order-handoff.md.)

## Q9. Merfolk cast order (drafted full list, one item per position) -- ANSWERED (see Answered)

Today 7 creatures share one rank and Vial / Seas / Sink share another, so hand order decides. The draft:
1 land drop; 2 Aether Vial put (one per turn, any creature except Phantasmal Image); 3 Silvergill Adept; 4 Spreading
Seas; 5 Sink into Stupor (main-phase, permanent mode); 6 Vodalian Hexcatcher; 7 Lord of Atlantis; 8 Master of the Pearl
Trident; 9 Merfolk Mistbinder; 10 Tide Shaper; 11 Cosi's Trickster; 12 Kumena's Speaker; 13 Aether Vial (cast);
14 Phantasmal Image (cast or Vial put); 15 Waterlogged Grove draw.
* **M1:** Seas and Sink BEFORE the creatures (draw first; change EE's board first: a bounced O-Ring/Wave returns our
  exiled creature before the lords and Image arrive). Default yes.
* **M2:** a Vial put first (free, and a put Silvergill draws before the reveal is needed), Image always last (it copies
  the best creature on the final board). Default yes.
* **M3:** Hexcatcher first among the lords (its tax counter is live in the duel and covers a pitched Force of Vigor);
  the alternative is the four lords by name. Then the islandwalk lords before the +1/+1-only lord (evasion against
  Opalescence blockers). Default yes.

## Q10. Unpredictable Cyclone cast order (duel) -- ANSWERED (see Answered)

Draft: 1 Long-Term Plans; 2 Ponder; 3 Brainstorm; 4 Brainsurge; 5 Remand (self-target, riding a spell); 6 land drop;
7 Seething Song; 8 Toxic Deluge; 9 Unpredictable Cyclone; 10 Curator of Mysteries (hard cast); 11 Street Wraith (hard
cast); 12 Ulamog, the Ceaseless Hunger; 13 Ulamog, the Infinite Gyre; 14 Emrakul, the Aeons Torn; 15 cycle Curator;
16 cycle Street Wraith; 17 cycle Xander's Lounge; 18 cycle a surplus Cyclone; 19 Myriad Landscape activation.
* **C1:** use it in duels (it is your 10-29 draft plus Deluge and Myriad Landscape). It fixes the generic order casting
  an Eldrazi before the Song that pays for it. Measured neutral in goldfish (Q63). Default yes.
* **C2:** hard-cast Curator / Street Wraith right after the draws and BEFORE the Song (6.5) instead of after Cyclone?
  One slower game points that way. Default: keep after Cyclone until measured (DPE).
* **C3:** draw turns keep a SEARCHED order (your 11-17 ruling), so 2-5 apply only to the playout. Default keep.
* **C4:** Toxic Deluge after the Song (the float pays {2}) and before Cyclone and every creature (under EE's Opalescence
  our Cyclone is a 5/5 creature; a creature cast after the Deluge is unaffected). Default yes.

## Q11. Stompy -- ANSWERED (see Answered)

* **S1:** two Natural Orders with different targets are ordered by target NAME (Craterhoof before Ghalta), which is
  backwards (a 2HG game lost 29 vs 30 trample damage). `MTG_STOMPY_NO_TARGET_RANK` (default OFF, unmeasured) orders them
  by the targets' own cast-order slots, then name: the tie-breaking you asked for ("We should do the tie breaking").
  Default: adopt after a measurement.
* **S2:** Apex Altisaur's fight is a no-op in the engine. Against Opalescence (EE's enchantments are creatures) the
  fight + enrage chain is live removal. Should it be implemented for duels? It is a card-model gap (completeness), so
  my default is YES, implement (no order change). Tell me if you see it otherwise.

## Q12. Cyclone: end-step cycling only while a Cyclone is on the battlefield -- ANSWERED (ON; see Answered)

* **What it is (`MTG_DUEL_CYCLE_NEEDS_REPLACER`, default ON per the answer above; a PRUNE on the opponent's-turn window).** WP-C2 made
  instant-speed cycling possible at EE's end step. With no Cyclone on the battlefield, cycling is only a draw, and the
  end-step scorer (two responder turns, K=8 sampled hidden zones in the cited WP-C2 run) failed to value that a cycler (or a spare Cyclone) is
  worth far more held for a Cyclone turn. The lever allows end-step cycling only while a Cyclone is out. Decks without a
  Cyclone-style card are untouched.
* **Data:** 2 of 5 Cyclone test games flipped Cyclone win -> EE win under WP-C2 (e147 cycled a Street Wraith; e017
  cycled its only Cyclone); with the lever on both replay their pre-WP-C2 games exactly (Cyclone wins). The census
  carries an 80-game CNR arm (every Cyclone pairing, both seats) for a wider read.
* **Longer-term fix:** test a deeper end-step evaluation or a held-cycler value in Cyclone decks against the K=8,
  two-turn baseline; the original two failures are not evidence that K=1 caused the picks.
* **Question:** default ON for Cyclone? **Recommend ON** once the census arm confirms.

## Q13. Cyclone's Toxic Deluge levers (ab3 finished 2026-12-22) -- ANSWERED (all four ON; see Answered)

* **What they are** (all default OFF, Cyclone's side): `MTG_DUEL_DELUGE_RANKS` (Deluge's put-back/discard rank comes
  from the opponent's board power instead of "dead card"; your ruling asked for this), `_LTP` (Long-Term Plans may fetch
  Deluge when it is good and a Brainstorm-style card can reach it), `_FETCH` (Scalding Tarn admits a black source when a
  Deluge in hand has none), `_CYCLE` (Street Wraith may cycle to reach a Deluge known on top).
* **Data** (EE vs Cyclone, 40 paired deals, EE = side A; counts are EE wins, so fewer = better for Cyclone):
  * all OFF: EE 31/40 (Cyclone 9).
  * RANKS+LTP+FETCH ON: EE 32/40 (Cyclone 8), -2.5pp for Cyclone, 95% CI [-13.6, +8.6]; flips 3 to EE / 2 to Cyclone;
    30 of 40 games play differently; CPU +2.9%.
  * + CYCLE: EE 31/40 (Cyclone 9), the same as all OFF; vs the three alone 1 flip to Cyclone, 38/40 identical.
  * Every difference is inside noise; 40 deals cannot resolve an effect under ~10pp.
* **Question:** default for the four? **Recommend all four ON**: they implement your Deluge ruling, they are
  outcome-neutral at this sample (all four together = all OFF, 31 vs 31), cost ~3-6% CPU, and the census / DPE will give
  a wider read later. Alternative: keep OFF until a larger sample.
* **Also from ab3 (no question, a correctness fix):** the NC redraw fix changed no winner in 200 paired games (0 flips;
  188 of 200 identical) at CPU ~+0.5%. It is already in the integration branch.

## Q15. Is Unpredictable Cyclone "instant-heavy" (hold its instant draws)? -- ANSWERED: no (see Answered)

15 of its 39 nonland cards are instants: 4 Brainstorm, 4 Remand, 4 Brainsurge, 1 Long-Term Plans, 2 Seething Song.
Under the USER's instant-heavy rule its Brainstorm / Brainsurge would wait for the opponent's end step (or for when an
answer is needed), instead of going first as a cantrip. Proposed default: YES, with the windows above (end step when
it taps us out; in response to a threat with no answer and spare mana; in response to a spell Remand should hit),
plus one exception for Cyclone's own turn: a draw goes early when it can change THIS turn's play (the land drop is
still unmade, or it could find the Cyclone / Seething Song that goes off this turn with the mana on hand). Midrange
Burn has as many instants but no instant draw, so the rule does not touch it.

## Pending data (questions once their runs finish)

* **WP-L item 3 `MTG_DUEL_LIFE_TIE`:** exact ties on win turn and leaf grade broken by own life kept, vs life-pressure
  opponents.
* **WP-A:** `MTG_DUEL_HEX_TAX_ORDER` (ordering around Vodalian Hexcatcher's tax), `MTG_DUEL_WAVE_LOOP_HOLD` (attackers
  hold back from a live Wave + Opalescence loop; attack-trigger creatures still attack).
* **Terastodon:** Q1 the "worth more than an Elephant" prune; Q3 Call of the Wild / put paths.
