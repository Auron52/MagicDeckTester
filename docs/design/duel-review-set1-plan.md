# Duel review set 1: merged fix plan (2026-12-20)

Review set 1 (USER 2026-12-20): Enchanted Evening (side A) against Stompy Surprise, Merfolk, Unpredictable Cyclone and
Burn. The goal, in the USER's words: *"make the engine truly play well on a smaller set of decks first and this will
provide a foundation to build out the full set. While we are doing so we also want to consider some prunes to make it
act smarter in general."*

Sources: the four audits in `logs/duel/review-set1/{stompy,merfolk,cyclone,burn}-audit.md` (plus `spirits-partial.md`
for when Spirits returns). Each was read against the set4 traces (commit 6817272e6) and re-checked at c40293560.

## Verdicts

None of the four matchups is ready for game review yet. EE's own lock play (Force of Vigor, the Wave + Opalescence
loop, Enchanted Evening) is close to right. The opponents mostly still play like goldfish decks.

| Matchup | What blocks review |
|---|---|
| Stompy | Terastodon cannot target EE's permanents; the MDFC land always pays life; the end-step Wave loop is missing from the viewer file |
| Merfolk | Spreading Seas / Tide Shaper only ever hit Merfolk's own lands; neither side sees the other's visible instant-speed interaction |
| Cyclone | Toxic Deluge not castable; no instant-speed cycling or draws; Remand never held up; Force of Vigor may target Emrakul |
| Burn | Goblin Guide's reveal is a no-op; Burn plans into a face-up Wave; EE's own life is never priced; Burn's goldfish mulligans |

## Work packages (no USER decision needed: completeness or rules correctness)

Each is GENERAL (a reusable foundation) unless marked.

* **WP-A: Model the defender's visible instant-speed interaction.** (Merfolk F2, Burn #2, Stompy e002.)
  * The other side's permanents reach the search without their abilities (`DuelChannel.cpp:348-350`).
  * At least a Parallax Wave with counters (and the Wave + Opalescence loop), Hexcatcher's tax, Vial puts and the
    Force of Vigor pitch must be modelled.
  * First step: the "this-turn kill" first-option commit is not trusted while the defender shows an untapped answer.
  * USER ruling 2026-12-13: *"Yes, it should."* Adoption needs a paired A/B.
* **WP-B: Small rules and engine fixes.**
  * Force of Vigor's legality checks protection (Emrakul) (`SpellEffects.h:24058`).
  * An MDFC land face with "pay N life" offers pay and tapped (`TurnSolver.cpp:111673`, fold `:109651`).
  * Goblin Guide's reveal through a duel message to the owner's state.
  * Root-cause the Wild Growth that was chosen but never cast after a mid-turn fetch (Burn e172 T1).
  * Annihilator / edict candidates: the 24 cap, and the sound fold "sacrifice the host, keep the Aura" is never better
    than the reverse. The value ORDER needs an A/B.
  * Land-hate and islandize effects list the opponent's lands first (an ORDER), plus the sound fold "never islandize a
    land that is already a basic Island". MER4 (Sprawl land first) is Merfolk's refinement and goes to the USER with
    its numbers.
  * The end-step sweep window (WP9) is written as viewer Steps (`DuelRunner.cpp:4044`); needed before any EE review.
  * Stale card notes the viewer shows (Force of Vigor's pitch, Elderscale, Hornet Queen, Sterling Grove, Calming
    Verse).
* **WP-C1: Toxic Deluge.** Bring the implementation over from `origin/phase-1-2-deck-analyzer` (modelled since
  2026-12-04), then WP13 (Cyclone casts it under USER ruling 2), then EE's `MassThreat` reader so the Wave can save
  EE's creatures from it.
* **WP-C2: Instant-speed actions of the non-active side** (card-driven, `OpponentResponses`):
  * cycling at the end step and in response to removal;
  * instant draws at the end step (Brainstorm, Brainsurge, Long-Term Plans);
  * Sink into Stupor's permanent mode at the end step;
  * Hexcatcher as a plain flash creature;
  * Vial put in response to a spell;
  * Waterlogged Grove's draw;
  * Vial / Soulstoke puts of creatures with an enters trigger that acts on the other side (Spirits' main gap; Phantasmal
    Image for Merfolk).
* **Already running:** Terastodon's opposing targets (wip/duel-terastodon, including put paths and the EtbTrigger window
  for put creatures). ST3 (adopted, wip/duel-stompy-st3 8121ac188; lands with the next batch). Threat tiers (4-arm A/B
  vs Merfolk). Land-drop prune (census resuming, then A/B).

## After the foundations (each needs an A/B; some need the USER)

* **Value held interaction and resource denial in the own-turn search** (Cyclone's Remand, EE e017 holding Enchanted
  Evening). Option (a) a plan-dependent opponent forecast; option (b) a reactive-reserve leaf term (heuristic, so
  USER-owned). Large.
* **Price own life against a life-pressure opponent** (Burn: 8 of 13 EE losses ended at 0 or -1). First a tie-break
  among equal plans (an order); the two lossy prunes (shock only as an accelerant, keep the needed blocker) after data,
  with the USER.
* **EE valuation:** Oblivion Ring is worth the card it holds (today 0); the Wave's last counter is priced while it holds
  opposing cards. A d8 b0 repro first (Merfolk e057 r5).

## Waiting on the USER

* **Burn's duel mulligans** (Burn audit Q1): (a) a DuelBase keep floor, (b) a duel keep table later, or (c) leave as is.
  The default is (c) until the USER answers.
* **EE's keep and bottoming** (deferred by the USER earlier): a reviewer will see one-land fives and bottomed
  Opalescence / Enchanted Evening.
* **Opponent-side rules, per deck:** MER4 (with its A/B), Cyclone's Remand rules (no self-Remand on a cantrip; Remand
  ranks higher against lock decks), Burn's Volley hold vs a land wipe, Stompy's tutor pool (Terastodon vs Wave /
  Opalescence / Evening; Hornet Queen vs animated attackers), the Terastodon "worth more than an Elephant" prune.
* **Land-drop P2** (play the land before "do nothing more" is offered).

## General prune candidates collected (proposals: each needs data and USER approval)

From the audits' section 5 (details and risks there):
* Stompy audit P1: when no line wins, "do nothing" must not beat free development (EE skipped T1 Wild Growth twice).
* Stompy audit P2: removal never targets one's own permanent while an opposing target exists (declared own-use cases
  excepted).
* Stompy audit P3: pay life for an untapped land only when the mana is used this turn.
* Stompy audit P4: a land-drop prune must allow holding an MDFC as a spell.
* Cyclone audit: when sacrificing, give up an Aura before its host; sacrifice order by the owner's value; never spend
  the last counter on one's own turn; a counter-target worth floor; cast-the-lock ordering for lock decks.
* Burn audit G1-G6 and Merfolk audit G1-G7 (see the files).

## Then

Regenerate traced games at the new tip for the picks named in each audit (Stompy e002 e072 e098 e117; Merfolk e049 e057
e173 e061; Cyclone e017 e105 e147 e117; Burn e196 e029 e186 e172), preferring deals where EE keeps seven. Restart the
viewer from the primary checkout once everything has landed there, and give the USER curated links.

## USER rulings 2026-12-20 (morning)

* Burn duel mulligans: *"I would just leave it as-is pending a new mulligan table that we will eventually generate more
  applicable to 1v1. Frankly all decks have some kind of problem with goldfishing and burn is far from the only one."*
  -> (c), no keep floor.
* Keeps in review games: *"No issues with keeping the wrong hand for now are concerning to me. The main thing is that we
  get good play with what we do end up with. The mulligans will fall into place once we figure out how we want to
  generate it."*
* K for EE duels: *"Maybe, but perhaps we don't even want 16 samples, but 12 or something else. It really comes down to
  how much value this provides in terms of winning, which I'm not sure of. If there is a tendency to get drawn away by
  1-2 bad rollouts it might make sense to have enough that these don't derail sensible play"* -> measure K 8/12/16.
* Aggregate rule when 1-2 samples win: *"Yeah, I don't think this should change."*
* Land holds: *"Can you give me an actual reason to hold lands beyond trying to fake out another deck? (cards in hand
  against counterspells, maybe holding keeping extra lands vs mass land destruction) I can't think of any. If not, why
  would we not want to try this?"* -> the EE land-drop prune is to be tried (P1 is that prune; its A/B is queued).
* Orders: *"For an order I want a full list with one item per position always."*; *"Exactly, ties are broken my hand
  order or something that isn't useful. We should do the tie breaking."* -> wip/duel-castorder (EE full order + drafts
  for the four opponents).
* EE order revision: *"We should include abilities in the list. (like Sterling Groves tutor and Parallax Wave) Also Force
  of Vigor before Enchanted Evening makes no sense. we should be using it to destroy the best permanents when those are
  cast together. Granted this will only rarely come up (hardcasting force on the same turn as Enchanted Evening) but we
  should try to make it as correct as possible."*
* *"we need to allow tutoring in the upkeep with Sterling Grove if we didn't have extra mana last turn."* and *"if we kill
  the lands by casting an enchantment we must pull mana out of them first. So for example, Enchanted Evening + Calming
  Verse should be allowed even if Opalescence is out, since we can float the mana."* -> wip/duel-ee-lockmana.
* EE cast order, settled for now (USER: *"Sounds good. I think we'll stick with that for now."*): 1 Land drop, 2 Idyllic
  Tutor (range: behind the mana source it needs), 3 Enchantress's Presence (range: behind Sprawl / Wild Growth /
  Exploration when their mana is needed), 4 Utopia Sprawl, 5 Wild Growth, 6 Exploration, 7 Sterling Grove (cast),
  8 Sterling Grove: tutor ability, 9 Oblivion Ring, 10 Parallax Wave (cast), 11 Enchanted Evening, 12 Force of Vigor (hard
  cast), 13 Calming Verse, 14 Opalescence, 15 Parallax Wave: exile ability. A Grove already out is used in upkeep / at
  the opponent's end step (searched option). USER: *"Maybe there is some edge case with the Sterling Grove where you need
  to draw a land or something off the top and so don't want to use the tutor in the upkeep to allow for that, but it
  seems unlikely to me. We'll posit that it doesn't exist for now."*

## USER rulings 2026-12-20 (Sunday)

* Destroying our own O-Ring / Wave (Q4): *"No is correct. I don't think we even need to consider Oblivion Ring on our own
  permanents except in response to a sweeper using the combo as discussed before."* -> the Force own-target prune stands;
  the Ring-on-own-permanent option is only for the sweeper-response combo already parked in
  `docs/design/ee-own-ring-combo-uses.md`.
* Toxic Deluge as a Long-Term Plans target (LTP Q5): *"Yes in matchups where it is good and we have a way to get it into
  hand earlier. (like Brainstorm etc.)"* -> Cyclone's LTP may target Deluge, conditional on (a) Deluge being good in the
  matchup (same power read as below) and (b) the deck holding a way to draw the third-from-top card early (Brainstorm
  etc.). WP-C1 follow-up.
* Cyclone's put-back / discard ranks treating Deluge as dead: *"Yes, this is a tricky case but we cannot leave those
  heuristics as-is for 1v1. Instead we should be looking at the board and deck profile of our opponent and deciding the
  power level of Deluge in that context."* -> in duels Deluge's put-back / discard rank comes from the opponent's board
  and deck profile (creatureless opponents: low; creature decks such as Merfolk / Stompy: high. EE is NOT creature-light once
  Opalescence animates its enchantments; the WP-C1 agent counts those bodies, as OpponentProfile already does -- my
  earlier "EE: low" gloss was not the USER's words), not the
  goldfish "dead card" rank. WP-C1 follow-up.
* MER3: the USER asked what it is (*"I don't know what this is."*) -> explained in chat with the threat-tier data; still
  open.
* Deluge's real-world weight (USER, same day): *"I can tell you that Lifegain Heliod Combo and Cyclone decks were
  approximately even when I built them and a big reason where the Toxic Deluge plays buying multiple turns. Most games
  that spell dropped were simple wins for Cyclone."* -> calibration target for the Deluge power read: against a creature
  combo deck Deluge is a top card (multi-turn tempo swing, usually game-winning when it resolves), and Cyclone vs Lifegain
  Heliod Combo should sit near even. Heliod Combo is not in any duel manifest yet; when it joins, check (a) the matchup
  rate and (b) Cyclone's win rate in games where Deluge resolves.
* USER correction on the size of the swing: *"Not really several, but it often does buy 2-3 turns which is usually enough
  to go off. Sometimes it could be even more if the opponent really committed everything to the board."* -> the
  calibration is "Deluge typically buys 2-3 turns, more when the opponent has committed its whole board", and its value
  scales with how much the opponent has committed to the battlefield.
* USER, scope of the Deluge read: *"Naturally this does not apply to decks without creatures or only a few unimportant
  ones, but it might still have sufficient upside against lynchpin creatures like say Tamanoa in prevent damage."* ->
  the power read is not just creature count: a single lynchpin creature (Tamanoa in Prevent Damage) can carry Deluge's
  value on its own; creatureless decks, or a few unimportant creatures, leave Deluge low.
* USER, Galadriel (future opponent-side rule, not review set 1): *"As a side note, this is not helpful against properly
  played Galadriel, since the opponent should hold her until they can drop a land immediately after. (though against
  discard you may want to do the opposite)"* -> when the Galadriel deck joins duels: against a sweeper deck (Deluge) hold
  Galadriel until a land drop can follow at once (she pays for herself before a sweeper can answer); against discard,
  deploy her early instead of holding her in hand. Record here; build with that deck's duel work.
* USER refinement on the lynchpin example: *"The Tamanoa case is a bit arguable, though. That deck probably loses to
  cyclone anyway and does have multiple ways to get Tamanoas out. A better example could be Hinata, though the deck
  probably also loses to Cyclone most of the time."* -> the lynchpin case is strongest when the creature is a single
  hard-to-replace engine (Hinata) rather than one the deck can re-find several ways (Tamanoa in Prevent Damage); Deluge's
  value against a lynchpin drops when the opponent has redundancy for it. Both of those decks likely lose to Cyclone
  anyway, so this is a tie-break consideration, not a matchup driver.
* USER, same thread: *"Most key lynchpin decks also run a bunch of other creatures. So even cards like Mirrorwing Dragon
  or Zada would have other critters on board. That said, those with just a little help would be worth wiping."* -> the
  read is the WHOLE committed board: a lynchpin plus a little support already makes the wipe worth it, so the power read
  does not need a separate lynchpin special case so much as a board value that counts the lynchpin heavily and adds the
  supporting creatures.
* MER3: *"For MER3 I think its fine to leave off."* -> MER3 stays OFF (not adopted); the USER asked why the one flipped
  game (deal 080) was lost -> root-caused in chat.
* Deal 080 (the one MER3 flip, M arm lost / E arm won), root cause from the traces
  (build/scratch/duel/threat-tiers/ab/trace/TT{E,M}__merfolk__080_gi680_duel.json): not a removal choice. EE's T1 land
  changed (M cracks Windswept Heath for an untapped shock land, 20 -> 17, where Foothills -> basic Forest at 19 cast the
  same Wild Growth), then EE in M skipped its land drop on rounds 3 AND 4 while holding Forest + Wooded Foothills, did
  nothing at all in round 4 at 5 life (Wild Growth in hand), and the draws diverged after E's round-3 fetch shuffle.
  M dies at exactly 0 on round 7. Follow-up: replay this deal (M flags) with the land-drop prune P1 on once its A/B
  reports; the held lands are exactly what P1 removes.
  USER correction on the T1 fetch: *"That isn't entirely correct. Sometimes you want the dual for future turns."* -> the
  T1 shock-dual fetch is a legitimate searched choice (fixing for later turns, e.g. EE's WW spells), not a defect;
  deal 080's actionable defect is the held lands (rounds 3-4) only.
  USER, same thread: *"But, if you already have the other colours you need in hand or board or additional fetchlands
  that can get them we can defer it as needed."* -> duel fetch rule (DUEL-FETCH): the goldfish rule "shock over basic"
  assumed no life term (*"Even if you pay every fetch + shock cost you will still have remaining life"*), which does not
  hold in a duel. In duels, take the basic and defer the dual when the colours the dual adds are already covered (on the
  board, by a land in hand, or by a remaining fetchland that can still reach a source of that colour); take the dual
  when it is needed now or no deferral path is left. Under construction on wip/duel-fetch-defer (A/B before adoption;
  the deal-080 M arm is its first test case).
  USER addendum: *"As long as we don't need them all at once anyway."* -> the deferral holds only if the remaining
  sources (board + lands in hand + what the remaining fetches can still reach, one land per turn) can pay the colours
  SIMULTANEOUSLY when the hand's spells need them (e.g. Wave's {W}{W} plus a {G} spell the same turn), using the same
  simultaneous pip matching the goldfish fetch rank already does; otherwise take the dual now.
  USER addendum: *"In decks with more than 2 colours you much more often need to get multiple shocks taking 6 or more
  damage."* -> the deferral must not starve a 3+ colour deck: with basics covering one colour each, the simultaneous-need
  check will usually demand the duals there, and that is the intended outcome (DUEL-FETCH mostly bites on 2-colour decks).
  USER: *"Five Colour would be a good example where you can only rarely afford to get a basic."* -> Five Colour is the
  3+ colour test deck for DUEL-FETCH: the rule should almost never pick a basic there.
* USER, general: *"We may need to fiddle with the existing heuristics for 1v1. It's important that we don't just take the
  goldfish heuristics at face value. The existing five colour heuristic does not consider life loss."* -> standing
  instruction for every duel deck: audit each goldfish heuristic for a goldfish-only premise (life loss ignored, no
  blockers, no interaction) before using it in duels. Life-blind ones (fetch / shock picks, pain-land taps, Five Colour's
  own fetch doctrine) get a duel variant. DUEL-FETCH covers the generic fetch rank and must also propose one for Five
  Colour's doctrine.
  USER clarification: *"Or rather, we should have both, goldfish should maintain the existing one and five colour should
  occasionally grab basics to minimize life loss."* -> two variants side by side: goldfish keeps the existing (life-blind)
  doctrine unchanged; the duel variant of Five Colour occasionally takes a basic to save life when the colours allow.
* Burn order questions (drafts in logs/duel/cast-order/task2-drafts.md section 4), USER answers:
  * B1 (`MTG_BURN_BLOOD_FIRST`): *"That could be fine, but a lot of the time you want to hit different targets with blood
    and blaze and kill them both. However, if there is one high-value or only target that has 5 or less toughness hitting
    with both, blood first makes sense."* -> Blood-then-Blaze on ONE creature only when it is the only target or the one
    high-value target and toughness <= 5 (2 + 3 landfall); otherwise split Blood and Blaze over two creatures and kill
    both. -> wip/duel-burn-order.
  * B2 (main 2, spectacle live, no land played or in hand: Light Up the Stage before Searing Blaze so an exiled land
    turns on landfall): *"That makes sense to me."* -> build + measure. -> wip/duel-burn-order.
  * B3 (duel, under Opalescence: burn an animated O-Ring holding our hasty creature first, so the creature returns and
    attacks): *"Yes, we should consider this option."* -> make the line findable (searched option, not a forced order).
    -> wip/duel-burn-order.
* Land-drop prune A/B DONE (wip/duel-landdrop 37f72e266; logs/duel/landdrop/findings.md): P1 (no-land-drop plans
  removed at a premise root: land in hand, none played, opponent has no hand disruption, EE land census < 6; idle pass
  kept; land choice searched) pooled 37/83 vs ctl 38/83, -1.2pp CI [-5.3, +2.9], flips 1 to EE / 2 to opp (none from a
  pruned better line), duel CPU 0.82x. -> USER decision: adopt P1 default ON (agent recommends). P2 (also drops the idle
  pass) is NOT adoptable: it violates the hard rule "do nothing more is always an option"; dropped. Deal 080's held lands
  fall exactly under P1's premise (Merfolk has no hand disruption, EE < 6 lands), so P1 removes them by construction; no
  separate replay (the M arm also needs MER3, now off).

## Threat tiers: one-sided arms (measured 2026-12-20)

Same 100 EE-vs-Merfolk deals and binary as the threat-tier A/B. EA = E1 on EE's side only; MB = MER4 on Merfolk's side
only; EAMB = both. The earlier "E" arm had E1 on BOTH sides. EE win-rate deltas, paired:

| Comparison | EE delta | 95% CI | Flips to EE / to Merfolk | CPU |
|---|---|---|---|---|
| EA vs control (E1, EE only) | +1.0 pp | [-1.0, +3.0] | 1 / 0 | 0.99x |
| MB vs control (MER4, Merfolk only) | -5.0 pp | [-10.8, +0.8] | 2 / 7 | 0.95x |
| EAMB vs control (both) | -8.0 pp | [-14.0, -2.0] | 1 / 9 | 0.91x |
| EA vs E (E1 added on Merfolk's side) | -3.0 pp | [-6.4, +0.4] | 0 / 3 | 1.02x |

* Most of E1's earlier +4 pp came from Merfolk also playing E1: three deals (020, 038, 077) flip to EE when Merfolk uses
  it. E1 on EE's own side is +1 pp (one flip). Root-causing the three Merfolk-side flips is owed.
* MER4 makes Merfolk stronger (7 flips to Merfolk against 2).
* USER questions (defaults until answered: both OFF): adopt E1 on EE's side; adopt MER4 on Merfolk's side.
* Root cause of the three E1-on-Merfolk flips (logs/duel/threat-tiers/e1-merfolk-flips.md): the engine's plan dedup
  (`plan_signature_legacy` / `PlanSignatureFast`) has no key for a bounce target, so every "Sink into Stupor -> X" collapses
  to the first target emitted and E1's ORDER acts as a greedy pick. Deal 077 is a real Merfolk misplay (Sink on a lone
  Opalescence; EE recast it). 020 runs through EE's forecast; 038 is lookahead noise. Fixes:
  1. Engine completeness (no USER decision): key bounce / tuck targets in both signatures. Agent on wip/duel-plansig-bounce.
  2. E1 amendment (goes to the USER with E1): tiers take the answer kind. Against a temporary answer like Sink: a Wave or
     O-Ring holding Merfolk's cards first; lock pieces T1 only when paired; an unpaired Opalescence below Enchantress's
     Presence.
  3. Lever hygiene: EE's window menus on Merfolk's turn read Merfolk's levers in-process (split route is right). Same agent.

## USER ruling 2026-12-22 (cast order)

* EE duel cast order (Q1): *"My order is probably good, but we do have a bit of an issue right now evaluating such changes
  in 1v1. I'm not sure of the best way to address that problem."* -> the USER's draft order is ADOPTED for EE duels
  (wip/duel-castorder; `t_ee_cast_draft` default ON when it lands). Evaluation problem: proposal "divergence-point
  evaluation" in docs/design/duel-open-questions-2026-12-22.md section E (default: build it next).
