# Review: src/core/SpellEffects.h 44308-59076, second half of the code the first reviewer did not read closely

Read-only. Nothing was compiled or run. Line numbers are `src/core/SpellEffects.h` unless another file is named.
"Read" means I read the code; "counted" means a script over the snapshot. Deck contents come from `decks/` in the shrines-rb worktree.

**In short:** I found no rules bug that a current deck can reach. The most useful items are one missing deck flag that every deck pays for, a
three-way cleanup list whose third copy has drifted, a menu cap that drops "put nothing", and a mana-source test written out 34 times.
Most of this code is sound and carefully argued. Its main problem is comments that have drifted away from their functions.

## Findings

### SpellEffects_h_4y-1. The tap-pinger sweeps run for every deck
- **Theme:** inefficiency. **Value:** medium (every deck, every simulated turn; not measured).
- **Evidence (read):** `PingDorkFinish` (48093) and `PingDorkEndSweep` (48083) have no deck flag. They are called after each combat
  (`GameEngine.cpp:2168`, `TurnSolver.cpp:99738`) and in each end step (`GameEngine.cpp:2237`, `TurnSolver.cpp:99972`), so the search pays for
  them too. Each walks the battlefield. For each own untapped creature, `PingDorkReady` (47980) looks the card up, fails, and
  `TapPingerReady` (48006) looks it up again. Only four cards can pass: Zhur-Taa Druid, Goblin Fireslinger, Vulshok Sorcerer and Cinder
  Pyromancer. Their neighbour `CounterPingFinish` is gated, by `deck_has_counter_ping` (47941).
- **Change:** add `deck_has_ping_dork`, set when a listed card has `tap_mana_damage_each_opponent` or `tap_ping_damage`, and return at the top
  of both functions. Stamp it in the three places that handle `deck_has_counter_ping` (`GoldFishRunner.cpp:2104, 2465, 2844`), including its
  `garth ||` case. Also merge the two readiness tests so the card is looked up once.
- **Do not reuse `deck_has_tap_ping`:** it omits the Druid, and it defaults to false (`GameState.h:2370`), so unstamped test boards would stop
  pinging. The new flag should default to true, like its neighbours.
- **Size:** about 12 lines. **Play:** identical. **Risk:** low; `Dominance.h` tracks the size of `GameState`, so place the bool in padding.
  **Effort:** S.

### SpellEffects_h_4y-2. Three copies of the "until end of turn" reset, and the third has drifted
- **Theme:** refactor, with a latent bug. **Value:** medium.
- **Evidence (read):** `GameEngine.cpp:2371-2387` and `TurnSolver.cpp:100142-100158` reset the same 13 fields. `EotWindowEndOfTurnReset`
  (58241-58257) resets 10. It misses `temp_vigilance`, `temp_attack_despite_defender` and the self-linked `islandize_target`. The comments in
  `Permanent.h` (598-639) still say "reset at BOTH cleanup sites", which is probably how the third site was missed.
- **Reach:** only after an Incandescent Soulstoke put. The two decks with Soulstoke (Red Elementals, Landfall Elementals) hold none of the
  cards I found that set those fields (End-Raze Forerunners, Migloz, Assault Formation, Tidal Warrior), so nothing is wrong today.
- **Change:** one `ResetUntilEndOfTurn(Permanent&)`, called from all three loops, with the `Permanent.h` comments pointing to it. A new
  temporary field then has one place to go.
- **Size:** about -25 lines. **Play:** identical for current decks. **Risk:** low. **Effort:** S.

### SpellEffects_h_4y-3. The end-step put menu can lose "put nothing"
- **Theme:** bug, latent. **Value:** medium: it breaks a hard rule ("do nothing more" is always an option), but no current list reaches it.
- **Evidence (read):** the comment above `EotPutOptions` says the empty sequence is "LAST -- always present". `expand` stops at 0x7FFF options
  (58196), and 58234 then returns before `out.emplace_back()` at 58235 adds the decline. If the front sequence alone fills the menu, every
  smaller put is lost as well.
- **Example, by arithmetic:** two Soulstokes and two Flamekin Harbingers in hand, with two Risen Reefs out. One Harbinger step has about 15
  tutor picks x 4 orders x 4 land rows = 240. Two steps give 57,600, above the 32,767 cap.
- **Why it does not happen today:** Landfall Elementals has the Harbingers and Reefs but one Soulstoke. Red Elementals has four Soulstokes but
  neither of the others. The recorded census (`analysis-Red Elementals.md:382`) reads 0 for the *other* cap, the look-top one; nothing counts
  this one.
- **Change:** always add the decline, stopping `expand` one short to leave room, and count a cut the way `g_eot_put_etb_unfanned` does. The
  outer cap in `EotFaceUpMenu` (37640) cuts silently too, so count it with the same counter.
- **Size:** about 6 lines. **Play:** identical for current decks. **Risk:** none. **Effort:** S.

### SpellEffects_h_4y-4. "Is this a mana source?" is written out 34 times beside a helper that answers it
- **Theme:** refactor. **Value:** medium.
- **Evidence (counted):** a script looking for `BasicLand`, `ManaDork` and `mana_rock` tests within three lines found 36 places: 9
  `ManaPayment.cpp`, 9 `TurnSolver.cpp`, 8 here, 4 `SpellEffects.cpp`, 3 `DecisionProviders.cpp`, 2 `AIEngine.cpp`, 1 `KeepModel.cpp`. Two are
  the helpers themselves: `IsBaselineManaSource` (53083) and `CardDefHasManaAbility` (53126). The comment at 52886-52895 already complains
  of this and says there is no helper to change.
- **The common form** adds `CanTapNow` for the dork only. Sites here: 42322, 59003, 59433, 59492, 59791, 70914.
- **Change:** add `IsLiveManaSource(state, perm, def)` with exactly that meaning and convert the plain sites. Do **not** fold in the
  differences: some sites also accept sacrifice-for-mana bodies (`PaySacSpendableNow`), and four or so skip the sickness test. Keep those
  visible at the call.
- **Size:** about -60 lines. **Play:** identical if each site keeps its extra terms. **Risk:** low. **Effort:** M.

### SpellEffects_h_4y-5. `PermAbilitySourceLive`: two repeated loops and one needless sort
- **Theme:** refactor, inefficiency. **Value:** medium. This adds detail to SpellEffects_h_4-7 (lookup once, use a `switch`).
- **Evidence (read):**
  - *"The pinned target, or any target, is still legal"* appears five times: 48545-48552, 48560-48567, 48682-48688, 48816-48823,
    48838-48845. Only the legality test differs.
  - *"Untapped permanents of this subtype"* appears four times: 48697-48703, 48722-48727, 49040-49047, 49080-49085.
  - The library scans at 48777-48784 and 48796-48801 look up each card's definition before comparing its name. Compare the name first.
  - 48582 builds and orders the whole list from `DefenderGrantUsefulTargets` only to ask whether it is empty. `TurnSolver.cpp:8025` and
    `40310` do the same. The ordering is a provider call, and each candidate copies a whole `Permanent` (48428).
- **Change:** `AnyPinnedTarget(state, want, pred)`, `UntappedOfSubtype(state, controller, sub)`, and `AnyDefenderGrantUseful(state,
  controller)`, which stops at the first hit. `CounterPingAnyOffer` (47893) can stop early in the same way.
- **Size:** about -50 lines. **Play:** identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_4y-6. Browbeat's "pre-ping" no longer pings, and the viewer still says it does
- **Theme:** docs and naming. **Value:** medium, because a player reads the label.
- **Evidence (read):** the comment at 48166-48171 says the pre-ping half is gone. `BrowbeatFlipPrePings` (48172) now only *withdraws* earlier
  Cinder Pyromancer pings. The old meaning survives in `TurnSolver.h:636-641` ("fire the fewest tap pings to make it decline"),
  `CardDatabase.h:2009`, `GameState.h:263`, `main.cpp:3893` and `tools/play/DECISIONS.md:84`. The menu label is "(pre-ping: flip the opponent's
  take/decline)" (`main.cpp:1665`, repeated at `TurnSolver.cpp:170264`).
- **Change:** rename it `BrowbeatWithdrawPings`; label the option "hold back Pyromancer's earlier pings, so the opponent takes the damage".
- **Check first:** no saved reference contains "pre-ping" (searched in the worktree), but check that the viewer does not match on the label.
- **Hidden assumption:** 48183 adds one life per withdrawn ping, and `opt_pings` counts pings rather than damage (48139). That holds only while
  each ping deals 1, as Pyromancer's does. Say so, or store the damage.
- **Size:** about 15 lines. **Play:** identical; label only. **Risk:** low. **Effort:** S.

### SpellEffects_h_4y-7. Function comments that sit above the wrong function
- **Theme:** docs. **Value:** medium. Later insertions separated these comments from their code.

| Comment | Describes | Now sits above |
|---|---|---|
| 48405-48409 | `PermAbilitySourceLive` (48518) | the Assault Formation helpers, 109 lines early |
| 49209-49211 | `ApplyPermAbility` (49363) | forward declarations and four other functions, 150 lines early |
| 50834-50842 | `SpendSporeActivations` (50911) | `SporePayloadsMatch` |
| 50945-50960 | `SpendRepeatActivations` (from 50978) | `PingAllSelfSafe` |
| 52823-52862 | `BoardHasColorlessPipSink` (53364) | `CardHasColorlessPipActivation`, 500 lines early |
| 52880-52882 | `LooseManaCeiling` (53337) | the Brightcap Badger block, 455 lines early |
| 53036-53037 | `GrantReaches` (53046) | `EquipGrantReaches` |
| 58618-58619 | `RestrictedManaUsable` (58637) | `SubtypeAbilityManaOk` |
| 58708-58718 and 58803 | `ProducesForPayment` (58809) | `EffectiveProducesFor`; the sentence is cut in two around it |

- **Change:** move each back. While there, repair 58711-58713, which contains an unfinished correction ("can't pay a coloured/{C}-typed... no:").
- **Size:** about 90 comment lines moved. **Play:** none. **Risk:** none. **Effort:** S.

### SpellEffects_h_4y-8. Two comments that became false when later cards arrived
- **Theme:** docs. **Value:** low to medium.
- **Evidence:**
  - 58878-58880: "Coldsteel Heart is the ONLY etb_choose_color card in the database and Snow the only deck running it". `cards.json` now has
    nine: Coldsteel Heart, Utopia Sprawl, Gauntlet of Power, Thran Portal and five Gates. So `MTG_ETB_BT_LOCK=0` is not a Snow-only switch.
  - 58829-58832: every affected deck's creatures share one type, so "any creature" is exact and "this check is complete". The block at
    58674-58679 says Clerics broke that, and `CcoAuditTap` (58847) already handles it.
- **Related switch:** `MTG_ETB_BT_LOCK` (58886, default on) is set by no test, script or tool. Its off side is described as illegal payments.
  Its three uses are `SpellEffects.cpp:4298, 5750` and the accessor. It can join the settled-switch batch; keep the audit counter.
- **Size:** about 25 lines. **Play:** identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_4y-9. The two restricted-float tests reduce to one line
- **Theme:** refactor. **Value:** low to medium.
- **Evidence (read):** `RestrictedFloatUsableNow` (58657) and `RestrictedFloatMayBeUsable` (58665) differ only in the site number, 1 or 4. The
  `BigSpellOnlySource` branch in each (58662, 58670) repeats the first line of the function they call next (58639).
- **Change:** one body, `RestrictedFloatUsable(state, for_creature, site)`: empty test, then `RestrictedManaUsable`. Do it with the known
  deletion of the two unused `BigFloat...` functions (SpellEffects_h_4-1). Name sites 1 to 4 with an enum: the meaning is now only in a comment
  at 58479-58482.
- **Size:** about -12 lines. **Play:** identical. **Risk:** none. **Effort:** S.

### SpellEffects_h_4y-10. Small repeats
- **Theme:** refactor. **Value:** low.

| What | Where | Change |
|---|---|---|
| A colour `switch` that `ManaPool::Add` already does | 53177-53185; also `TurnSolver.cpp:55322` | `out.Add(g.color, n)` |
| Load a granter's subtypes and colour into `ManaGrant` | 53024-53030 and 53160-53166 | one `SetGrant(g, params)` |
| Static one-colour lists | 58728, 58736, 58742-58756, 58787-58798 | new sites of SpellEffects_h_4-13's list helper |
| "Find own permanent by number" loops | 48144, 48317, 48401, 48884, 50899, 50928, 58309, 58377 | new sites of SpellEffects_h_4-12 |
| `(void)state;` on a parameter that is used | 53113 | delete |
| Unused parameter `atk_idx` | 58355, 58357 | drop it from the function and its two callers plus tests |

- **Size:** about -50 lines. **Play:** identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_4y-11. Fixed limits that cut without notice
- **Theme:** bug, latent. **Value:** low. I found no current deck that reaches one.

| Limit | Where | What happens past it |
|---|---|---|
| 4 subtypes per mana grant | 53028, 53164 | later subtypes get no mana, so legal casts disappear |
| 8 Paradise Mantle hosts | 53010 | the ninth is not a mana source (documented) |
| 7 transform sources in combat | 58398, 58420 | later ones cannot be chosen |

- **Change:** check the first when cards load, so a fifth subtype fails loudly. For the others, a counter or debug check is enough.
- **Related assumption:** `LiveManaGrant` ignores a second granter (53023) because "a second Badger grants the same ability". Cryptolith Rite
  is modelled with the same subtypes and colour, so that is true today; a granter with a different subtype would be dropped silently.
- **Size:** about 10 lines. **Play:** identical. **Risk:** none. **Effort:** S.

### SpellEffects_h_4y-12. The Heliod loop's "live" test ignores colour, and it hides other plays
- **Theme:** bug, latent. **Value:** low today.
- **Evidence (read):** `PingLoopLiveNow` compares total mana only. When it says yes, `CollectCounterPingOffers` returns no single pings (47860),
  arguing that the loop wins this turn. With enough mana but no {W} for the {1}{W} grant, the loop could not be paid and the pings would be gone.
- **Reach:** Lifegain Heliod Combo's lands are 22 Plains and Emeria, all white, so the test is exact there.
- **Change:** use a colour-aware `CanPay` for the suppression, or state the single-colour assumption at 47842.
- **Size:** about 5 lines. **Play:** identical today. **Risk:** low. **Effort:** S.

## Healthy, leave alone
- The Shadowborn Apostle body codes (48207-48309): the encoding cannot collide with the fixed code 64, and a stale choice is a no-op.
- `ResolveTeamBasePT`, `ResolveExchangeLifeToughness` and the Assault Formation folds: clear, with the rules argument stated.
- `ManaDefOf` and the grant faces: a good single entry point. The two bonus-credit functions (53198, 53292) are long but readable.

## Suggested order
1. Findings 1, 2 and 3: small and self-contained.
2. Findings 6, 7 and 8: text and one rename.
3. Findings 5, 9 and 10 together with the known SpellEffects_h_4 items they extend.
4. Finding 4 on its own, one file at a time. Findings 11 and 12 when next in that code.

## Coverage
- **How I split it:** the first reviewer's "not read" and "skimmed" stretches total roughly 6,200 lines. Half falls near 48300. I started at
  47790 so as not to leave a gap.
- **Read in full (about 3,640 lines):** 47790-49365, 50830-50969, 51178-51267, 52810-53444, 53562-53846, 58118-59032. I also read
  57930-58118 and 37600-37680 for finding 3, and 47640-47789 for finding 12.
- **Left to my colleague:** 44552-44850, 45140-47037, 47281-47360 and 47440-47789, except where noted above.
- **Not read:** 52458-52510 and 52735-52809 (only the first reviewer's notes on them), and 59032-59076, which he covered.
- **Not checked:** any timing; how often finding 1's walks run; whether each of the 34 sites in finding 4 can convert.
