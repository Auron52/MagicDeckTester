# Five-deck duel cross-pairing preflight (2026-12-22)

This table is the pre-census snapshot for the seven current small-set pairings
that had not been played as of `duel-small-set-stages.md`; the trace notes below
record later results and branch repairs. It names interactions to inspect in
both seat orders when the pooled census finishes.
It does not establish stage 2 or 3: a rule present on a work branch still needs a build, replay and trace audit on
the integrated binary. Use the census gate in `scripts/verify_duel_small_set_census.py` first, then read at least one
fixed-seed trace per ordered pairing and every job with an `unsupported:`, abort or slow-game line.

| Pairing | Decisions and cross-side effects to inspect in both seats | Current work / known gap |
|---|---|---|
| Enchanted Evening–Midrange Burn | Wave can exile Swiftspear or Incinerator; it can exile Chandra only while Opalescence makes her a creature. Burn must time instant removal before Wave or Sterling Grove limits targets; O-Ring can answer Chandra; Force of Vigor can remove two Burn permanents if they are enchantments under Evening; Opalescence changes combat and lets creatures attack Chandra; Price of Progress counts EE's nonbasics and Burn's Fiery Islets; both sides must price life while racing. | No current-set duel had exercised this cell. Midrange Burn's first batch and Codex's planeswalker SBA fixes are still validating. WP-L's 100-deal A/B completed: fetched-shock choice plus pain-aware payment together changed EE wins 51 to 48 (95% paired CI on delta −7.36 to +1.36 pp); the two changes need separate diagnosis before integration. The user's removal-timing prune and Rift Bolt's off-suspend target choice remain open. |
| Stompy Surprise–Merfolk | Hexcatcher counters Natural Order, Turntimber Symbiosis and World War Hulk; Vial puts a lord or Hexcatcher at useful priority; Spreading Seas / Tide Shaper changes a Forest's current type and enables islandwalk; Terastodon can remove Vial, Seas or a land; Apex Altisaur fights lords; Cosi's Trickster sees Stompy's tutor shuffle. | `wip/duel-vial` handles Vial and Trickster but still has a Vial/Image ordering failure. `wip/duel-deluge2` handles Altisaur fights. Terastodon's Natural Order / Turntimber / Call / Ghalta put choices are implemented in unvalidated `wip/duel-tera-put`; exact-head gates and final-tip replay are owed. |
| Stompy Surprise–Unpredictable Cyclone | Remand can stop Natural Order / World War Hulk; Toxic Deluge can sweep mana elves at a life cost; Terastodon can remove Cyclone or mana sources; Apex fights Curator; Cyclone's cast Emrakul takes its extra turn and Ulamog removes permanents. | The hold-Remand line with an end-step draw fallback is still owed by cast-order work. Altisaur and Terastodon put-path choice gaps above apply here. Check that a Deluge forced by the board is reachable through the draw/cycle search. |
| Stompy Surprise–Midrange Burn | Bolt, Blaze and Lavamancer can kill mana creatures before Natural Order; Altisaur chooses fights while retaining enough toughness against burn; Elderscale Wurm's life floor matters; Stompy can attack Chandra; Price of Progress sees Turntimber as a nonbasic land when played as one. | `wip/duel-midburn` is building its first duel batch. Its audit still lists suspend Rift Bolt's target as unsearched, off-turn Blaze and split Lavamancer kills as missing, and only one action per response window. Codex's planeswalker SBA fixes are unbuilt on `wip/duel-midburn-codex`. |
| Merfolk–Unpredictable Cyclone | Hexcatcher can tax Deluge, Cyclone or a draw spell; Vial can flash in Hexcatcher for that counter; Seas and Tide Shaper change Cyclone duals; islandwalk is live against its Islands; Trickster sees fetches; Remand and Sink have timing choices; Deluge chooses X against lords. | Vial's greedy put, Image ordering and split-route differences remain flagged. The hold-Remand/fallback line remains owed. The Deluge branch has additional known-top and life-danger work still validating. |
| Merfolk–Midrange Burn | Hexcatcher counters noncreature burn; Bolt/Blaze/Lavamancer choose lords and Island-makers; Price of Progress counts Merfolk's nonbasic lands; Seas / Tide Shaper can remove a Mountain's current subtype, affecting Fireblast's sacrifice cost, and enable islandwalk; attackers can target Chandra; Vial/Sink can answer a threat at the last useful window. | Fireblast's current-Mountain fix and planeswalker attack/loyalty model are on Midrange Burn's branch. Its audit still lists off-turn Blaze, split kills, Rift Bolt suspend targeting and Incinerator's off-turn trigger as gaps. Vial/Sink timing is still validating. |
| Unpredictable Cyclone–Midrange Burn | Remand can delay Chandra or a burn spell; Price of Progress counts Cyclone's many nonbasics; Deluge can sweep Swiftspear/Incinerator at a life cost; Cyclone's red mana can copy Chain Lightning; Emrakul/Ulamog can attack Chandra or remove Burn's permanents; Burn can race a held Cyclone line. | Midrange Burn's audit says the opponent's {R}{R} Chain Lightning copy is not offered. Its off-turn Incinerator trigger, Swiftspear prowess and response-chain gaps also apply. The hold-Remand/fallback line and deeper end-step evaluation remain owed. |

Chain Lightning's missing copy is a resolution-time decision. The shared
`ContinueChainLightning` currently loops only when the damaged player is the
active player and a human free-cast chooser is installed. An after-cast response
window occurs before the damage, so it cannot supply Cyclone's later `{R}{R}`
payment. A duel fix needs a hook at that continuation, with pass and each legal
new target scored from the defender's own mana state, the chosen payment
replayed into that state and its projection taps reflected in the active state.
The copy must remain a copy, not a cast (no prowess, storm or Eidolon trigger).
The split protocol needs the same decision and effect as the in-process duel.
Focused checks should cover no red mana, declining with mana, paying to aim at
each player or legal permanent, a second copy, and in-process/split parity.

## After the first census

1. Keep the manifest's twenty ordered cells and the `CNR` arm separate. Run the census gate, then list every cell
   with missing jobs, unsupported notes, aborts, parity failures or extreme CPU. A clean batch exit alone is not a
   stage-3 verdict.
2. Read the two seat orders for each pairing with the interaction list above. For each decision that arose, record
   the offered alternatives, chosen action, resulting state and whether a legal line was absent. Distinguish an
   unexercised interaction from a passing one.
3. Feed each concrete missing line to its owning workstream, rebuild the integrated tip and repeat the affected
   pairing. Then run the same-agent external-play sweep and curate program games for user review.

Rift Bolt's off-suspend target needs an upkeep choice when the last time counter is removed. The code already has a
`BoundaryFan` for choices made while crossing into the next upkeep (suspended tutor, land search and
others). Extend that fan with a target pin that identifies the legal target at cast time, expires after the upkeep,
and is replayed by both executor and rollout. Preserve all legal target branches; a face-first fallback is only a
playout policy beyond the searched horizon. Test multiple simultaneous Rift Bolts and targets removed by earlier
upkeep triggers before recording the cast-time pin. The existing `CastOffSuspend` call to
`PrepareFixedBurnPin(..., "", ...)` currently takes the first legal target, so a traced face hit is not evidence of a
searched choice.

Source update (2026-12-23): the Windows-green combined candidate
`wip/duel-tera-put` `1673b2b7f` includes the Rift Bolt upkeep target fan,
with tests for every legal target, two simultaneous Bolts whose second menu
changes after the first resolves, and target ranks beyond a four-bit menu
(`test/unit/test_duel_suspend_burn.cpp`). It also includes the Cosi's Trickster
opponent-shuffle watcher and Vial window tests
(`test/unit/test_duel_vial_q9.cpp`). Windows run 51197749449 passed the full
unit suite. These source gaps are repaired on that candidate; the final
integrated replay and both-seat audit remain required for stage 3. The
pre-census table above describes the older frozen binary.

## Partial trace audit while the first census runs (2026-12-22)

The first ten `CEN__Stompy__Merfolk` deals (Stompy seat A) finished on the frozen `duel-int`
binary. In deal 00, Merfolk attached Spreading Seas to Stompy Forest #22, then attacked with
Tide Shaper and Merfolk Mistbinder while Stompy had two untapped elves; the trace records no
blocks and seven damage with Lord of Atlantis present. This exercises the Seas/islandwalk
path in this seat. In deal 06, Stompy's first Worldly Tutor at an end step was offered against
pass; Merfolk's later after-cast menu reported four options and chose Hexcatcher, sacrificing
Master of the Pearl Trident to counter a second Worldly Tutor. The lord left Merfolk's board,
and that Tutor produced no reveal. These are observed state transitions, not a complete
decision-surface verdict. None of these ten traces contains a Vial put, a Terastodon put,
or a Trickster counter from a Stompy shuffle; the reverse seat and those interactions still
need review or targeted scenarios after the census.

The reverse `CEN__Merfolk__Stompy` seat is now returning traces. Deal 00 shows
Merfolk's after-cast Hexcatcher menu choose Silvergill Adept as the sacrifice
to counter World War Hulk: the Adept leaves Merfolk's board, Hulk never enters
Stompy's board, and the menu reports four alternatives. Deal 02 shows Stompy
hard-cast Terastodon and destroy three of its own Forests for three Elephants
while Merfolk has Secluded Courtyard and Island as legal opposing noncreature
targets. This is a concrete own-permanent choice even when opposing targets
exist, relevant to the proposed Terastodon prune. Only six of ten reverse
traces had finished at this read; no Vial put or Trickster shuffle trigger has
been observed in those six.

Both seat orders of the first ten `Stompy`–`Cyclone` deals have finished. In
`CEN__Cyclone__Stompy__08`, Cyclone chose its after-cast Remand option for Natural Order:
Natural Order returned to Stompy's hand, the sacrificed Elvish Archdruid stayed gone, no
creature entered from the spell, and the next cross-side sync moved Remand to Cyclone's
graveyard and added its draw. In `CEN__Cyclone__Stompy__02`, Cyclone cast Emrakul, took an
extra turn in round 4, and the trace later recorded annihilator sacrifices. In
`CEN__Stompy__Cyclone__09`, Stompy hard-cast Terastodon and destroyed two of its own Forests
for Elephants while Cyclone controlled only lands; this is a real own-permanent use case for
any future Terastodon target prune. Remand also answered Craterhoof and mana creatures in
other deals. No Toxic Deluge was cast in these twenty traces, and no Terastodon put-path
choice was exercised. Those interactions remain open for targeted audit.

The first ten `CEN__Stompy__MBurn` deals (Stompy seat A) include three own-turn Searing
Blaze casts, two Fireblasts, one Price of Progress, one Rift Bolt, and one Chandra cast.
They contain no off-turn Burn response event, so they do not validate the new Bolt/Price
response menu, its Prowess effect, or the still-missing off-turn Blaze line. The reverse
seat and targeted response fixtures are required before closing those entries.

For the off-turn Searing Blaze gap, the response option needs two targets: a player or
planeswalker, and a creature controlled by that target's controller. The landfall amount
must be read at resolution from the active duel state with Burn as player 1; Burn's
deferred own state can still describe its previous own turn. Test the ordinary one-damage
case, a land entering under Burn's control during the active turn for three damage,
and one target leaving before resolution (the other legal target still takes damage).
The paired damage must also feed Incinerator's damage history once per actual player hit.

Source update (2026-12-23): `wip/duel-midburn-blaze` `3bba382eb` offers
Searing Blaze's opponent player/planeswalker and creature pairs in response
windows, reads landfall from the active duel state at resolution, and resolves
each surviving target independently. Same-name creatures remain separate
physical targets when their combat roles differ. It also arms the active state's
noncombat-damage watcher when a projected opposing Incinerator is present,
and preserves Incinerator's trigger definition in the cross-side projection.
Focused tests cover the ordinary and landfall amounts, either target leaving,
and the resulting Incinerator hit. Exact-head Windows CI and the Linux build
are pending; the branch is not yet integrated or a final-tip replay verdict.
When an off-turn Incinerator trigger has multiple legal creature or walker
targets, the active-state trigger currently uses its first legal target unless
the search supplied a pin. The response menu does not yet branch on that
trigger target; this remains an inference-audit gap for stage 3.

`CEN__Cyclone__MBurn__00` exercises Price of Progress on Burn's own turn. At the cast,
Cyclone has Steam Vents, Xander's Lounge, and an Island; Burn has two basic Mountains.
Cyclone's life moves from 7 to 3 before the next action, while Burn stays at 18. That is
four damage for the two Cyclone nonbasics and zero for Burn's lands. It confirms the
own-turn count in this trace, but does not exercise the newly added off-turn response
option or a Price hit to both players.

All ten `CEN__Cyclone__MBurn` deals are now finished. Deal 01 supplies the
both-player Price case: Cyclone has Steam Vents and Blood Crypt, Burn has one
Fiery Islet and two basic Mountains, and the next trace step records life
8→4 for Cyclone and 17→15 for Burn. The four Price casts in this seat are all
Burn's own-turn casts. The response steps are Cyclone's digs, Burn's Fiery
Islet draw, and annihilator sacrifices; none tests Burn's off-turn Price or
Bolt menu. That menu still needs a targeted response fixture and the reverse
seat audit.

The first ten `CEN__Cyclone__Merfolk` deals (Cyclone seat A) are complete. In deal 08,
Merfolk's after-cast Hexcatcher menu chose to sacrifice Silvergill Adept to counter
Cyclone's Seething Song; the Adept left the board and Cyclone made no further cast
that turn. In deal 06, Cyclone cast Toxic Deluge for X=3 against Cosi's Trickster,
Master of the Pearl Trident, and Merfolk Mistbinder; all three were gone at the end
of the turn, while Cyclone's life fell from 10 before the cast to 4 after it. The
trace demonstrates the sweep and paid life together, without isolating each part of
that six-life change. Deal 09's Cyclone free cast of Ulamog destroyed Merfolk's
Unclaimed Territory across the next sync. None of these ten traces has a Vial put;
the Vial decision surface still needs a targeted audit.

In the first nine finished `CEN__Stompy__EE` deals, deal 05 shows two distinct
cross-side responses. Parallax Wave exiled an attacking Craterhoof Behemoth at the
after-attackers window. After Enchanted Evening entered, EE pitched Force of Vigor
at Stompy's Elvish Mystic cast and chose Priest of Titania plus Terastodon; both
were absent from the following board. The trace establishes the two-target
enchantment removal route under Evening, while its option count (96) still needs
a decision-surface review. Deal 09 also shows Wave exiling Worldspine Wurm
and Elvish Archdruid in an after-attackers window. All ten first-seat traces
are now finished; the reverse seat remains pending.

All ten `CEN__Cyclone__EE` deals are now finished. Deal 09 shows Remand returning
Opalescence on its first cast; EE later recast it. The same deal shows Parallax
Wave plus Opalescence exiling Cyclone's Unpredictable Cyclone after a free Street
Wraith cast, then Street Wraith at begin combat. Deal 00 shows Cyclone cast Toxic
Deluge for X=4 and EE answer with Wave exiling Enchantress's Presence and
Oblivion Ring before the sweep; the Wave died during resolution. In deal 08,
EE pitched Calming Verse to Force of Vigor in response to Cyclone's first
Unpredictable Cyclone, then Cyclone Remanded EE's first Enchanted Evening;
EE cast a second Evening later. These are observed paths in one seat; the
reverse seat remains pending.

The ten `CEN__Cyclone__EE` jobs also expose the H5 cost problem on the frozen
integrated binary. Combined side CPU averages 1,792 seconds per game (maximum
3,914); Cyclone's side alone averages 1,261 seconds and EE's 530. Cyclone's
`[duel-cost]` rows report 877 seconds per game for fresh turn search and
1,122 for development forecasting and its lazy counterfactuals. Those
diagnostic counters do not partition reported side CPU: the development
tally can exceed the side's reported CPU in an individual game, so it cannot
be used as a share of total cost. It identifies a path to profile after the
pooled census releases the big-box lock. The reverse seat and a function-level
profile remain open.

All ten `CEN__EE__MBurn` deals have finished: Midrange Burn wins nine in
rounds 3–5, and EE wins deal 09 in round 7. Deal 01 shows Price of Progress
dealing two damage to each side: EE controls Temple Garden, and Burn controls
Fiery Islet. EE's Parallax Wave then exiles a Monastery Swiftspear, and the
Wave–Opalescence loop later
exiles Grim Lavamancer in an after-cast response window. In deal 09,
Wave exiles EE's own animated Oblivion Ring in response to Searing Blaze;
the Ring leaves as a creature target, but Blaze still deals three damage to
EE as its player target. EE later attacks with Ring, Sterling Grove, and
Wave for the win. These are observed cross-side paths; the reverse seat is
still pending. The frozen census binary does not contain the new off-turn
Burn response options, so this seat cannot validate those paths.

The isolated off-turn Blaze branch's Windows run 51095426869 failed one
Incinerator assertion: Blaze killed its Bear target, but Chandra's Incinerator
did not damage the other creature. Source inspection found that the
Incinerator was a vanilla projection in the active side's duel state, so its
cross-side damage watcher could not fire. `wip/duel-blaze-dual` 899b7e28b
retains that watcher on the projection and arms noncombat damage tracking;
its exact-head CI remains a gate. The response menu's Incinerator trigger
target is not searched when more than one legal creature remains after Blaze:
`FlushIncineratorDamageTriggers` uses the first provider candidate unless a
pin is supplied, and the duel response menu supplies no Incinerator pin.
The response options need to branch over those target choices before
off-turn Incinerator is stage-3 validated.

`wip/duel-incinerator-choice` 806d4dee5 now enumerates the legal target
sequences as response options, including a second trigger whose choices depend
on the first kill. Its unit fixture checks both target outcomes and both
two-trigger orders; exact-head CI and integration are pending. This branch
builds on the projection repair above. The existing frozen census binary
contains neither repair.

On a human active turn, the active side's global target chooser could override
an AI responder's searched Incinerator pin at real resolution. The follow-up
branch `wip/duel-incinerator-human-choice` **982b6c9ae** suppresses that
chooser only while an AI response with an Incinerator trigger resolves, and
keeps it for a human responder. Its unit test exercises both routes; exact-head
CI and integration remain pending.
Follow-ups `f94e7d110` and `107862b4a` scope the guard to the AI trigger
controller and cover a target that arrives after the menu snapshot. When an
active answer adds multiple new targets, their later trigger choice is still
not searched. In the current five-deck answer menu every active answer to a
responder spell stops that spell from resolving; the Vial–Hexcatcher answer
that adds a creature does so too. Responder abilities have no active answer
menu. The missing later choice is therefore not reachable in this small set,
but must be revisited if an active answer that allows burn to resolve is added.

All ten reverse `CEN__Merfolk__Stompy` deals are finished: Merfolk wins six
and Stompy four. The last four add own-turn Vial plays in deals 06 and 08,
including Cosi's Trickster from Vial in deal 08. They show no off-turn Vial
put. Stompy casts Natural Order on its following turn in deal 08 while Cosi
is on the board; the frozen census binary predates the Q9 Cosi shuffle watcher,
so this deal is a useful seed for a post-integration Cosi replay. The earlier
Hexcatcher counter of World War Hulk in deal 00 and Terastodon self-Forest
target choice in deal 02 remain the cross-side evidence for this seat.

All ten reverse `CEN__Merfolk__Cyclone` deals have finished: Merfolk wins eight,
Cyclone two. Deal 00 adds no response to the paths below.
In deal 04, Cyclone Remands Merfolk's Lord of Atlantis at the after-cast window:
the Lord returns to Merfolk's hand and is absent from the board before combat;
Cyclone then casts Toxic Deluge for X=3 on its next turn. In deal 02, Cyclone
cycles Street Wraith at Merfolk's end step, accepts the Cyclone free cast of
Emrakul, and attacks with it on the following turn; Merfolk's annihilator
sacrifices include its Aether Vial and two creatures. Deal 06 has another
end-step Street Wraith into Emrakul. These exercise Cyclone's off-turn cycle,
free-cast continuation and Merfolk's cross-side counter/annihilator paths.
The Vial casts seen in this seat are Merfolk's own-turn casts; the frozen binary
cannot validate the later Q9 instant-speed Vial change.

The Q9 branch `wip/duel-vial` **a3121d6f3** passed exact-head Windows CI
**51089077235**, including its main-phase Vial/Image copy-plan cases.
Source inspection separates that result from the off-turn surface:
`OpponentResponses.cpp::PutOptions` offers one response option per supported
creature and ETB tutor choice, while `PutUnsupported` excludes Phantasmal
Image and other enter-as-copy creatures from those windows. Thus a main-phase
Vialed Image can copy a lord in the tested plan, but an off-turn Vialed Image
is currently unavailable even when legal. This remains a Q9 stage-2 gap;
the pending local Vial build and replay cannot close it by themselves.

The later isolated WIP `wip/duel-vial-image-active` **4e81353fc** offers
off-turn Image copies of reviewed simple faces, an opposing Apex Altisaur
with the engine's fight/Enrage chains pinned (including decline), and opposing
Emrakul/Ulamog faces without firing their cast triggers. It verifies old
responder creatures against X's live projections and includes earlier
same-turn puts whose owner operations are still deferred. The active side's
after-blockers Vial/Image path can copy a supported lord. These paths are
not yet built or tested on the exact head, are not in the integrated tip,
and do not close Image's full legal copy surface: own-legend legend-rule
choices, animated EE permanents, and copied faces with other cross-side ETB
effects remain outside the menu. No stage-2 or stage-3 conclusion follows.

All ten first-seat `CEN__Merfolk__MBurn` deals have finished: Merfolk wins
seven, Midrange Burn three. Deal 07 has a real after-attackers Vial put of
Kumena's Speaker, which then blocks Monastery Swiftspear. Deal 03 Vials in
Cosi's Trickster after attackers, but Merfolk chooses no block; the put still
stands for its next turn. These are the older Vial blocker window, not proof
of the later Q9 timing changes. In deal 05, Burn's after-attackers Lightning
Bolt removes Merfolk Mistbinder before Merfolk's turn ends. In deal 04,
Hexcatcher sacrifices Cosi's Trickster to tax Burn's Lightning Bolt, Burn
pays {1}, and Bolt still hits Merfolk for three. The sacrifice consumes Burn
mana; this trace alone does not establish whether the searched tax was a good
choice. Deal 06 shows Price of Progress taking Merfolk from 15 to 9 while
Burn remains at 14: Merfolk had three nonbasic lands and Burn only basics.
The frozen binary predates the off-turn Blaze and Incinerator repairs; those
still need integrated replays and reverse-seat coverage.

Both `CEN__EE__Stompy` and `CEN__Stompy__EE` are now complete at ten deals
per seat: Stompy wins 16/20 overall (eight from each seat). In EE's seat A,
deal 00 shows a pitched Force of Vigor destroying Stompy's Call of the Wild
at declare attackers; it is absent from the next board. Deal 09, one of EE's
two wins in this seat, shows Parallax Wave exiling an attacking Elvish
Archdruid after attackers, then Wave–Opalescence loop responses removing
Fyndhorn Elves and Priest of Titania in later windows. The observed paths
cover removal timing and the loop in the reverse seat; the frozen census
binary still predates several pending integration fixes.

Deal 08 exposes a narrower self-target question. Burn's searched turn-4 line
is `Searing Blaze>@burn/-1/25/0 + Chain Lightning>@burn/0/-2/-1` with no EE
creature on the board. After Burn plays a Mountain, landfall Blaze targets its
own Monastery Swiftspear #25 and itself: Burn's life falls 17→14 and #25 dies
from three damage, while EE stays at six. Chain Lightning then takes EE to
three, and the other two Swiftspears attack for six to win that turn. Source
review resolves the apparent survival-policy conflict: with fixed-burn target
search enabled, `FixedBurnCandidates` enumerates every legal player/creature
pair, including an own-creature pair; `PrepareFixedBurnPin` validates the
chosen target at cast time. `FindSurvivingOwnCreature` is the fallback for a
cast without a searched burn pin. The searched line may sacrifice one creature
when the other two still win, and the trace shows no rollout/executor mismatch
for this game. A focused integrated replay remains useful for the new off-turn
Blaze work, but this self-target line is not a stage-2 blocker.

All ten reverse `CEN__MBurn__EE` deals are complete: Midrange Burn wins 10/10,
rounds 3–6. Across both seats Burn wins 19/20. The reverse seat includes an
actual end-step Lightning Bolt to EE's face in deal 03. In deal 09, EE's
Parallax Wave exiles an attacking Monastery Swiftspear at the after-attackers
window, then EE casts Oblivion Ring; Burn still wins on round 6. This is
evidence for the frozen binary's response timing, not for the later off-turn
Blaze and Incinerator changes.

All ten reverse `CEN__MBurn__Merfolk` deals are complete: Merfolk wins 8/10;
across both seats it wins 15/20. Deal 00 has Merfolk Vial in Cosi's Trickster
after Burn declares an attack and Master of the Pearl Trident at Burn's end
step, then assemble enough lords to win on round 6. Deal 07 has Merfolk Vial
in Kumena's Speaker after attackers and double-block Monastery Swiftspear
with the Speaker and Lord of Atlantis; Merfolk wins on round 4. Burn's two
wins are deals 03 and 08; deal 08 closes with Bolt plus Fireblast. The
after-attackers Vial blocker path is covered in the frozen binary. The later
Q9 Vial changes still require integrated replays.

Both `CEN__Cyclone__MBurn` and `CEN__MBurn__Cyclone` have finished ten deals:
Midrange Burn wins 18/20, nine from each seat. The reverse seat's only Cyclone
win is deal 04. After a slow start, Cyclone casts Ulamog on round 6, Emrakul
on round 7, then attacks on the extra turn; Burn sacrifices Swiftspear to
annihilator and loses. Deal 04 also shows Burn sacrificing Fiery Islet for a
draw at Cyclone's end step. In the other nine reverse games Burn wins by
round 3–5; several Price of Progress casts and two Fireblasts occur on Burn's
own turns. This seat does not exercise Cyclone's Chain Lightning copy or the
new off-turn Burn response fixes, so targeted integrated scenarios remain
necessary.

Source audit of the missing Chain Lightning copy: `ContinueChainLightning` in
`src/core/SpellEffects.h` only enters its payment loop when the damaged
controller is `state.active_player_index` and `g_play_free_cast_chooser` is
installed. `EffectHandler::ResolveDirectDamage` and `TurnSolver` both call it,
but Burn casting Chain Lightning on Burn's turn damages the *passive*
controller. Cyclone therefore gets no `{R}{R}` copy choice even if it has the
mana. This is an unexercised stage-2 gap, not a census pass. The repair must
branch pass/pay and the copy's legal target in the duel search, account for
mana spent on the responder's own state and active projection, allow the
targeted controller of a copy to continue the chain if it can pay, and keep
executor and rollout transitions aligned. A copy is not a cast, so it must
not add prowess, storm, Eidolon or Steam-Kin triggers. The existing human
chooser path remains a distinct case.

Repair (branch `wip/duel-chain-response`, 2026-12-23): `ContinueChainLightning`
now opens a `ChainCopy` priority site (`duelhook::ChainCopyPriority`) whenever
the damaged controller is the non-active player. Executor and rollout share the
call; the duel hook declines every state but the side's real one, and with no
hook (goldfish, control, mulligan) it returns at once. The driver builds the
menu itself (`opresp::ChainCopyMenu`): pay `{R}{R}` and copy at every legal
target (both players, every targetable creature and planeswalker on both
sides), with pass always offered by `GenericWindow`. The responder searches it
with the window scorer on its own mana (`Unusable` + its own state; a filter
land falls back to the executor's payer). Its `pay` is replayed into the
responder's state (owner ops) and `pay_active` taps the same sources'
projections. When the copy hits the active side, the active side's answers
include copying it back at each target on the responder's side
(`opresp::ChainCopyBacks`, `Option::resolves_after`), searched with its
counterspells. A copy back at the responder's side returns the chain to it
(`PrioritySite::chain_next`), and the engine loop reopens the window. Copies
fire no cast triggers. The split carries the site's card (`"chain"`) and
`chain_next` over the existing `window` request, and the effect comes back as
the usual state patch. Stated restrictions: the active side's copy back never
aims at its own side; the resolving original is in no zone of the scorer's
probe; the original's own Incinerator triggers resolve after the chain.
The same change fills `DuelResult::SideCost::gw_*` in `RunDuel` (only the
split's `CostOf` set them, so an in-process result always read 0 windows).
Observation for review (not changed): in the unit test's toy duel (d1 b5,
seed 202), B at 2 life copied at its OWN Goblin Guide because the forecast
scored that leaf "neither lost" and pass "B lost". The window is searched as
built; the choice is the scorer's at a 5 ms budget.

## Phantasmal Image copy-face coverage audit (2026-12-22)

The `wip/duel-vial-image-active` follow-up currently offers reviewed simple
faces, opposing Cyclone legends, and Apex Altisaur through a separate fight
chain. Comparing its `VialImageFaceSupported` predicate with the five current
main-deck lists leaves these concrete copy cases unoffered:

* Stompy's Elderscale Wurm (life floor), Vaultborn Tyrant (draw/life and death copy),
  Terastodon (cross-side targets), `Ghalta, Stampede Tyrant` (hand puts), and
  Worldspine Wurm (death tokens and shuffle).
* Midrange Burn's Chandra's Incinerator (cross-side damage trigger).
* Enchanted Evening's enchantments animated by Opalescence; their printed
  noncreature face, copied type and live 7b effect need a separate audit.

This is a menu coverage inventory, not evidence that any offered Image choice
has passed its exact-head gate. A complete stage-2/3 Image verdict still
requires those legal copy choices and their two-state enter/death behavior.

`Ghalta, Stampede Tyrant` needs an actual duel subset decision before its
Image face can be offered. `FireOwnEtbTriggers` currently puts every creature
card from its controller's hand. The card's goldfish ruling treats that as
dominant only while the opponent cannot block, remove, or sweep; all three
premises change in a 1v1 duel. The subset choice must be bounded by a duel
provider and carried through the two-state put/trigger resolution, including
the Terastodon target choice of a creature it puts. Merely adding Ghalta to
`VialImageFaceSupported` would hide legal, potentially better subsets.

2026-12-23 WIP: `wip/duel-ghalta-stable` **bb0116d26** offers a bounded,
name-folded subset menu against sweeper profiles for Ghalta casts and for
Natural Order, Turntimber Symbiosis, and Call of the Wild puts. Its pin composes
with a Terastodon target choice. Searched actions now pin physical hand cards,
so a Vaultborn Tyrant watcher drawing a higher-cost creature before Ghalta's
trigger cannot change which card the search chose to hold. A focused test
covers that ordering. Exact-head Windows and Linux gates are queued; this is
not a landing verdict. The Image copy face is still unoffered.

`wip/duel-vial-image-faces` **c66a91a5f** adds Craterhoof and Hornet Queen to
the offered faces, with focused owner-state and active-projection tests for the
team pump and four tokens. Its exact-head CI and local gates are pending; the
remaining inventory above still needs implementation and validation.

`wip/duel-image-incinerator` **7bf432693** adds Chandra's Incinerator as an
off-turn Vialed Image face. The copied creature arms noncombat damage tracking
in its owner state and active projection; a focused test checks its later
damage trigger. Exact-head gates are pending, so this is still WIP coverage.

## Completed frozen census gate (2026-12-22)

The manifest's 200 CEN and 80 CNR jobs are complete. `batch.DONE` reads
`rc=0 isolated=0`, and `scripts/verify_duel_small_set_census.py` passes all
280 results across twenty ordered pairings. The full measured report is
`logs/duel/small-set/census.md`. No trace has an `unsupported:` note. This
closes the **frozen-census result gate**, not the integrated stage-3 gate.

The last job, `CEN__Merfolk__EE__09`, ended with EE winning on round 7 at
three life. EE pitched Force of Vigor to destroy Merfolk's Aether Vial when
attackers were declared, then Wave exiled Lord of Atlantis and Master of the
Pearl Trident before damage. EE cast Opalescence and its end-step Wave loop
exiled the remaining Merfolk creatures; later animated Waves attacked for the
win. The paired EE-seat result makes EE 5/20 against Merfolk, with the seat
split 3/10 and 2/10. This final trace exercises cross-side Vial removal and
the Wave loop on the frozen binary; later Vial/response changes still need
an integrated replay.

Across the completed 200 CEN games, Stompy and Merfolk each won 58/80,
Midrange Burn 48/80, EE 24/80, and Cyclone 12/80. These are small-sample
descriptive results, not balance claims. The 80 paired CNR games change one
winner toward Cyclone and none away (`Cyclone` 12→13 wins); the other 79
pair outcomes are unchanged. The arm is already ON by the user's Q12 ruling,
so the census is a check on that choice, not a new adoption decision.
The single winner flip is `CEN__Cyclone__Stompy__07`: without the rule,
Cyclone cycles an Unpredictable Cyclone at Stompy's round-three end step and
loses on round four. With the rule, it holds that card, draws Mountain on
round four, casts Toxic Deluge for X=2 to clear four Stompy elves, and wins
in round eleven. The first differing step is that round-three end-step
response; this is an observed paired trace, not a separate estimate of the
rule's win-rate effect.

Performance needs review before stage 3: CEN consumed 39.8 core-hours,
716 CPU-seconds per game on average and 424 at the median. EE–Cyclone has
the highest pair mean at 1,887 CPU-seconds/game; EE–Merfolk is 1,582.
The final Merfolk–EE deal took 4,367 wall-seconds. These tails warrant a
focused final-tip replay and a performance diagnosis; the frozen binary's
timing cannot certify the later integrated candidate.

The CPU burden is concentrated: EE–Cyclone used 10.5 core-hours (26.3% of
the 200-game CEN total), EE–Merfolk 8.8 (22.1%), and EE–Stompy 6.2 (15.6%).
These three pairings are only 60/200 games but consume about 64% of CPU.
Their largest jobs are 4,172, 4,667 and 4,628 CPU-seconds respectively.
Profile these cells on the final integrated tip before adopting a performance
heuristic. The existing H5 proposal (Cyclone duel cost) is the first target;
H4's Wave-loop attack-frame ordering is a plausible second target to measure
in the EE creature matchups. These are measurements and proposals, not an
authorized default change.

## Stage-4 review seed shortlist from the frozen census

These ten jobs give one starting game per unordered pair for a final-tip
replay. They are **seed candidates**, not review links: the frozen census
predates later Vial, Terastodon, Burn and Image work. Replay each selected
job on the eventual integrated binary, inspect its new trace, and replace a
candidate if the named interaction disappears or the game becomes a poor
example. Keep both seat orders in the full stage-3 census even when the
shortlist below uses one seat for review.

| Pair | Frozen job to replay | Interaction worth reviewing on the final tip |
|---|---|---|
| EE–Stompy | `CEN__Stompy__EE__05` | Wave exiles attacking Craterhoof; Force of Vigor removes two creatures under Evening. |
| EE–Merfolk | `CEN__Merfolk__EE__09` | Force removes Vial, then Wave and Opalescence answer the lords. |
| EE–Cyclone | `CEN__Cyclone__EE__09` | Remand returns Opalescence; Wave–Opalescence later exiles Cyclone. |
| EE–Midrange Burn | `CEN__EE__MBurn__09` | EE's rare win uses Wave and Oblivion Ring against Burn's attacks and Blaze. |
| Stompy–Merfolk | `CEN__Merfolk__Stompy__00` | Hexcatcher sacrifices Silvergill Adept to counter World War Hulk. |
| Stompy–Cyclone | `CEN__Cyclone__Stompy__08` | Remand returns Natural Order after its sacrifice cost. |
| Stompy–Midrange Burn | `CEN__Stompy__MBurn__06` | Ghalta puts Hornet Queen into a lethal attack against Burn. |
| Merfolk–Cyclone | `CEN__Merfolk__Cyclone__04` | Remand answers a lord and Cyclone follows with Deluge. |
| Merfolk–Midrange Burn | `CEN__MBurn__Merfolk__07` | Vial puts in a blocker after attackers; Merfolk double-blocks Swiftspear. |
| Cyclone–Midrange Burn | `CEN__MBurn__Cyclone__04` | Cyclone survives to Ulamog, Emrakul and an annihilator win. |

## Integrated source audit (2026-12-23)

The earlier open-gap notes above describe the source at the time of each audit.
On the integrated `c0d2ff679` tip, `opresp::Menu` calls
`ExpandIncineratorTargets` after response construction. It replays each legal
trigger-target prefix, so the off-turn Incinerator target is now a searched
response choice, including a second trigger whose choices depend on the first.
`test_duel_wp10c.cpp` checks distinct targets and suppression of the active
human chooser for an AI response. This corrects the earlier menu-coverage
inventory; the exact-head integrated gate is still pending.

The same integrated source offers Vialed Phantasmal Image copies of Elderscale
Wurm, Worldspine Wurm, Vaultborn Tyrant, Chandra's Incinerator, Craterhoof
Behemoth and Hornet Queen. Ghalta, Terastodon and animated Enchanted Evening
enchantments remain unoffered copy faces. The complete two-state behavior of
the offered faces still needs the final-tip replay and external-play checks.

Terastodon's provider-owned menu is bounded independently of Call of the Wild.
Its current selector offers one searched choice against six weak opposing
Plains and at most two against two marginal Plains in focused fixtures. A
matched cap-2/3/4/6/8 trial on the same 20-game manifest is queued; keep the
ceiling undecided until that trial and an exact-head integrated gate finish.

The frozen CEN traces have 23 Chain Lightning casts across both
Cyclone–Midrange Burn seat orders. At the post-cast snapshots, none left
Cyclone with two untapped red-producing lands while above three life; one
late cast left Steam Vents and Xander's Lounge untapped but Cyclone at one
life. No snapshot had an untapped Cascade Bluffs. The public snapshots do
not show floating mana, so this is evidence that the census does not
demonstrate a useful opponent `{R}{R}` copy, not proof of payment legality
at every priority point. A focused payable-copy fixture
and a post-fix paired replay remain required; the 200-game census cannot
clear this stage-2 gap by itself.
