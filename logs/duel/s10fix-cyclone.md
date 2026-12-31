# s10fix-cyclone: set10 review items for Unpredictable Cyclone (and the shared EOT crack)

Agent s10fix-cyclone, 2026-12-31. Branch `wip/s10fix-cyclone` off `origin/wip/ctl-int13i` 240fc0995b. Inference only: no
build, no unit-test run, no replay (none was needed: the deciding keys are in set10's `batch.err`). Every changed
translation unit passes `g++ -fsyntax-only` with int13i-heldup's flags (`logs/duel/s10fix-cyclone-syntax.sh <files>`,
RC=0: DuelRunner.cpp, AIEngine.cpp, DecisionProviders.cpp, test_s10fix_cyclone.cpp). Reviews:
`logs/duel/set10-review/Cyclone-{MBurn,EE,Merfolk,Stompy}.md`, `EE-MBurn.md`.

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 EOT fetch crack shuffles away a known top (Cyclone seq 92-94, EE seq 92) | the crack is scored on ONE library sample; hold's sample keeps the known order, the crack's is one random draw | crack and hold scored over K library samples while our library order is known | play change (valuation), `MTG_DUEL_EOT_KNOWN_SAMPLES` DEFAULT ON |
| 2 unpayable Seething Song plan wins the vote, executor cracks / shocks for it | the vote plays a candidate whose root apply already proved a dropped cast | such a candidate is not played while a clean one exists | play change, `MTG_NCK_DROPPING_NOT_PLAYED` DEFAULT ON |
| 3 is the end-step put-back searched? | yes: OwnerPick over the provider-admitted plans. Seq 41 had ONE admitted plan (JUNK); its order is the provider's, and the USER's one-Eldrazi order rule is gated under a default-OFF lever | lever exposing that order rule alone | USER-owned heuristic, `MTG_CYCLONE_PB_ELDRAZI_SECOND` DEFAULT OFF |
| 4 Remand thrown away vs EE | put-back: goldfish keep rank (kCycRemand 30, below "other"), no duel/opponent tier; Ponder/vote leaf: a held counter is worth 0 (the open counter-hold design) | none | design (below) |
| 5 land drops lost (G6 seq 15/24, G2 seq 23-24) | not an execution defect: vote key (2), the summed win turn, on late cells | none | USER question (s9fix-vote2 item 4), evidence below |
| Ponder keep/shuffle | still the open s8fix-cyc item 2 fork | none | options for the USER below |

---

## Item 1. The end-of-turn crack that shuffles away what we know

**Cases.** S10__MBurn__Cyclone__01 seq 92-94 (B = Cyclone, r6, Burn's end step; game-deciding): Brainstorm had put
Ulamog on top and Emrakul second. `batch.err` line 4007:

    end-of-turn crack keys fetch=39 hold=first 0:a1/w0/t2/c-2/c21000/b28/l-18/r20[between 4/20, end 2/20]
                                              1:a1/w0/t2/c-2/c21000/b28/l-17/r20[between 3/20, end 3/20] 2:(same as 1)

S10__MBurn__EE__01 seq 92 (B = EE, r7, at 2 life): Sterling Grove had put Enchanted Evening on top. Line 4029:
`0:.../b14/l-5/r12 1:.../b14/l-5/r13 2:.../b18/l-5/r15` -> Temple Garden.

**Mechanism** (DuelRunner.cpp `SearchFetchCrack` -> `SearchBoundary`). Each candidate (hold first, then each target) is
applied to a copy of the real state, the copy's library is blinded by ONE keyed NC sample (`NcBlind`: known positions
kept, the rest re-randomised by card number and key), and one turn (`kCrackTurns` = 1) is played and scored. HOLD keeps
`Library::KnownAt` positions, so its sample IS the known order: draw Ulamog, Emrakul on top, Cyclone + Wraith walks into
Emrakul (b28, r20 = Cyclone 5 + Emrakul 15), and the 5 lands pay only the Cyclone, so the cycle is Street Wraith's 2 life
(end 2). The CRACK's `CrackHeldFetch` shuffles, so the known mask is gone and its sample is ONE random draw over the
whole library. That draw also walked into an Emrakul, and the fetched sixth land paid a Curator cycle ({U}) instead of
Wraith's 2 life: end 3, `l-17` beats `l-18`, crack. The shuffle was never priced: the single sample is exactly the
"one lucky shuffle" the review describes (Emrakul is about a third of the creatures left in that library; the walk takes
the first creature). The same holds for EE: hold draws the tutored Enchanted Evening, the crack draws a random card.

**Fix** (`MTG_DUEL_EOT_KNOWN_SAMPLES`, DEFAULT ON, `=0` = the single sample). While our library order is known
(`duel::LibraryOrderKnown`: a known top position, a placed bottom block, or a known bottom) and the side is
non-clairvoyant (`cfg.nc`), every candidate is scored on K library samples (the side's `nc_k`, at most 8; sample 0 is the
old run's key, the others re-keyed; all candidates share each sample's key), and the pick is
`duel::BoundaryBestOverSamples`: most samples alive, then the largest summed `won`, then the candidate strictly better
than the incumbent on MORE samples than the incumbent beats it (CRN, BoundaryBetter per sample). Hold is candidate 0 and
keeps ties. With no known order, or one sample, it is the old run byte for byte (unit-tested: one sample == BoundaryBest).

**Within the rulings.** The crack stays a searched candidate (no prune: a crack strictly better on most samples is still
taken). This changes only the valuation: the evaluator stops calling a shuffle of known cards free. USER 12-30 ("leaving
it uncracked let's you replan") is served by hold-first ties plus the corrected value. Determinism: keyed samples only.
Speed: K times the crack's playouts (each keeps its own `abandon_units` ceiling), only on the cracks that follow a known
placement; the logged keys gain ` | known-order samples=K pick=P: c:aN/wN/gt0=N ...`.

**Kind.** Play change (valuation) in duels only (nc sides). Goldfish untouched (SearchFetchCrack is duel-only).

**EE caveat.** In the EE game hold's line casts Enchanted Evening into Opalescence (the land lock: every land on both
sides dies), and the one-turn DefenderLeaf reads that as a SMALLER board (b14) than the crack's Wave line (b18): the
lock's value (Burn never casts again) is past the playout's one turn. More samples price the lost top, but whether hold
then wins there depends on that leaf. If the repro still cracks, the remaining defect is the boundary leaf's horizon on a
lock, not the shuffle (a design item for the EOT leaf, not done here).

**Unit tests** (`test/unit/test_s10fix_cyclone.cpp`): one sample == BoundaryBest; the seq 92 shape (hold known Emrakul on
every sample vs a crack lucky on one) holds, a crack better on most samples cracks, an even split holds; alive and summed
wins decide first; LibraryOrderKnown after a put-back, after a shuffle, with a placed bottom.

**Repro** (the parent's build). S10__MBurn__Cyclone__01 (A = Burn seed 10510092, B = Cyclone seed 10500092, gi 9991),
`duel.stop_after_round` 7: at B's r6 crack the keys line ends `| known-order samples=8 pick=0`, there is NO
`end-of-turn crack 39 -> Island`, and r6 is the Cyclone + cycle walk into Emrakul. If int13j diverges before r6, the
check is that every `end-of-turn crack keys` line printed after a Brainstorm / Ponder keep / Grove carries the
`known-order` suffix. EE: S10__MBurn__EE__01 (A seed 10510032, B seed 10500032, gi 9931) r7: the suffix is printed;
note the pick (see the caveat).

## Item 2. A vote candidate that cannot pay its own cast

**Cases.** R14__Cyclone__Merfolk__00 seq 22-25 (r2 A): the vote PLAYED `{Tarn + crack Tarn#1 + crack Tarn#2 + Seething
Song + Ponder}` (Song on two lands); the executor cracked Tarn #1 into an untapped Steam Vents (2 life) and Tarn #2, then
`[exec-drop]`. S10__Stompy__Cyclone__00 seq 13 (r2 B): `{Mountain + Seething Song + Tarn crack}` won 8/8 over Myriad
Landscape 7/8; `[exec-drop]`, the Tarn cracked in main 1.

**Mechanism.** The enumeration credits a ritual's float simultaneously (`MTG_RITUAL_SEQ_CREDIT`, a measured, user-held
setting; not reopened), so the plan is proposed; its apply drops the Song (FSLineWin stamps `SearchLine::root_drops`).
In the vote that fact was only an exact-tie key (`CostTieKey`'s drop bit), so a candidate that won on samples did not
care. Played, the executor realised the prefix chosen to pay the doomed cast, dropped it, and the drop re-solve then
excluded that very key (`m_unexec_keys`: "proven unexecutable on this real state").

**Fix** (AIEngine.cpp NC-K vote, after the aggregation loop; `nck::DroppingFilter`; `MTG_NCK_DROPPING_NOT_PLAYED`,
DEFAULT ON, `=0` = the old tie-key-only order). On a real duel turn (`exec_unpaid_is_drop`), a candidate whose root plan
dropped a declared cast is removed from the played set whenever at least one clean candidate remains (the idle pass is
always clean); with none clean, nothing changes. It is the existing `m_unexec_keys` exclusion applied before any side
effect instead of after it, on a drop the candidate's own apply proved (the root board is ours, identical in every
world, so a cast its mana cannot pay is unpayable on the real board). `MTG_NCK_TRACE` prints `[nc-k]   dropping cand N
not played {key}`; they count in the line's `dropped=`.

**Kind and limits.** Play change. The honest subset of a dropping plan (its plays minus the dropped cast) is itself a
plan in every world's enumeration, so no line becomes unfindable; what is removed is a mislabelled candidate whose
crack targets / shock entries were picked to pay a cast that cannot happen. Not covered: (a) a decision where all K
worlds agree on the dropping plan (`n_prop == 1`: the vote never runs; the executor's drop re-solve stays the backstop);
(b) a drop caused by a sampled draw rather than mana (rare; it would drop that candidate only).

**Unit test:** `test_s10fix_cyclone.cpp` (DroppingFilter: clean kept, all-dropping unchanged).
**Repro.** R14__Cyclone__Merfolk__00 (A = Cyclone seed 10410071, B seed 10400071, gi 9870), stop round 2,
`MTG_NCK_TRACE=1`: at A's r2 main 1 a `dropping cand ... not played` line for the Song candidate, no `[exec-drop] ... T2`,
no Steam Vents entering untapped unless a played clean plan casts with it. S10__Stompy__Cyclone__00 (A = Stompy seed
10500051, B = Cyclone seed 10510051, gi 9950), stop round 2: B's r2 has no `[exec-drop]` and the Tarn is not cracked in
main 1 for a Song.

## Item 3. Is the end-step window's Brainstorm / Brainsurge put-back searched?

**Yes, over what the provider admits.** The window resolves the cast in the responder's own state
(OpponentResponses.cpp, the `put_back_from_hand` branch): the candidates are `PutBackCandidates` (provider-ordered), and
the choice is `duelresp::OwnerChoose`, which in `ApplyResponses` is `OwnerPick` (searched) on the real application; the
leaf copies take the default. The main-phase chooser (`AIEngine::BlindChooseDrawSpell`) sees the same admitted list.

**Why seq 41 / 73 were not a choice.** Cyclone's `CantripPlanOf` applies the USER's plan-level hard prunes (USER
2026-10-28: "putting junk on top when we plan to throw away those cards vs setting up a big creature to cycle into, but
the heuristic would choose how to fulfil those options"): SETUP exists only with an Eldrazi held and the go-off at k <= 1;
with no Cyclone in hand (seq 41) only JUNK remains, so one candidate, nothing to search. JUNK's fulfilment
(`CycJunkPick`) put Emrakul on top because its order is "the more useful on top". The USER's own order rule ("if it is
this turn you are cycling with cyclone you would want the Emrakul on top. Otherwise you may want it second or third from
the top ... so that you don't draw it") is implemented, but for ONE Eldrazi in the pair it sits under
`MTG_CYCLONE_KEEP_AMEND` (DEFAULT OFF, "the USER adopts"), while the TWO-Eldrazi branch applies it in every arm.

**Verdict.** Not a no-greedy defect: the narrowing is a USER-sanctioned provider prune and the remaining choice is
searched. The wrong top is the USER-owned order default. **Change:** `MTG_CYCLONE_PB_ELDRAZI_SECOND` (DecisionProviders.cpp
`CycJunkPick`, DEFAULT OFF) applies that one-Eldrazi order without the amended keep priority, ready for the USER's call
/ an A/B. Seq 73 (two Emrakuls back, one redrawn) is the pair choice, not the order: both copies are identical.

## Item 4. Cyclone throws away its only Remand against EE

- **Put-back (G4 seq 29-36):** the JUNK pair is the keep rank `CycloneExpendability`; Remand is `kCycRemand = 30`, below
  `kCycOther` (50) and selection (60), above only Song / surplus lands / surplus cyclers / Eldrazi / dead cards. It is a
  goldfish tier: nothing reads the opponent. (Toxic Deluge got duel tiers, `MTG_DUEL_DELUGE_RANKS`; Remand has none.)
- **Ponder shuffle (G1 seq 15-16, G4 seq 36):** the K-sample chooser values keep vs shuffle with the full-line search;
  inside it a HELD counter is never cast in the opponent's forecast turns and cards in hand are priced at zero
  (`docs/design/duel-counter-hold-value.md` section 2). So Remand's value vs a combo/lock deck is invisible there too.
- **Remand on Utopia Sprawl (G3 seq 36):** exactly the counter-hold item (window leaf: spending is never worse than
  holding).

So yes, it is the open counter-hold item, plus a put-back rank gap. No code (both are design / USER-owned). Design items:
(a) a duel tier for Remand in `CycloneExpendability` against decks whose public list wins through a few key spells
(the Deluge-tier shape; a provider ORDER, USER-owned); (b) counter-hold option A (windows inside the leaf's continuation
of the current turn), which would price a held Remand in the window AND, through the forecast, in the Ponder/put-back
choosers.

## Item 5. Land drops lost to "do nothing" (G6 seq 15 / 24, G2 seq 23-24)

**Executed as scored, so not an execution defect.** The vote PLAYED `<pass>` each time. A land held since main 1 is
barred from main 2 (`HeldLandBarredFromMain2`, TurnSolver-level, so the worlds' scoring and the executor agree): the
`<pass>` candidate is scored as "no land this turn" and realised as that. In G2 there was no land in hand; the land would
have come from a main-phase Brainstorm.

**What decides: vote key (2), the summed win turn between EQUAL win counts** (s9fix-vote2 item 4, open). Set10 evidence
(every pair is equal on samples won; the difference is in late cells, past the 3-round forecast):

| game / seq | lost | candidates (per-world win turns) | sums |
|---|---|---|---|
| R14__EE__Cyclone__02__s8 seq 15 (r2) | land drop (Cascade Bluffs) | `<pass>` T7 T9 T6 T9 T10 T7 T7 T8 vs `land=Bluffs` ... T9 (world 7 only) | 63 vs 64 |
| R14__EE__Cyclone__02__s8 seq 24 (r3) | land drop (Bluffs, Island in hand) | `<pass>` T7 T7 T5 T5 T11 T7 T7 T8 vs `land=Island` T9 T7 T5 T5 T10 T7 T7 T8 | 57 vs 58 |
| R14__Cyclone__EE__01 seq 23-24 (r3) | Brainstorm -> land drop | `<pass>` T6 T6 T6 T7 T4 T9 T5 T5 vs `Brainstorm (+Song)` T7 T5 T6 T7 T4 T12 T5 T4 | 48 vs 50 |
| S10__Cyclone__MBurn__01 seq 17 | 1 life (Tarn over Island) | crack T7 T6 T6 T4 T6 T6 T6 T6 vs `Island + Ponder` T11 T6 T6 T5 T5 T6 T5 T6 | 47 vs 50 |
| S10__MBurn__Cyclone__00 seq 32 | 1 life (Tarn over Island) | T6 T10 T6 T6 vs T5 T13 T7 T7 (4/8 each) | 28 vs 32 |
| S10__EE__MBurn__00 seq 28 | 2 life (shock for a Grove), "likely decided" | T7 T7 T7 T6 T6 T7 T6 nw vs tapped no-cast T7 T6 T8 T7 T7 T7 T7 nw | 46 vs 49 |

In each, one or two cells far from the root (T9-T13, a fetch-shuffled or land-thinned library in that world) carry the
whole difference. The single-world swing in G6 seq 15 is one turn in one world. The land key (3b) and the cost key (3c)
would have chosen the land / the life every time, but they rank after key (2). **USER question** (below).

## The Ponder keep / shuffle fork (s8fix-cyc item 2), for the USER

**Set10 instances (the third set running):** Cyclone-Merfolk CM01 seq 18-19 (shuffled Island, Island, Ponder: the next
two land drops), MC01 seq 24-25 (shuffled Steam Vents, Mountain, Brainsurge: the only red sources in sight);
Cyclone-MBurn MBurn__Cyclone__01 seq 47 (shuffled Toxic Deluge, Long-Term Plans, Street Wraith; found again only at 5
then 3 life), Cyclone__MBurn__00 seq 15 / 32 (Mountain / Myriad / Ulamog: the second red source); Cyclone-EE G1 seq
15-16 and G4 seq 36 (Remand + Islands). None was rated game-deciding alone; all cost tempo.

**Mechanism (s8fix-cyc, replayed in set8):** the choice is searched (`BlindChooseDrawSpell`, K = 8 samples, keep vs
shuffle, `nck::PickOverSamples`: samples won, then summed win turns). The shuffle wins on wins counted past the opponent's
forecast (no burn, no attacks after its 3 rounds), e.g. a turn-10 / turn-15 "win" against Burn, counted like a turn-5 kill.

**Options (from s8fix-cyc; none chosen, none built):**
- (a) count a sample's win only when it lands within the forecast's rounds (+ our next turn), in the NC-K vote AND the
  resolution choosers alike (one objective everywhere); a lever, default OFF until an A/B. It would also reach item 5's
  late cells.
- (b) lengthen the forecast for life-pressure opponents (Burn) so late wins are priced; a cost setting.
- (c) (a) only as a tie-break after samples won: smaller effect (it would not flip set8's 6-vs-7 case).
- Note: `MTG_CYCLONE_CANTRIP_SITUATIONAL` (DEFAULT OFF) forces SHUFFLE when no Cyclone is available ("dig for it"), so it
  would add shuffles, not remove them.

## USER questions (defaults taken; nothing blocked)

1. **Vote key (2) between equal win counts** (s9fix-vote2 item 4, still open; six set10 instances in item 5, one rated
   "likely decided the game" in EE-MBurn). Should the summed win turn rank after the exact-tie keys (death turn, land
   drop, realised cost), count only a difference of at least one full turn in at least two worlds, or stay? Default: no
   change.
2. **Ponder keep / shuffle**: option (a), (b) or (c) above, or none. Default: none.
3. **`MTG_CYCLONE_PB_ELDRAZI_SECOND`** (item 3): adopt your one-Eldrazi put-back order ("Emrakul on top only when cycling
   this turn, otherwise second or third") without the rest of `MTG_CYCLONE_KEEP_AMEND`? Default: OFF.
4. **Review question 2 (EOT cracks with no cast at all)**: the crack stays a searched end-of-turn option, now valued over
   K samples when it would shuffle away known cards. If you want end-of-turn cracks gone entirely (crack only to pay
   for a cast), that is a prune of a searched option and needs your ruling. Default: kept searched.

## Files

- `src/duel/DuelRunner.cpp`: `BoundaryBestOverSamples`, `LibraryOrderKnown`, `SearchBoundary`'s per-candidate keys out,
  `EotKnownSamples` and the multi-sample path in `SearchFetchCrack` (item 1). `src/duel/DuelRunner.h`: declarations.
- `src/ai/AIEngine.cpp` (the vote's dropping filter) and `src/ai/NcK.h` (`nck::DroppingFilter`) (item 2).
- `src/ai/DecisionProviders.cpp`: `MTG_CYCLONE_PB_ELDRAZI_SECOND` in `CycJunkPick` (item 3).
- `test/unit/test_s10fix_cyclone.cpp` (registered in CMakeLists.txt), `logs/duel/s10fix-cyclone-syntax.sh`.
