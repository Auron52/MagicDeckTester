# Mana completeness and useful choices

USER clarified that additional legal lines can waste search budget without helping
play. Missing-line reports may be resolved by an evidenced strategic exclusion, or
a provider may prune the option. Untappers in the combo decks are held for the
go-off turn: accumulate mana or start the combo; the body is insignificant.
Verbatim rulings: `logs/mana-proto-a/ordering-rulings.md`.

## Evaluate a suspected exclusion before resolving it

A preference such as “hold Cloud for the go-off turn” motivates a comparison;
it does not resolve a missing-line report by itself. Keep the report open until
its exact alternative has been evaluated against a retained line from the same
decision state. Include the actual mana costs, Aura yields, untaps and combo
outlet reductions. In particular, neutral entry can still start a profitable
loop, and a tapped Aura host can become productive after an untap.

For each evaluated case, record the rejected sequence, retained sequence, common
starting state, result and limits of the evidence. A matched resource comparison
can establish a scoped opportunity advantage; a full-game continuation can
measure its effect on the win turn. An already retained win on the current turn
also bounds any alternative under that objective. A tie is a tie, and an unfinished
or capped search gives no exclusion verdict. Preserve the original witness.

Where a useful earlier win is demonstrated, check whether the original engine
can recover it at actual depth 8 and budget 0. If it cannot, support that line and
measure the cost of the solution. Prefer a cheap payment correction or provider
ordering where sufficient; additional strategic branches need evidence that they
are necessary. The Fluctuator case in report §89 demonstrates this path: a legal
T3 win is missed at d8/b0 and recovered by changing one cycling priority.

Resolve only the evaluated scope. A general provider prune needs evidence for
its condition and checks that profitable mana generation and combo starts stay
available. Neither a scoped exclusion nor a provider preference changes whether
the payment solver should truthfully recognize a queried legal sequence.

## Reviewed Cloud/Trace case: resolved without adding B

Start: tapped Forest, untapped Mountain and Yavimaya Coast, Trace of Abundance and
Cloud of Faeries in hand. Trace targets Coast. Two engine-checked payment witnesses:

| selected actions this turn | result this turn | next-turn option after the same untap |
|---|---|---|
| Cloud → Trace | Trace resolves; Cloud is spent from hand | four land mana; Peregrine Drake's five-mana cast is unpayable |
| Trace; hold Cloud | Trace resolves; Cloud remains in hand | Cloud can refund the enchanted Coast and another land; Cloud → Peregrine Drake is payable |

`mana strategy: holding the early Cloud preserves next-turn ramp` checks both
resulting boards and all positive payment certificates with the engine. No draw,
land drop or combat is added to the next-turn comparison. This is a resource
opportunity proof for this case. It is not a measured full-game average advantage
or a theorem about every untapper-containing line.

**Disposition:** intentional exclusion of the extra early-Cloud ordering for this
reviewed witness. The ideal order still refuses that joint cast plan. Holding Cloud
is retained. The drafted one-move B fallback was removed from live admission; the
fixed-order experiment remains in the test. No additional search branch is needed.

A profitable untapper cast or combo-starting cast remains eligible. Do not prune an
entire card from candidate generation just because its isolated cast is unprofitable:
preceding Auras, other untappers or the same line's combo can change that judgment.
The provider owns such a strategic restriction and must respect human/unpruned
inspection. A returns truthful payment feasibility if the legal line is queried.

## Untapper admission doctrine

| what the cast achieves this turn | disposition |
|---|---|
| Starts a working combo, including Drake without an initial net mana gain | retain |
| Gains mana but does not start the combo | retain provisionally; usefulness remains to measure |
| Neither gains mana nor starts the combo; only deploys the body | candidate for exclusion; evaluate the exact alternative before resolving its report |

Initial-cast net mana and repeat-loop net mana are different quantities. The
provider already has FlickerEconomics for the outlet's actual cost and the lands'
refund; use it instead of a card-name rule or a blanket positive-cast-net gate.
For example, five one-mana lands can repay Drake's five-mana cast, then refund five
against a three-mana blink; Cloud returning two against that blink does not work.
Training Grounds can make Cloud profitable with no initial cast gain too. Cost reductions and enchanted yields must be included in the same calculation.
The user's clarification does not authorize pruning a combo-starting zero-gain cast.
The expectation that a body-only line is wasteful is a hypothesis to check. The
Cloud/Trace comparison above supplies that check for its stated boards; it does
not supply a verdict for every other body-only line.

### Initial EDF experiment and subsequent checks

The default-off `MTG_EDF_HOLD_EARLY_UNTAPPERS` collected-action restriction
implements a conservative subset of this doctrine. The initial collection,
human, global-unpruned and unit checks pass. Report §62 and
`edf409-policy.json` retain its early Cloud recovery and then-unresolved Drake
loss; these are historical results. I79 subsequently identifies the selected
land-entry-mode mismatch, fixes it and recovers EDF1060398 T5 in all six A
contexts. Matched continuations favor holding Cloud/Drake in that position
(T5 versus T6), with either Aura host. This required a payment correction,
not a new provider prune; report §86.

The completed whole553 refresh measures holding separately: original
4.019→4.017 and A4.017→4.015. Under A it has two earlier games and none later
in that block. This supports the conservative experiment's measured scope,
not a general exclusion of every body-only plan or every mana-positive
noncombo cast. No oracle waiver or adoption follows.

## Early Magus: a failed handback does not establish wastefulness

Gods1060172's forcedT2Magus handback reports no win at actual8/0 and stopsT2.
The traced original-payer rerun confirms PROVEN NO-WIN throughT8. However,
manual decline of its optionalT3upkeep activation followed by autonomous8/0
winsT6, and the existing diagnostic restoring searched main-phase activation
winsT5 from the early-Magus prefix. The default provider narrows this timing.
Do not exclude the line on the strength of the default failed continuation.

This is a scoped provider-coverage finding, not a new unrecoverable root game:
the untouched original/A actual8 root already winsT5. No general policy change
or added strategic branch follows without quality/cost evidence. Commands,
matched-prefix limits and the retained raw results are described in
[gods-early-magus-continuation-review.md](gods-early-magus-continuation-review.md)
and report131. The relevant lesson for all exclusions is to check that the
continuation can express the legal retained option before interpreting its loss.

Follow-up836 checks the commonT2 choice point too: original8/0, with noT2
choice forced, wins6; the legal main-phase Magus continuation wins5 from an
identical snapshot. This is required useful state coverage. The earlierT1Loot
initial-root5 cannot waive a miss from a different later state. A scoped extra
timing choice is under user review; no prune or new site is implemented.

## Other reviewed cases

- **Stronger Aura before a preserved tap: implemented prototype port.** Ring can fund
  Overgrowth outside its host, or a three-mana tap can fund it while a board Elf
  preserves a later five-mana return. Stored GGG plus a tapped enchanted host and
  one Elf also works. The legacy engine executes these fixed orders; A now selects
  and pays them through its resource model and complete strict/SAFE certificates.
  A tapped host without a return retains the productive Aura first. The conditional
  stronger-first candidate is selected only when a complete fixed-assignment proof
  pays the line. Blue Sprawl/Overgrowth/Ponder proves why prefix funding alone is
  insufficient. There is at most one complete conditional order candidate per query;
  no permutations. This is not a general closure of all Aura/untap reports.
- **Cyclone 30010004 T2: recorded report resolved by oracle provenance.** The rejected
  root says no land; Ponder's continuation plays the root hand's Scalding Tarn and
  fetches Steam Vents. That fetch-land plan is already on the menu. The oracle
  tracked only the hand card's id, losing its relationship to the fetched source.
  Observed entry receipts fix the check: ENUM-GAP1 ->0 with identical play and no
  capped/unmodeled result. This corrects the earlier undecided-land diagnosis; it
  authorizes no broad gate projection or card waiver. A control without the land-drop
  twin still reports ENUM-GAP. This is one resolved report, not global Cyclone closure.

## Existing fresh-Treasure policy: preserve it in safe certificates

Gold Rush's untargeted cast is legal. On Forest + Rootbound Crag, casting it and
then Ignoble Hierarch consumes its fresh Treasure; casting Hierarch alone retains
Gold Rush and one untapped land with the same creature and life. The resource
fixture checks both legal engine witnesses. This is a scoped retained-resource
comparison, not a dominance theorem about spell triggers or every Gold Rush line.

The original engine already banks this fresh mint through PaySacSpendableNow.
A safe certificate was bypassing that policy through manual pre-taps. It now uses
the canonical predicate on the actual board. Explicit freshmode=1 and the existing
copy-engine, ETB-exempt and banked-source allowances remain available; current
FSLineWin requires an actually realized win within the horizon for freshmode=1.
Strict oracle and human manual taps still inspect legal payments.

This repairs an execution-policy mismatch, with no new provider prune or oracle
waiver. Mirrorwing950363 recovers T7 -> T6 and matches the old engine. The separate
1,000-game sample remains off4.097 versus ideal4.099: one slower result recovers,
another becomes slower. The useful focused recovery does not establish global
quality. Gate eligibility can still expose held-source candidates before the safe
certificate rejects them; that context remains an engineering boundary.

## Payment quality needs the actual search execution

Mirrorwing955118's extra Gold Rush -> second Zada line had a legal certificate,
but search used the ordinary payer while execution used that certificate. The
ordinary payer spent three Treasures and kept the mana creatures ready; the
certificate retained two Treasures and tapped those attackers. Search claimed a
T4 kill; execution left the opponent at5 and wonT5. No budget test bound.

This is an execution mismatch, so no strategic exclusion or duplicate-legend
prune is justified by it. Recording and committed applies retain a complete ordinary payment or share a
repair certificate after both SAFE contexts prove its complete use. The reduced board test and
full-game replay recoverT4, matching the old engine. The independent mean still
has a +0.001 deficit; this one repair does not settle the value of every new line.

Accomplished Alchemist950237 exposes the same distinction in a node-capable
caller: the scored ordinary payment held Crab Umbra, but actual execution paid
it early. Search claimedT4 and execution wonT6. Allowing the complete no-hosted-site
apply to use the certificate restoresT4. This does not establish that every early
Crab is good or bad, and provides no basis for a blanket prune.

## Goblins30145005T3: retained lethal makes five sample additions unnecessary

The full-game census reports five missing token/fodder chains at this T3main1
board: Cavern3, Mountain24, Prospector56, Hordemaster49, Chieftain5 and Warchief19.
Ordinary-engine replay245, all redesign flags off, reproduces those exact six
physical permanents at T3 before main. It exits0 and winsT3. The retained line
plays Mountain29, casts the already available GoblinKing8 and Prospector57 for
RR and R, then deals24combatdamage from opponent life17, ending at-7. The
original hand's SiegeGang52, Matron13 and Muxus47 remain unspent; the latter is
staged by the existing Hordemaster effect. This replay uses the shipped profile
and1small-lane worker. The physical board, actions and all five raw reports are
preserved in `logs/mana-proto-a/goblin245-retained.json`.

**Disposition:** no additional source-birth development is warranted solely to
remove these five reports. From this T3 decision, none can win on an earlier turn
than the already retained T3 kill. This is an objective comparison for this
specific board and turn, not resource dominance or a theorem about token chains.
No provider choice is removed and no oracle/ledger allowance is installed. Legal
inspection remains truthful; source-birth and new-outlet families remain open on
other boards where they can improve the result. The earlier30145054T2 case was separately recovered by the declared-fodder port
(report16); this later game's lethal is not that mechanism proof.

## Elves30000001: retained T4 lethal before adding order-retry machinery

ThreeT3ordering reports ask for Warcaller/Archdruid/Llanowar, both Clancallers/
Llanowar/Warcaller, or Clancaller/Archdruid in a different order. A already returns
strictly replaying certificates for all three (oracle shadow261). That does not
make a general old-plan retry worthwhile for these particular outcomes.

Ordinary replay262, all redesign flags off and the shipped profile, starts with
the exact reportedT3board: Forest27, Shepherd1, Forest17 and Priest58. It casts
Clancaller10, Llanowar53 and Clancaller11, attacks for3, and winsT4. The new native
fixture263 independently finds that shorter line in the old menu and proves its
ordinary payment. After the normal untap, with NO draw or land drop and the
opponent still at20, the old menu's Shepherd activation pays and combat wins.
The three reported alternatives add summoning-sick bodies, no haste and no
immediate damage. Their two original potential attackers cannot deal20onT3.
They therefore cannot beat the retainedT4win from this decision.

The same game's threeT4creature-resource dominance reports are on the already
winning turn. The retained complete ordinary game winsT4 with19combatdamage from
17life. Preserving more mana or an attacker in those otherT4plans cannot produce
an earlier turn-to-win from thatT4decision. This compares the objective; it does
not claim the engine's payment dominates those resource outcomes.

**Disposition:** these six exact reports do not justify additional order/payment
retry machinery solely for this sample. No legal choice or resource witness is
removed, and no provider prune, allowance or ledger edit follows. A's truthful
legal answers and a general old-admitted repair path remain relevant to other
boards. Raw reports, actual actions and the three positive shadow records are in
`logs/mana-proto-a/elves263-retained.json`; the native test is in the resource suite.

## Merfolk30005001T4: retained T5 win bounds this omitted line

Ordinary replay271, all redesign flags off and the shipped profile, reproduces
Island24, Dockhand31, ThreeTreeCity52, Banneret49, Island23 and Emperor9 before
T4main1, with the reported four-card hand and opponent life17. It plays Rogue35,
the top Banneret46, Sovereign30 and Tidal55. Combat deals8. On T5 it casts Douser43,
Pilgrimage7 and Vial2, then deals14 from9, winning T5.

The omitted Rogue/Banneret/Tidal/Pilgrimage line's oracle witness uses all four
lands and ends with no float. It holds Sovereign and adds no ready mana creature,
combat pump or haste. Its only ready attackers are Dockhand, the original Banneret
and Emperor: total power5 against17life. All new Merfolk and tokens are summoning
sick. Pilgrimage can make further tokens on tap events but cannot let those tokens
attack this turn. This particular omitted outcome cannot win on T4 and therefore
cannot beat the retained T5 result from the reported decision.

**Disposition:** internal payment modeling is not warranted solely to clear this
one report. Shadow254 still reports an unsupported extra payment, so the guarded
payment family remains open. This compares turn-to-win, not resource dominance;
there is no new provider prune, oracle allowance or ledger edit. The raw report,
retained actions and scope are in `logs/mana-proto-a/merfolk271-retained.json`.

## Mirrorwing30024004T4: compare the kill, including Heroism

The ordering report proposes GoldRush -> GoldRush -> Mystic where ordinary
application of a Mystic-first line drops a GoldRush. Frontline Heroism is already
on this board; its copies and haste Soldiers make a blanket claim that spending
these spells is wasteful invalid. The exact ordinary replay274, all redesign
flags off and the shipped profile, nevertheless wins T4. From the reported
GameTrail29, Hierarch39, Mountain47, Heroism25 and Soldier1000 board it casts
Mystic5, GoldRush33, GoldRush34 and Fists9, draws Anger1 and GameTrail30, plays
the land and deals21combatdamage from18life. This retained complete line uses the
existing targeted-spell/copy machinery; no new payment-order fallback is needed
solely to remove the report.

**Disposition:** the alternate order cannot improve turn-to-win from this T4
winning decision. This is not resource dominance and does not close the18other
Mirrorwing enumeration reports. No provider prune, oracle waiver or ledger edit.
Raw reports and retained actions: `logs/mana-proto-a/mirror274-retained.json`.

## Mirrorwing30024000: matched Gold Rush comparisons, not a family assumption

Frozen i79 PGO Codex-play repeats the actual T1 Forest/Hierarch opening. T2's
Gold Rush → Mystic → Turf word casts both spells, spends its Treasure and
bounces Forest13. Mystic → Turf without Gold Rush reaches T3 with the same
permanents and Mirrorwing draw, Gold Rush retained, and opponent life19 rather
than20. The temporary pump on the tapped Hierarch has expired. Actual d8/b0
continuation wins T5 after spending Gold Rush, versus T4 retaining it. The
original payment arm also finds the retained-board T4 win. Targeted and
untargeted Gold Rush reach the same T3 snapshot.

The matched no-land T2 Mystic pair and no-land T3 Heroism pair both tie T5.
These are not additional measured holding gains. From their original decision
boards the ordinary retained Turf/T3 continuation already wins T4. The no-land
T2 word cannot cast the known T3 Mirrorwing draw with at most four mana, and
its one potential Heroism Soldier cannot win T3. Gold Rush before Heroism on
T3 uses the Treasure and both dorks for Heroism; only the new Soldier attacks,
for at most2. Neither exact word can improve the retained T4 result.

**Disposition:** these three seed30024000 alternatives do not justify new
payment/order machinery for the win-turn objective. This is an evaluated
exclusion for those reports, not a rule against Gold Rush, copied Treasures,
setup cantrips or the other seeds' lines. No provider or ledger change. Full
snapshots, menus, continuations and replay inputs: `mirror555.json`,
`mirror556.json`; report §88.

## Alchemist pure life gain: user doctrine, 2026-12-11

This doctrine applies to the current **passive goldfish**. The user clarified that
early life gain may occasionally stave off burn or aggression in real 1v1, especially
with multiple copies, but is wasted in goldfishing. Reassess this restriction for
an active opponent; it is not a universal rule for 1v1 play.

The user answered **"Hold them until they can fuel mana"** for Nourish, Feed the
Clan and Weather the Storm while no Alchemist can tap for mana that turn.
Alchemist995587 supplies the measured example: spending Nourish on T2, before
Alchemist is deployed, consumes its later combo fuel; the retained ordinary line
holds it and wins T7. The default-off provider prototype294 applies that rule to
these three spells only. A tapped, tap-eligible Alchemist keeps them available
because an untap can convert the life gained this turn. A summoning-sick one
needs haste. Other cards and human legal inspection retain the existing paths.
The global unpruned audit now bypasses this optional prune too; ExecutorMenuScope
restores it, and leaving that scope restores the full legal collection. The
audit-only repair is checked by the actual collection test, separately from play
quality; see `logs/mana-proto-a/fuel355.json`.

This is a deck strategy restriction, independent of the payment solver's legal
verdict and its add-only contract. The policy preference is now explicit; quality
and performance are measured separately. On i63, the native and old arms under
the hold policy tie their means on the earlier 1,000 known and 250 fresh games, with
individual slower games retained. Against original defaults, the fresh combined
sample is worse. Holding cuts measured work by 15–21%, while A under hold still
costs +62.3% / +26.2% CPU. These reused cohorts remain diagnostic;
this policy remains unadopted. Re-derive the argument
if this pool gains another payoff for early life or a way to spend that banked life.

The later complete fresh 1,000-game four-arm sample is separate. Under the
prototype, holding fuel gives nine earlier wins and three recovered wins with
none worse, at 12.4% less CPU. Against old under hold, the prototype gives five
earlier wins and none worse but costs 78.5% more CPU. Against original defaults,
the combined change gives thirteen earlier, three recovered and one later win.
See `aa374-fresh1000.json` and report §57; no individual loss is hidden by a mean.

## Reporting rule

Keep payment repair, intentional exclusion, unsupported model and capped diagnostic
separate. An exclusion names the rejected choice, retained alternative, scope and
proof. It does not make all reports with the same card resolved. Preserve raw
witnesses and the ability to inspect legal choices. The mana-clean ledger and
shipped provider policies are unchanged by this document and these fixtures.


The gate already supports per-deck `.mana_clean.json` allowances carrying a class,
whole-line matcher, reason and user approval. Reuse that mechanism for an actual
scoped oracle flag when appropriate; do not create a second exemption framework.
The reviewed B evidence is an ordering-census witness, so no broad Cloud/Trace
regex or ledger waiver is added here. A profitable same-card line must remain visible.


## Mirrorwing mint inspection: model capability is separate from an autonomous order

The four original off-play seeds 30024000/3/4/8 reproduce 18 enumeration reports.
Eleven queries already have passing legal resource certificates. Seven fail in
their anchor orders; the oracle's known payable order casts Gold Rush before the
dork or Heroism. Controlled fixed-order fixtures prove those representative mint
mechanics with an explicit freshmode1 release and complete strict/both SAFE
validation, including consecutive mints and a declared land.

This is capability evidence. It does not establish that spending Gold Rush on a
body is better than holding it for the combo, and does not authorize an additional
autonomous order or a whole-family prune. Preserve the seven original reports
for usefulness review. Inputs, exact shadow verdicts and the fixture boundaries
are in `logs/mana-proto-a/mirror363.json`; report §56 records the measurements.

## Six Cyclone T5 alternatives: a retained T5 win already exists

The current census387 emits six on-arm APPLY-DROP observations for
seed30010002/global game index10002, all at T5. Each says no engine mana
payment failed; the departed action belongs to lifecycle/reveal behavior.
Probe398's ordinary off/on traces have the exact census final fingerprints and
already win T5. The retained line casts Ponder and Cyclone, cycles Street
Wraith into Emrakul, then wins on its extra turns. The turn-to-win metric keeps
those turns numbered T5; the final opponent life is -11.

These six alternatives cannot improve this sampled win-turn result. No payer
retry or new order is justified solely to remove them. This does not repair
their legal departure behavior or exclude another case where such a line wins
earlier. All six observations remain counted; no provider prune, ledger edit
or oracle waiver is added. Inputs, raw reports and both full retained traces:
`logs/mana-proto-a/cyclone398.json`.

## Mirrorwing30024004/8: bound the four remaining unsupported anchor words

Replay575 repeats the current original-engine games, matching the earlier
normal digests and work:30024004 winsT4,30024008 winsT3. The complete traces
and analysis595 retain the exact decision states and all four raw reports.

On30024008 T2 the board is Forest13 and Mystic5. The hand contains Heroism,
Turf, Anger, Draught, Hierarch and Gold Rush. The retained engine actually
casts Gold Rush → Hierarch → Turf. Both the reported with-Turf and no-land
words consume the two available base mana net of their new Treasure. The
old Mystic is tapped, Hierarch is new, and Turf cannot provide mana that
turn. No spell can extend the line from zero mana, and there is no ready
attacker. Neither word can winT2; the retained game already winsT3. This
also shows why an unsupported printed anchor order is not automatically
missing source-birth capability. It does not equate every target/pin choice.

On30024004 T3 the board is Game Trail29 and Hierarch39, with Mountain47 in
hand and opponent life20. Allowing that Mountain gives at most three base
mana. Heroism and a copy magnet are absent from the battlefield. Two Rushes
and Mystic consume all three net mana, with no draw or haste. One Rush and
Mystic leave at most one mana, insufficient for Fists or Heroism. Even an
optimistically untapped Hierarch with Rush, the one-mana Draught and exalted
reaches only five power; the new Mystic cannot attack. Neither reported word
can winT3, whereas the retained game winsT4.

**Disposition:** these four exact alternatives do not justify extra order or
payment machinery for the win-turn objective. This is an objective bound,
not a new authored counterfactual continuation or a general Gold Rush prune.
The seven unsupported mirror363 anchor words now have scoped usefulness
comparisons (the other three are in the30024000 review). The eleven already
payable queries and other seeds are not thereby all resolved. Raw counts,
legal inspection, provider policies and the ledger are unchanged. Evidence:
`logs/mana-proto-a/mirror595/retained-analysis.json` and full replay traces.

## Niv30005001T3: four Lookout-haste reports cannot beat the retainedT4 win

Replay671 uses current frozeni91PGO, both original and prototype payers, and
winsT4 with identical play digests/work and no FD divergence. BeforeT3main1,
it matches the reported physical board (Canals52/53, Ring51, Servant12),
six-card hand and opponent20life. The actual line plays Skerry48, casts the
two Preordains, draws/casts Signet27 and Lookout59. T4 Parun then enables the
combat draw loop for the retained kill.

The four reported payment improvements give Lookout haste after the
Skerry/Canal/Falls/no-land variants of those two Preordains. Lookout is a
2/1, not a mana creature. Servant has been sacrificed, so Lookout is the only
creature and is unpaired: an attack can deal2 but cannot draw through
soulbond. The four paid casts cost7 (Preordain1+Preordain1+Signet2+Lookout3).
Even allowing the best one-mana third land and the Signet's net additional
unit gives at most8 from the initial sources and this setup, leaving at
most1 for a continuation. The remaining hand has lands and Parun, whose
six colored pips cannot be paid. In the Canal witness the Signet is untapped
but has no feeder; it would be wrong to claim every source is tapped.

**Disposition:** these four exact haste-resource improvements cannot winT3
and therefore cannot improve the retainedT4 result from that decision. This
is a scoped objective comparison, not resource dominance, an authored
counterfactual continuation, a blanket haste prune or legal-payment closure.
No new retry machinery, provider restriction or ledger allowance follows.
Evidence and raw reports: `logs/mana-proto-a/niv671/`.


## Beasts30012003/5/8T5: retained same-turn wins bound these reports

Forensic674 verifies six normal replays, both payers, against669's exact play
and work. The reportedT5 roots match physical board IDs/taps/attachments, hand
names and own life. Original native play already winsT5 from each root.
The236 payable dropped companion-fee alternatives (200 at30012005,36 at30012008,
per payer) cannot improve onT5 from aT5 decision. The five30012003 pump-difference
reports have the same objective bound. No extra strategic branch is justified
by these exact reports alone.

This evaluates usefulness without deleting legal reports, adding a provider
prune, claiming resource dominance or closing compound companion support on
other boards. Current-source896 reproduces every one of the472 raw dropped-fee
reports across both payers. Its ten pump reports match after only the explicit
676 P/T/oil diagnostic clarification. Six901 replays again match all physical
root IDs/taps/attachments, hand names and life, and retain T5 wins. Report149
and analyze900 preserve this current-source confirmation. The independent003 checker discrepancy remains open: exact
pump diagnostics show engine0/0/oil5 and oracle+2/+2/oil3, so actual
continuation identity needs proof before any reporting change. Evidence:
`logs/mana-proto-a/followup673-679/`, report111.


## Merfolk30005001T5 and Mirrorwing30024006T4: same-turn native wins

Native683 replays both payers on the exact census seeds/indices and matches
every printed permanent ID/tap/attachment, hand name and own life. Merfolk
already winsT5 from theT5 root of its48 reports; Mirrorwing already winsT4
from theT4 root of its six reports. Both pairwise digests match, with no FD
or board/enabler mismatch. No payment alternative at one of those decisions
can win on an earlier turn. The four MerfolkT4 reports retain the separate
ready-damage/library bound in report106.

This supports no additional machinery for an earlier win from those exact
reported states. Raw legal reports stay visible; no broad card/provider
prune or clean-deck assertion follows. Mirrorwing's Forest-versus-Crag bounce
and the independent Merfolk internal-payment distinctions remain checker/
model boundaries elsewhere. Evidence: `logs/mana-proto-a/useful683/`, report114.


## Additional exact-state objective reviews (report118)

Native684/685 rechecks the retained Elves, Goblins and Mirrorwing states on
current frozeni91. ElvesT3 has at most4net mana for additions/Warcaller and
at most10ready damage even under generous lord assumptions, versus20life;
retainedT4 is earliest for those orders. Mirrorwing003T3 has no ready body,
3total mana and at most1remaining after its exact words, so cannot pay the
3mana haste producer; nativeT4 meets that bound. Mirror004T4 and GoblinsT3
already have native wins on the reported turn. Goblins requires the canonical
11-card playable-exile hand, independently matched to the new stage diagnostic.

These findings cover the exact retained witnesses. Initial wrong Elvesg0
replays are excluded from the comparison and retained. Goblins’s corrected
audit is capped; no checked-population or general token-chain closure follows.
Raw legal reports remain visible. Report118 and useful684-685 preserve the
state matching, resource arguments and limits; no provider prune is added.


## Scaling the evaluation: deferred state-level usefulness audit

The repeated retained-lethal reviews suggest a measurement optimization:
when an exact same-state, same-turn retained win has been independently
realized, use that objective bound to resolve whether a missing sequence
could improve the goldfish win turn. Such a proof can cover many alternative
words at that state without adding each one to search. Require the actual
physical state and complete realized kill; a game index, optimistic forecast,
capped search or win on another board is insufficient.

This is a deferred audit idea, not implemented pruning or an oracle waiver.
Keep raw legality/cap reports separate; no clean-deck claim follows for states
without a proof. Where no retained current-turn kill exists, compare the actual
alternative and continue the original8/0 recovery check. This does not replace
that evaluation or justify skipping early setup states in the heavy populations.
