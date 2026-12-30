# nowindow: why s9fix-rules item 5 opened no window on Natural Order (S9__Stompy__EE__02 r3 A)

Branch `wip/nowindow` off `origin/wip/ctl-int13g` (098f9e8f5a). Inference only: no build, no games. The three changed TUs
pass `g++ -fsyntax-only` with ctl-int11's flags. The repro below is for the next combined build.

## Cause: a fourth one, not any of the repro report's three suspects

Under nc, the responder's menu is built on the spell's PUBLIC copy, and that copy carries no put carrier. Every duel set
runs nc (set9's job has `"nc": "on"`).

- `src/duel/DuelRunner.cpp:3061` `GenericWindowY`: `y_blind = (r.y_cfg && r.y_cfg->nc) || human_x`. When it is set, the
  menu is built on `public_spell`, a copy of the real stack entry passed through `wire::ClearPrivateStackRiders`
  (`:3075`). `BuildWindowMenu` gets that copy at `:3083`.
- `src/duel/DuelWire.cpp:1035` `ClearPrivateStackRiders`: `e.tutor_target.clear()` for every spell except Surgical
  Extraction, Life from the Loam, Force of Vigor, Walk the Aeons and the `@burn/` suffix. Natural Order is not exempt.
  This is correct by design: which creature Natural Order finds is the caster's private choice, made at resolution
  (the comment there: "a pending resolution pin cannot decide whether a counter option is offered").
- `src/ai/duel/OpponentResponses.cpp` `SpellTakesFetch` (item 5's code, now at `:4281`) reads `e.tutor_target` for the
  `<name>@TD...#K<k>` carrier. On the public copy the carrier is `""`. `SplitTeraPutChoice` fails, the else branch looks
  up `TeraPutChoiceName("")` and gets null, and Natural Order has no permanent target. So it returns false.
  `FetchResponseMenu` returns an empty menu, and `GenericWindowY` returns at `if (menu.empty()) { return false; }`
  (`:3110`) without writing a log line. That matches the repro exactly: no `[duel-resp]` line and no RESPONSE step.
- The unit test item 5 added (`test_duel_landchoice.cpp`) calls `FetchResponseMenu` directly with a pinned
  `tutor_target`. It skips the driver's public copy, so it passed while the real path could never fire.

So item 5 could only ever fire in a non-nc game. The repro report's suspects, checked against the code:
1. "The real stack entry's tutor_target lacks the carrier": not needed to explain it. Even when the real entry holds
   the pin, the menu never sees it. The diagnostic below prints the real carrier, so it settles this too.
2. "Another filter in FetchResponseMenu": `HeldFetchUsable` passes (EE is at 20, Wooded Foothills #57 untapped, no Seas,
   no land-ability suppression). Nothing in the cited board points to `Gone` or `RespActBlocked`. The trace prints all
   three.
3. "win_mask lacks AfterCast": `FetchResponseWindows(Y.st)` sets the bit for any usable held fetch, and EE held #57 at
   its own end step. EE's `DuelResponseWindows` (EnchantedEveningDuel.cpp ~1145) includes it.

What EE could do in that window (repro log seq 30): hand Parallax Wave, Opalescence x2 (no instant); battlefield Forest
#17 (tapped) and #18 (untapped), Wild Growth x2, Wooded Foothills #57 (untapped), Enchantress's Presence. Life 20. The
fetch crack is the only legal response. Stompy's hidden cards include Terastodon #47 (in hand) and Ghalta (in library).

## Fix: the public put rule (`MTG_DUEL_FETCH_RESPONSE_PUBLIC_PUT`, DEFAULT ON)

`OpponentResponses.cpp:4237` `PublicPutMayTakeFetch`. It is used by `SpellTakesFetch` (`:4321`) only when the carrier is
empty, which means the public copy. The responder decides from what it may know:
- the spell puts a creature card onto the battlefield: a put-tutor (`tutor_to_battlefield_single` + `tutor_types`, as
  Natural Order has) or a cast Ghalta (`etb_put_creature_cards_from_hand`);
- and the caster's hidden cards hold an enters-destroy creature (`etb_destroy_own_noncreature_max > 0`, Terastodon) that
  the spell can deliver. That means one that matches the tutor's filter (`TutorPutTargetMatches`), or any such creature
  when the tutor can find a from-hand putter (Natural Order -> Ghalta -> Terastodon), or any such creature for a cast
  Ghalta.
- "Hidden cards" means library and hand TOGETHER. Under nc, which hidden card sits in which zone is a sample
  (`Determinise`), so a rule that read only the sample's hand would change with the seed. The union does not.

The crack is then OFFERED, as it already is for a cast Terastodon. Pass stays on the menu and the exchange search scores
both. After a response, `RedecideAfterResponse` re-picks the real put's targets on the new board (GameEngine.cpp ~3089),
as item 5 intended. A pinned carrier (a non-nc game) keeps item 5's exact read. `=0` restores the int13e behaviour, which
under nc means no fetch response to a put at all.

**Kind.** Completeness: item 5's missing searched option, now reachable under nc. It moves play wherever EE (or any deck
with a held instant fetch) faces a put-tutor or Ghalta cast from a deck that holds a hidden Terastodon. Default ON,
because the option only adds a branch beside pass.

**Stated over-approximation.** A cast Ghalta counts a Terastodon in the library too, and a Natural Order counts any
hidden Terastodon even if it will fetch something else. Either way the crack is offered when the put may not take the
fetch, and the search prices that (1 life plus a tapped land). The rule never removes an option. Not covered, as in
item 5: a put by an ability (Call of the Wild).

## Diagnostic: `MTG_DUEL_FETCH_RESP_TRACE` (DEFAULT OFF, log only)

- `DuelRunner.cpp:3040`: on every after-cast window on the real state:
  `[fetch-resp] window after-cast spell=<name> carrier='<REAL tutor_target>' y_menu= owner= win_mask_aftercast= y_nc= turn_over=`
- `OpponentResponses.cpp:4360`: for each held instant fetch in the menu:
  `[fetch-resp] menu spell=<name> carrier='<menu's tutor_target>' fetch=<name>#<n> usable= gone= blocked= takes= why=<rule> public_put= life=`,
  then `[fetch-resp] menu options=<n>`.

What the replay will show for the Natural Order cast at round 3, side A:
- **This cause (expected):** `window ... carrier='Ghalta, Stampede Tyrant@TD700008,700017,700057#K0' ... win_mask_aftercast=1 y_nc=1`,
  then `menu ... carrier='' fetch=Wooded Foothills#57 usable=1 gone=0 blocked=0 takes=1 why=public-put` and
  `options>=1`, then a `RESPONSE window after-cast: Wooded Foothills cracked in response -> ...` step if the search takes
  it. With `MTG_DUEL_FETCH_RESPONSE_PUBLIC_PUT=0` the same line reads `takes=0 why=none` with `options=0`. That is
  the pre-fix behaviour and the direct confirmation of the cause.
- Suspect 1 (real carrier stripped): the `window` line shows `carrier=''` or a carrier without `@TD`. The fix still
  offers the crack (`why=public-put`).
- Suspect 2 (another filter): `usable=0`, `gone=1` or `blocked=1`.
- Suspect 3 (window mask): `win_mask_aftercast=0`, and no `menu` line follows.
- No `window` line at all for Natural Order: the engine site never called the hook (t_priority null, or not a real
  duel turn).

Whether EE then cracks is the exchange search's decision, not this fix's. If it passes with the option offered, that is a
scoring question about the model's Natural Order resolution: the model's copy has no pin, so it resolves with the
provider's pick.

## Repro (next combined build; small-job lane, one slot)

`build/scratch/nowindow/manifest.json` is the S9__Stompy__EE__02 job copied verbatim from
`build/scratch/duel/set9/manifest.json`. `build/scratch/nowindow/run.sh` runs it with `MTG_DUEL_STOP_AFTER_ROUND=3
MTG_DUEL_FETCH_RESP_TRACE=1 MTG_PGO=0`:

    scripts/box_lane.sh --slots 1 --cap-gb 3 -- bash build/scratch/nowindow/run.sh <mtg binary> <cards.json> <tree>
    grep '\[fetch-resp\]' build/scratch/nowindow/out/batch.err
    # pre-fix confirmation arm: append MTG_DUEL_FETCH_RESPONSE_PUBLIC_PUT=0 to the run.sh arguments

Expect about 25 min of single-thread CPU (int13e repro). **Should change:** seq 30, where an after-cast window on
Natural Order now offers "Wooded Foothills cracked in response". If it is taken, seq 32's SYNC no longer destroys #57.

## Unit

`test/unit/test_duel_landchoice.cpp` "FETCH RESPONSE ..." has new CHECKs on an empty carrier (the public copy):
- no enters-destroy creature hidden: no option;
- Terastodon in the library: offered;
- Terastodon in hand with Ghalta in the library: offered;
- a Ghalta cast with Terastodon in hand: offered; with none: not.

## Flags

- `MTG_DUEL_FETCH_RESPONSE_PUBLIC_PUT`: DEFAULT ON (completeness, a searched option); `=0` = int13e behaviour.
- `MTG_DUEL_FETCH_RESP_TRACE`: DEFAULT OFF, log only.
