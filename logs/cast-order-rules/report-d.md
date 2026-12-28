## (d) "Seething Song before Curator / Brainstorm" -- diagnosis (no play change)

Repro: `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=4 MTG_PO_TRACE=1` on the branch binary (HEAD:src of e4fcc281e), outputs
`build/scratch/cast-order-rules/rep/Unpredictable_Cyclone-<seed>-{off,on}.txt`. The Cyclone deck's drafted cast order
(MTG_CYCLONE_CAST_ORDER, Song rank 60 < Curator 84) is DEFAULT OFF, so these lines use the GENERIC rank: creatures
(tier 10) before rituals (tier 15), i.e. Curator first, Song second. The rules (a)(b)(c)(e) do not touch these lines
(identical flags on/off).

### 7310040 gi39 T4 -- real ordering defect, on an EVALUATED plan only; zero play impact here
- (i) Not played. The coordinator's replay (`build/scratch/line-payer/cyc40/20261228_075909_7310040_game_0.json`):
  T4 main 1 played Cascade Bluffs, Seething Song, Ponder, Unpredictable Cyclone, cycle Street Wraith (Curator flipped,
  cast free), cycle Street Wraith (Emrakul flipped, cast free); won T4. The flagged {Bluffs, Song, Curator, cycle
  Cyclone} plan was one of the plans the search evaluated.
- (ii) Why the evaluated plan dropped Song (confirmed by trace): during the oracle's apply of exactly this plan the
  decider is called with the generic order `Curator, Song` (domain credited-producer) and a starting pool of
  `U2 wild2` -- the two Islands, Steam Vents and Cascade Bluffs, the filter counted as ONE unit of any colour
  (repro line ~5714: `[po-trace] t4 dom=credited-producer pool=W0 U2 B0 R0 G0 C0 wild2 none-pays order=Curator of
  Mysteries,Seething Song,`). Curator first then leaves nothing for Song. Song first (Vents R + Islands) leaves the
  Bluffs as one wild unit beside RRRRR, and Curator's {U}{U} fails: the walk cannot turn floating red into blue
  through the filter (one R in -> UU out, a net +1 and the colour fix). Both orders fail -> "none pays" -> the given
  order is kept -> the apply pays Curator from the four lands and drops Song. Real payment: Song (Island, Island,
  Vents R) -> RRRRR; Bluffs filters one R -> UU; Curator = RR + UU; the cycle {2} = RR. Hypothesis confirmed: the
  decider's aggregate walk does not model a filter CONVERTING floating ritual mana -- the gap batch 9's fix C closed
  in RestBound ("ArrivalColours credits filters").
- Oracle side note: in the same run the 2-cast plan {Bluffs, Song, Curator} is flagged PHANTOM ("no order or payment
  realises it") although Song > Curator with the Bluffs filtering one R pays it; only the 3-action plan with the cycle
  is flagged ORDER. The oracle seems to reach the filter conversion only at the cycle's payment frontier. Worth a look
  by the oracle owner (it would turn that PHANTOM into an ORDER flag of the same cause).
- Misvaluation: the plan is scored as realised (Song dropped), so it is UNDER-valued; the played line was better on
  its own, so nothing was lost here. Elsewhere the same gap can only under-value a ritual + filter line, never
  over-value one.
- Proposed narrow fix (USER decision; NOT adopted): **the decider's walk credits filter conversion** -- an untapped
  filter land, once a ritual's float is in the walk's pool, may convert one floating unit into two units of its
  colours (instead of counting only as one wild unit). A modelling fix of the existing decider (no new order, no
  search): it lets the existing producer-domain search find Song-first. Alternative that needs no decider change:
  the deck's drafted Cyclone order (Song 60 before Curator 84) is already written and OFF; turning it ON is a USER
  cast-order call.
- Separate observation (not asked, for the USER): Song -> Cyclone -> cycle Wraith x2 WAS found and played; the
  question "why not Song -> Cyclone -> cycle Curator" is moot here because two free Wraith cycles were better than
  paying {U} to cycle Curator.

### 7310002 gi1 T4 -- benign: the dropped cast is a ritual whose net mana nothing spends (false positive for play)
- Board absent at the branch base (the game diverged before T4: T4 hand now holds Brainstorm, no Wraith line), so
  this is read from the census1227 flag. Board Bluffs, Steam Vents, Xander's Lounge + Steam Vents (drop); plan
  {Song, Curator, cycle Street Wraith (2 life)}. The engine (generic order Curator first) pays Curator {2}{U}{U} from the
  four lands and drops Song; the oracle's order pays Song from three lands, Curator from Song's red through the Bluffs
  filter, and ends with RR floating unspent.
- So the oracle's "payable order" spends Seething Song to produce exactly the Curator the lands already paid, plus two
  wasted R. The engine's realised result (Curator cast, Song kept in hand) is the same board with one more card --
  it is what the smaller plan {Curator, cycle Wraith} produces, and that plan is on the menu by itself. A true order
  need for the plan AS DECLARED, but the plan wastes a ritual: no play value is lost by dropping Song.
- Search quirk behind it: the enumeration admits a ritual whose net float no later cast of the plan needs (dominated by
  the same plan without it). Proposal (USER decision): a sound dominance fold -- refuse a plan holding a ritual whose
  float the plan's casts never spend (the Selesnya-only MTG_SL_RITUAL_SPEND_PRUNE, generalised). Not adopted.

### 7310013 gi12 T4 -- ORACLE false positive (undeclared land drop)
- Plan {no land, Song, Brainstorm, cycle Wraith} on Bluffs + Watery Grave + Steam Vents. Without a fourth land the
  plan is unpayable in EVERY order: Song needs three mana from lands before anything floats (all three lands, the
  Bluffs as {C} or as a filter fed by one of the others), and Brainstorm's {U} then has no source (floating red cannot
  become blue with the Bluffs already tapped); Brainstorm first leaves only two land mana for Song. The same plan with
  Myriad Landscape as the drop is flagged PHANTOM ("no order or payment realises it") in the same run.
- The oracle's "payable order" (Brainstorm > Song > cycle) pays with `Island#20`, which is NOT on the board and NOT
  the plan's land drop: it is one of the two Islands in hand (Island#20 is the drop of the separate plan {land=Island,
  Song, Brainstorm}, line 38951 of the repro). The oracle crossed the plan boundary -- most likely through a
  post-Brainstorm continuation that plays the land (mechanism B: a cast/drop after hidden information that the plan did
  not declare). Not a payer or order defect; an oracle defect (its audit should not let a "no land" plan make a land
  drop). The plan itself is a PHANTOM (enumeration over-credit) -- report to the oracle owner.
